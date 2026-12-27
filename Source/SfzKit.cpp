// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "SfzKit.h"
#include "Project.h"
#include <sfizz.hpp>

SfzKitPlayer::SfzKitPlayer() : synth (std::make_unique<sfz::Sfizz>())
{
    synth->setNumVoices (256);          // multi-mic kits start a dozen or more voices per hit
    synth->setPreloadSize (8192);
    prepare (48000.0, 512);
}

SfzKitPlayer::~SfzKitPlayer() = default;

bool SfzKitPlayer::load (const juce::File& sfzFile, const KitLaneMap& m, juce::String& error)
{
    map = m;
    loaded = false;
    if (! sfzFile.existsAsFile()) { error = "The kit file is missing: " + sfzFile.getFullPathName(); return false; }
    if (! synth->loadSfzFile (sfzFile.getFullPathName().toStdString()) || synth->getNumRegions() == 0)
    {
        error = "This kit couldn't be read. Try deleting it and downloading it again.";
        return false;
    }
    loaded = true;
    return true;
}

void SfzKitPlayer::prepare (double sampleRate, int block)
{
    maxBlock = juce::jmax (32, block);
    rate = sampleRate;
    synth->setSampleRate ((float) sampleRate);
    synth->setSamplesPerBlock (maxBlock);
    bufL.assign ((size_t) maxBlock, 0.0f);
    bufR.assign ((size_t) maxBlock, 0.0f);
}

void SfzKitPlayer::setOffline (bool offline)
{
    if (offline) synth->enableFreeWheeling(); else synth->disableFreeWheeling();
}

int SfzKitPlayer::numRegions() const { return synth->getNumRegions(); }
int SfzKitPlayer::numActiveVoices() const { return synth->getNumActiveVoices(); }

int KitLaneMap::noteFor (int lane, float barPos, juce::uint32 hits) const
{
    auto or_ = [] (int own, int instead) { return own >= 0 ? own : instead; };
    switch (lane)
    {
        case Lane::kick:   return kick;
        case Lane::snare:  return snare;
        case Lane::chh:    return hatClosed;
        case Lane::ohh:    return hatOpen;
        case Lane::ride:   return ride;
        case Lane::crash:  return (hits & 1) ? crash2 : crash1;
        case Lane::tom:    return barPos < 0.5f ? tomHigh : barPos < 0.9f ? tomMid : tomFloor;
        case Lane::crash2: return or_ (crash2, crash1);
        case Lane::china:  return or_ (china, crash2 >= 0 ? crash2 : crash1);
        case Lane::splash: return or_ (splash, crash1);
        case Lane::bell:   return or_ (rideBell, ride);
        case Lane::pedal:  return or_ (hatPedal, hatClosed);
        default: break;
    }
    if (lane >= Lane::tom1 && lane <= Lane::tom5)
    {
        const int i = lane - Lane::tom1;
        if (toms[i] >= 0) return toms[i];
        // the nearest tom the kit has, then the three the old tom lane uses
        for (int d = 1; d < 5; ++d)
        {
            if (i + d < 5 && toms[i + d] >= 0) return toms[i + d];
            if (i - d >= 0 && toms[i - d] >= 0) return toms[i - d];
        }
        return i < 2 ? tomHigh : i < 3 ? tomMid : tomFloor;
    }
    return -1;
}

bool KitLaneMap::hasOwn (int lane) const
{
    switch (lane)
    {
        case Lane::crash2: return crash2 >= 0 && crash2 != crash1;
        case Lane::china:  return china >= 0;
        case Lane::splash: return splash >= 0;
        case Lane::bell:   return rideBell >= 0 && rideBell != ride;
        case Lane::pedal:  return hatPedal >= 0 && hatPedal != hatClosed;
        default: break;
    }
    if (lane >= Lane::tom1 && lane <= Lane::tom5) return toms[lane - Lane::tom1] >= 0;
    return lane >= 0 && lane < Lane::count;
}

void SfzKitPlayer::trigger (int lane, int vel, float barPos, juce::uint32 hit, int art)
{
    if (! loaded) return;
    if (map.hatCC >= 0 && (lane == Lane::chh || lane == Lane::pedal)) synth->cc (0, map.hatCC, map.hatClosedValue);
    if (map.hatCC >= 0 && lane == Lane::ohh)
    {   // 2.4.6: half open is half way to closed, just a crack most of the way
        const float shut = art == Art::half ? 0.5f : art == Art::crack ? 0.8f : 0.0f;
        synth->cc (0, map.hatCC, juce::roundToInt ((float) map.hatOpenValue + ((float) map.hatClosedValue - (float) map.hatOpenValue) * shut));
    }
    const int note = map.noteFor (lane, barPos, hit);
    if (note < 0) return;
    lastNote[(size_t) lane] = note + 1;
    // No note-off: drum hits ring out on their own (and some kits' cymbals aren't one-shots,
    // so a note-off would cut them short).
    synth->noteOn (0, note, juce::jlimit (1, 127, vel));
}

void SfzKitPlayer::choke (int lane)
{
    if (! loaded || lane < 0 || lane >= (int) lastNote.size() || lastNote[(size_t) lane] <= 0) return;
    synth->noteOff (0, lastNote[(size_t) lane] - 1, 0);
}

void SfzKitPlayer::render (float* L, float* R, int n, float gain)
{
    if (! loaded) return;
    int done = 0;
    while (done < n)
    {
        const int chunk = juce::jmin (maxBlock, n - done);
        std::fill (bufL.begin(), bufL.begin() + chunk, 0.0f);
        std::fill (bufR.begin(), bufR.begin() + chunk, 0.0f);
        float* outs[2] = { bufL.data(), bufR.data() };
        synth->renderBlock (outs, (size_t) chunk, 1);
        juce::FloatVectorOperations::addWithMultiply (L + done, bufL.data(), gain, chunk);
        juce::FloatVectorOperations::addWithMultiply (R + done, bufR.data(), gain, chunk);
        done += chunk;
    }
}

void SfzKitPlayer::silence() { synth->allSoundOff(); }
