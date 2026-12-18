// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "SongMidi.h"
#include "Drums.h"

namespace SongMidi
{
juce::MidiFile drums (const Project& p, const std::vector<juce::String>& segs, Mapping mapping)
{
    const KitLaneMap m = mapping == Mapping::drumPlugin ? p.drumNotes : KitLaneMap();
    const int channel = mapping == Mapping::drumPlugin ? juce::jlimit (1, 16, p.drumMidiChannel) : 10;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::textMetaEvent (3, "Drums"), 0);   // track name
    double tick = 0;                 // where this riff starts (the riffs' beats are quarter notes: x/4 time)
    int lastBpm = -1, lastBeats = -1, crashes = 0;
    juce::String prevRiff;
    for (auto& id : segs)
    {
        const auto* r = p.findRiff (id);
        if (r == nullptr) continue;
        if (r->bpm != lastBpm) { seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / juce::jmax (1, r->bpm))), tick); lastBpm = r->bpm; }
        if (r->beatsPerBar != lastBeats) { seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (r->beatsPerBar, 4), tick); lastBeats = r->beatsPerBar; }
        if (id != prevRiff) seq.addEvent (juce::MidiMessage::textMetaEvent (6, r->name), tick);   // a marker where each riff starts
        const int steps = r->beatsPerBar * 4;
        const double stepTicks = ticksPerQuarter / 4.0;
        const auto& d = r->drums;
        // as the engine plays it (Engine.cpp, SongRenderer): the pattern loops through the riff
        if (d.enabled && d.stepsPerBar() == steps && d.length() > 0)
        {
            const int patLen = d.length();
            const int total = steps * r->bars;
            for (int k = 0; k < total; ++k)
            {
                const int bar = k / steps, i = k % steps;
                const double at = tick + k * stepTicks + swingOffset (i, stepTicks, d.swing, d.unit);
                const bool inFill = d.fill && bar == r->bars - 1 && i >= steps - 4;
                for (int lane = 0; lane < Lane::count; ++lane)
                {
                    const auto played = playedStep (d, lane, k % patLen);
                    int v = played.value;
                    float vel = played.velocity;
                    if (inFill)
                    {
                        if (lane == Lane::snare) v = (i % 2 == 0) ? 2 : 1;
                        else if (lane == Lane::tom) v = i >= steps - 2 ? 2 : 0;
                        else if (lane != Lane::kick) v = 0;
                    }
                    if (lane == Lane::crash && k == 0 && d.crashOnStart && id != prevRiff) v = 2;
                    if (! v) continue;
                    if (inFill || vel <= 0 || lane == Lane::crash) vel = juce::jlimit (0.05f, 1.0f, stepVelocity (v) * (0.6f + 0.8f * d.intensity));
                    const float barPos = (float) i / (float) steps;
                    int note = -1;
                    switch (lane)
                    {
                        case Lane::kick:  note = m.kick; break;
                        case Lane::snare: note = m.snare; break;
                        case Lane::chh:   note = m.hatClosed; break;
                        case Lane::ohh:   note = m.hatOpen; break;
                        case Lane::ride:  note = m.ride; break;
                        case Lane::crash: note = (crashes++ & 1) ? m.crash2 : m.crash1; break;
                        case Lane::tom:   note = barPos < 0.5f ? m.tomHigh : barPos < 0.9f ? m.tomMid : m.tomFloor; break;
                        default: break;
                    }
                    if (note < 0 || note > 127) continue;
                    const auto velocity = (juce::uint8) juce::jlimit (1, 127, (int) std::lround (24.0f + vel * 96.0f));
                    seq.addEvent (juce::MidiMessage::noteOn (channel, note, velocity), at);
                    seq.addEvent (juce::MidiMessage::noteOff (channel, note), at + stepTicks / 2);
                }
            }
        }
        tick += (double) r->bars * r->beatsPerBar * ticksPerQuarter;
        prevRiff = id;
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), tick);
    seq.sort();
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ticksPerQuarter);
    mf.addTrack (seq);
    return mf;
}

bool write (const juce::MidiFile& mf, const juce::File& f, juce::String& error)
{
    f.deleteFile();
    juce::FileOutputStream out (f);
    if (! out.openedOk() || ! mf.writeTo (out)) { error = "Couldn't write " + f.getFullPathName(); return false; }
    return true;
}
}
