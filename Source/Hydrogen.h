// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "DrumPatterns.h"

// =====================================================================================
// 2.4.6: Hydrogen (the free, open-source drum machine, hydrogen-music.org) patterns and songs.
//   .h2pattern  one pattern (Hydrogen's own library and the patterns people share)
//   .h2song     a song: its patterns, each by name, and the order the song plays them in
// Hydrogen counts 48 ticks to a quarter note; RiffForge's grid is 16ths, so a note between them
// (a triplet, a flam) goes to the nearest 16th. Which drum a note is comes from the instrument's
// type or name (Kick, Snare, Hat Closed...), so any drumkit works, not just the default one.
// =====================================================================================
namespace Hydrogen
{
    struct File
    {
        juce::String name;                   // the song's or the pattern's
        int bpm = 0;                         // songs only
        std::vector<DrumPattern> patterns;
        juce::StringArray sequence;          // songs: the patterns' names, in the order the song plays them
        int offGrid = 0, unknownNotes = 0;   // notes moved to the nearest 16th; notes on no drum we have
    };
    std::optional<File> read (const juce::File&, juce::String& error);
    std::optional<File> parse (const juce::String& xml, const juce::String& fileName, juce::String& error);
    int laneForName (const juce::String& instrumentTypeOrName);   // -1: not a drum we play
    bool isHydrogenFile (const juce::File&);
}
