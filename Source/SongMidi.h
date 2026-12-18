// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include "Project.h"

// The song's drums as a standard MIDI file (2.4.0): the whole arrangement, repeats included, as
// the Virtual Drummer plays it (swing, intensity, accents and ghost notes, fills, the crash where
// a new riff starts), with the tempo and time signature of each riff and a marker at each one.
// For playing the song's drums with BFD, Superior Drummer, EZdrummer, Addictive Drums...
namespace SongMidi
{
    enum class Mapping { generalMidi, drumPlugin };   // drumPlugin: the notes set under NOTES... (Project::drumNotes)

    // segs: riff ids in playing order (Project::songSegments(), or one riff)
    juce::MidiFile drums (const Project&, const std::vector<juce::String>& segs, Mapping = Mapping::generalMidi);
    bool write (const juce::MidiFile&, const juce::File&, juce::String& error);

    constexpr int ticksPerQuarter = 960;
}
