// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <optional>

// =====================================================================================
// 2.4.6: drum maps. Drum plugins put their sounds on different MIDI notes (GetGood Drums plays a
// rack tom on 42, General MIDI's closed hi-hat), so a MIDI groove made for one plays wrong on
// another. A map says which of the Virtual Drummer's lanes each note is. Built in: General MIDI and
// the plugins whose maps are published; your own maps are JSON files in the drum library's
// DrumMaps folder:
//   { "name": "My e-kit", "notes": { "36": "kick", "38": "snare", "42": "chh", "46": "ohh", ... } }
// (lanes: kick, snare, sidestick, rimshot, chh, ohh, tom, crash, ride; "none" for notes that aren't a hit, like chokes)
// =====================================================================================
struct DrumMap
{
    juce::String id, name, about;
    std::array<int8_t, 128> lane;   // Lane::... or -1
    std::array<bool, 128> sidestick {};   // this note is the snare played as a sidestick
    std::array<bool, 128> rimshot {};     // ... or as a rimshot
    DrumMap() { lane.fill (-1); }
    bool isSidestick (int note) const { return note >= 0 && note < 128 && sidestick[(size_t) note]; }
    bool isRimshot (int note) const { return note >= 0 && note < 128 && rimshot[(size_t) note]; }
    int laneFor (int note) const { return note >= 0 && note < 128 ? lane[(size_t) note] : -1; }
};

namespace DrumMaps
{
    const std::vector<DrumMap>& builtIn();      // General MIDI first
    std::vector<DrumMap> all();                 // built in, then the person's own (from the user folder)
    std::optional<DrumMap> find (const juce::String& id);
    const DrumMap& generalMidi();

    // A map from its JSON (see above); error says what's wrong.
    std::optional<DrumMap> fromJson (const juce::String& json, const juce::String& id, juce::String& error);
    juce::String toJson (const DrumMap&);
    juce::String laneName (int lane);           // "kick" ...; "none" for -1
    int laneFromName (const juce::String&);     // -1 when unknown

    // Which map a drum MIDI file was made for: the one that reads the most of its notes as drums,
    // with its busiest lane a hi-hat or ride (where timekeeping usually is). confidence 0..1.
    struct Guess { DrumMap map; float confidence = 0; };
    Guess guess (const juce::MidiFile&);
}
