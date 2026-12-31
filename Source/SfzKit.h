// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>

namespace sfz { class Sfizz; }

// =====================================================================================
// Downloadable Virtual Drummer kits, played by sfizz (https://sfz.tools/sfizz, BSD-2-Clause).
// These kits use the full SFZ/ARIA language (macros, includes, round-robins, several
// microphones mixed by controllers, hi-hat pedal CCs), which sfizz implements; it also
// streams samples from disk, so a large kit doesn't have to sit in memory.
// =====================================================================================

// Which kit notes RiffForge's seven drum lanes play.
struct KitLaneMap
{
    int kick = 36, snare = 38, hatClosed = 42, hatOpen = 46, ride = 51;
    int crash1 = 49, crash2 = 57;
    int tomHigh = 48, tomMid = 45, tomFloor = 41;
    int sidestick = 37;                    // 2.4.6: the snare played as a sidestick (-1: the kit has none; the snare plays)
    int rimshot = 40;                      // 2.4.6: the snare played as a rimshot (-1: none; the snare plays, and DrumSynth adds the crack of the rim)
    // 2.4.6 lanes (General MIDI by default; -1: the kit hasn't got one, so the nearest drum it has plays)
    int china = 52, splash = 55, rideBell = 53, hatPedal = 44;
    int toms[5] { 50, 48, 45, 43, 41 };    // high, mid, low, floor, floor 2
    // The note a hit on this lane plays (-1: none). barPos (0..1) walks the old tom lane down the kit
    // in a fill; hits alternates the two crashes.
    // art (2.4.6): Art::stick for a sidestick, Art::rim for a rimshot
    int noteFor (int lane, float barPos, juce::uint32 hits, int art = 0) const;
    // the kit has a drum of its own for this lane (not just a stand-in)
    bool hasOwn (int lane) const;
    // Some kits open/close the hi-hat with a pedal controller instead of separate notes.
    int hatCC = -1, hatClosedValue = 127, hatOpenValue = 0;
    float trim = 1.0f;   // level match with the other kits
    bool operator== (const KitLaneMap&) const = default;
};

class SfzKitPlayer
{
public:
    SfzKitPlayer();
    ~SfzKitPlayer();

    // Blocking: parses the kit and preloads the start of every sample. Call off the audio thread.
    bool load (const juce::File& sfzFile, const KitLaneMap& map, juce::String& error);
    bool isLoaded() const { return loaded; }
    juce::String getKitId() const { return kitId; }
    void setKitId (const juce::String& id) { kitId = id; }

    // Not while rendering.
    void prepare (double sampleRate, int maxBlock);
    double sampleRate() const { return rate; }
    // Offline renders wait for every sample to be read instead of streaming in real time.
    void setOffline (bool offline);

    // Audio thread. lane is Lane::*, velocity 0..1, barPos 0..1 (toms walk down in fills).
    // art (2.4.6): Art:: (with a hat pedal controller, a half-open hat sends it part way)
    void trigger (int lane, int midiVelocity, float barPos, juce::uint32 hitCount, int art = 0);
    // 2.4.6: a cymbal grabbed: a note-off for its last hit (kits whose cymbals aren't one-shots stop)
    void choke (int lane);
    void render (float* L, float* R, int n, float gain);
    void silence();
    // 2.4.6: KIT MIXER gains (kick, snare, hats, toms, cymbals). The kit is loaded with each drum's
    // sounds on an output of their own (tagOutputs), so a fader moves what's ringing too.
    void setMix (const std::array<float, 5>& g) { mix = g; }
    bool mixable() const { return groupsTagged; }
    // The kit's text with every #include and #define worked in and output=N added to each region,
    // N = 1 + the mixer group of the drum that plays it (0 for sounds no lane plays). Empty if the
    // file couldn't be read. regionsTagged: how many regions got a group.
    // sidestick: set if the kit has a real one on map.sidestick. (Kits put rimshots, or nothing, on General MIDI's 37
    // too, so it goes by the samples' names, and by the sample being there.)
    // rimshot: the same for map.rimshot (40, General MIDI's second snare, is often just another snare).
    static std::string tagOutputs (const juce::File& sfzFile, const KitLaneMap& map, int& regionsTagged, bool* sidestick = nullptr, bool* rimshot = nullptr);

    int numRegions() const;
    int numActiveVoices() const;
    const KitLaneMap& laneMap() const { return map; }

private:
    std::unique_ptr<sfz::Sfizz> synth;
    KitLaneMap map;
    bool loaded = false;
    std::array<int, 32> lastNote {};   // (what each lane played last, for choke; Lane::count of them used)
    juce::String kitId;
    int maxBlock = 512;
    double rate = 48000.0;
    std::vector<float> bufL, bufR;
    std::vector<std::vector<float>> outBufs;   // 6 stereo outputs (unmixed, then the 5 groups)
    std::array<float, 5> mix { 1, 1, 1, 1, 1 };
    bool groupsTagged = false;
    float level = 1.0f;
};
