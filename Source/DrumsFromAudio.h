// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include "DrumPatterns.h"

// Drums from audio (2.4.0): a recording of drums - a loop, a drum track, a groove you recorded in
// RiffWorks with InstantDrummer - turned into a riff's Virtual Drummer part with the transcriber
// the RiffWorks import uses (DrumTranscriber.h). The part is on the 16th grid, so it plays at any
// tempo. Works best on drums alone; other instruments in the recording are heard as drums too.
namespace DrumsFromAudio
{
    // Reads WAV, AIFF, FLAC, OGG or MP3 as mono, at its own rate. Null (with error) if it can't.
    // (also REX loops: .rx2 / .rex / .rcy, played at their own tempo, which goes in *loopBpm)
    std::unique_ptr<juce::AudioBuffer<float>> read (const juce::File&, double& sampleRate, juce::String& error, double* loopBpm = nullptr);

    // The recording's tempo from how its hits repeat (between 60 and 200 BPM), or 0 if it can't tell.
    double estimateTempo (const juce::AudioBuffer<float>& mono, double sampleRate);
    // Where the first hit is, in seconds (the recording may start with a little silence).
    double firstHit (const juce::AudioBuffer<float>& mono, double sampleRate);

    struct Result
    {
        DrumPattern pattern;     // for DrumPattern::applyTo
        bool wholeRiff = false;  // true: the riff as it was played, bar by bar; false: its groove, looped
        int barsHeard = 0;       // how many bars the recording has
        int hits = 0;
    };
    // bpm and beatsPerBar: the recording's. riffBars: the riff it's for. With at least that many bars
    // the part is the riff as played (the pass most like the others when there are several);
    // with fewer, it's the recording's main groove (1, 2 or 4 bars), looped.
    std::optional<Result> transcribe (const juce::AudioBuffer<float>& mono, double sampleRate, double bpm,
                                      int beatsPerBar, int riffBars, double startSeconds, juce::String& error);
}
