// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>

// =====================================================================================
// 2.4.6: Guitar Pro drum tracks. RiffForge's own reader (no Guitar Pro code), for the drum
// importer: a tab's drum track comes in as General MIDI notes, then goes the way a whole
// song's MIDI drums do (MidiDrums::splitSong / importMidi).
//
//   .gp3 .gp4 .gp5   Guitar Pro 3-5: binary
//   .gpx             Guitar Pro 6: a compressed little file system holding score.gpif (XML)
//   .gp              Guitar Pro 7 and 8: a zip holding Content/score.gpif
//
// Only what the drums need is kept (bars, time signatures, repeats, markers, tempo, and each
// track's notes); the rest of the file is read past.
// =====================================================================================
namespace GuitarPro
{
    inline const char* wildcard() { return "*.gp;*.gpx;*.gp5;*.gp4;*.gp3"; }

    struct Bar
    {
        int numerator = 4, denominator = 4;
        bool repeatOpen = false;
        int repeats = 0;         // at a repeat's end: how many times it goes back (0: not an end)
        int alternatives = 0;    // an alternate ending: bit n = played on pass n + 1 (0: every pass)
        juce::String marker;     // a section's name ("Verse", "Chorus"), where the tab has one
        double quarters() const { return numerator * 4.0 / juce::jmax (1, denominator); }
    };
    struct Hit
    {
        int bar = 0;             // in the tab, before repeats
        double at = 0;           // quarter notes into the bar
        int note = 36;           // General MIDI drum note
        int velocity = 95;
    };
    struct Track
    {
        juce::String name;
        bool drums = false;
        std::vector<Hit> hits;   // drum tracks only
    };
    struct Score
    {
        juce::String title, artist, format;   // format: "Guitar Pro 5", ...
        double bpm = 120;
        std::vector<Bar> bars;
        std::vector<Track> tracks;
        std::vector<int> drumTracks() const;  // indexes of the drum tracks
    };

    std::optional<Score> read (const juce::File&, juce::String& error);
    // the parts, public for the tests
    std::optional<Score> readBinary (const void* data, size_t size, juce::String& error);   // .gp3 .gp4 .gp5
    std::optional<Score> readGpif (const juce::String& xml, juce::String& error);           // GP6-8's score.gpif
    std::optional<juce::MemoryBlock> unpackGpx (const void* data, size_t size, juce::String& error);   // .gpx -> score.gpif

    // The bars in the order they're played: repeats taken, alternate endings on their pass.
    std::vector<int> playOrder (const std::vector<Bar>&);
    // A drum track as a General MIDI file (channel 10, 960 ticks a quarter): tempo, time signatures,
    // markers, every bar as played. Empty when the track isn't drums.
    juce::MidiFile drumMidi (const Score&, int track);
    // GP6's drum elements (kick, snare, hi-hat...) and their variations (hit, rim shot, open...) as General MIDI
    int gp6DrumNote (int element, int variation);
}
