// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include "Project.h"

// The AI Drummer and the Virtual Bassist for every riff of a song at once (2.4.0), e.g. right after
// a RiffWorks import, instead of one riff at a time. Each riff is listened to as the AI Drummer
// and VIRTUAL BASSIST panels do (all its layers), with their default settings.
namespace AutoParts
{
    struct Plan
    {
        std::vector<juce::String> drums, bass;   // riff ids
    };
    // Which riffs get what. Drums: riffs with recordings, except ones whose drums are the real ones
    // transcribed from a RiffWorks export, stem or bounce, or from audio (they'd only get worse).
    // Bass: riffs with recordings that don't have a bass layer of their own.
    Plan plan (const Project&, bool drums, bool bass);

    struct Written
    {
        std::map<juce::String, DrumPart> drums;
        std::map<juce::String, BassPart> bass;
        int failed = 0;
        juce::String error;     // e.g. the AI Drummer isn't installed
    };
    // The work (any thread; reads the project's recordings, which are shared and never changed in place).
    // lowestBassNote: the bass instrument's (Bass.h). progress(0..1) may be null.
    Written write (const Project&, const Plan&, int lowestBassNote, std::function<void (float)> progress = {});
    // Puts the parts in the riffs (message thread), keeping each riff's drummer settings (on/off,
    // intensity, swing, variation). Returns how many riffs changed.
    int apply (Project&, const Written&);
}
