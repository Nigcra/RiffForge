// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>

// Reading audio files to import: WAV, AIFF, FLAC, OGG, MP3, and sliced loops (REX2 .rx2,
// REX .rex and ReCycle .rcy, read with VelociLoops). A sliced loop keeps its slices, so it can
// be played at any tempo: each slice starts where it falls in the bar at the new tempo, with no
// stretching (that's what the format is for).
namespace AudioImport
{
    // For file choosers: every kind of file this reads
    inline const char* wildcard() { return "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.rx2;*.rex;*.rcy"; }
    bool isLoopFile (const juce::File&);    // .rx2 / .rex / .rcy
    bool isAudioFile (const juce::File&);   // anything wildcard() lists

    struct Slice
    {
        double quarters = 0;   // where it starts in the loop, in quarter notes
        juce::AudioBuffer<float> audio;   // stereo
    };

    struct Loop
    {
        double sampleRate = 44100, bpm = 120;
        int beatsPerBar = 4, beatUnit = 4;
        double lengthQuarters = 4;   // the loop's length
        std::vector<Slice> slices;
        int bars() const { return juce::jmax (1, (int) std::lround (lengthQuarters * beatUnit / 4.0 / juce::jmax (1, beatsPerBar))); }
    };

    // Reads a sliced loop (at most 64 MB). Null and a reason when it can't.
    std::unique_ptr<Loop> readLoop (const juce::File&, juce::String& error);
    std::unique_ptr<Loop> readLoop (const void* data, size_t size, juce::String& error);

    // The loop played at `bpm`, repeated to fill `seconds` (one pass when seconds <= 0), at the
    // loop's own sample rate. Each slice is cut (with a short fade) where the next one starts.
    juce::AudioBuffer<float> render (const Loop&, double bpm, double seconds = 0);

    // 2.4.6: a WAV or AIFF loop's own tempo, from its ACID chunk (WAV), its Apple Loops chunk (AIFF:
    // beats, so tempo = beats over its length) or, failing those, its name ("Funk 96bpm.wav", "drums_120_bpm").
    struct TempoInfo
    {
        double bpm = 0;                   // 0: none found
        int beats = 0;                    // the loop's length in beats, when the file says
        int numerator = 0, denominator = 0;   // its time signature, when the file says
        juce::String from;                // "ACID", "Apple Loops" or "its name"
        bool oneShot = false;             // an ACID/Apple one-shot (a single hit, not a loop)
    };
    TempoInfo tempoInfo (const juce::File&);
    TempoInfo tempoFromName (const juce::String& fileName);
    // tests: the same from a reader's metadata and length
    TempoInfo tempoFromMetadata (const juce::StringPairArray&, double seconds);

    struct Audio
    {
        juce::AudioBuffer<float> audio;   // stereo
        double sampleRate = 48000;
        double loopBpm = 0;               // a sliced loop's own tempo (0 for other audio; 2.4.6: or a WAV/AIFF loop's, see stretched)
        int loopBars = 0;
        bool stretched = false;           // 2.4.6: a WAV/AIFF loop with its tempo, time-stretched to the riff's
    };

    // Any file wildcard() lists, as stereo. A sliced loop is played at `bpm` (its own tempo when
    // 0) and fills `seconds` (one pass when 0); other audio is read as it is (up to 20 minutes) and
    // cut to `seconds` when that's given. 2.4.6: a WAV/AIFF loop that says its tempo (tempoInfo, not
    // from its name) is time-stretched to `bpm` and repeated to fill `seconds`, like a REX loop.
    std::unique_ptr<Audio> read (const juce::File&, double bpm, double seconds, juce::String& error);
}
