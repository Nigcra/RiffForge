// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include "DrumPatterns.h"

// =====================================================================================
// Drum transcription: a recording of drums (and only drums) to the hits that were played.
//
// Used by the RiffWorks import, where the drums of a song come out of a bounced mix once the
// guitars (which the song file has) are taken away. The tempo and where each bar starts are
// known exactly, so the hard part is only telling the drums apart:
//
//   1. Onsets   - where something new starts (a jump in energy, across 40 bands).
//   2. Drums    - what each onset is made of: non-negative matrix factorisation of the onsets'
//                 spectra, starting from the shapes of a kick, snare, tom, hat and cymbal and
//                 adapting them to the kit that was recorded.
//   3. Cymbals  - closed hat, open hat, ride or crash, from how fast each one dies away,
//                 compared with the others in the same riff (kits differ; a riff's main
//                 timekeeper is the hats or the ride).
// =====================================================================================
namespace DrumTranscriber
{
    // One place a riff was played in the recording.
    struct Segment
    {
        const float* audio = nullptr;   // mono
        int numSamples = 0;
        double riffStart = 0;           // seconds into audio where the riff starts (audio may begin a little earlier)
        int bars = 0;                   // how much of the riff is here
    };

    // All the hits in the segments, as one performance: segment k's beats follow segment k-1's
    // (each takes bars * beatsPerBar beats), so a riff played five times is five passes of it.
    MidiDrums::Performance transcribe (const std::vector<Segment>&, double sampleRate, double bpm, int beatsPerBar);

    // The riff's groove: the performance on the 16th grid, and its most typical 1, 2 or 4 bars.
    // Empty when too little was played to make a groove from.
    std::optional<DrumPattern> toPattern (const MidiDrums::Performance&, int beatsPerBar);
    // The whole riff as it was played (riffBars bars): of the passes in the performance, the one
    // most like the others (so a one-off mistake or variation in one pass isn't the one kept).
    std::optional<DrumPattern> wholeRiff (const MidiDrums::Performance&, int beatsPerBar, int riffBars);
    // Hats or ride that keep time on a grid, put back where a snare or kick hid them.
    void fillHiddenTime (DrumPattern&);
}
