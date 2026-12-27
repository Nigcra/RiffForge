// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include <functional>
#include <vector>

struct Project;

// =====================================================================================
// 2.4.6: Transcribe lyrics (Share to CloudForge). RiffForge listens to the song's vocal layers
// with whisper.cpp, on this computer (nothing is uploaded for it), and writes the words with
// their times as LRC lines ("[01:23.45] words"), which CloudForge shows following the song.
// The person checks and fixes them before sharing.
//
// The models are optional downloads (from whisper.cpp's own page on Hugging Face), checked
// against their published checksums. The GPU is used where the build has one (Metal on Macs),
// with the CPU as the fallback.
// =====================================================================================
namespace Lyrics
{
    struct Line { double start = 0, end = 0; juce::String text; };

    constexpr int maxChars = 10000;   // (what CloudForge takes)
    juce::String toLrc (const std::vector<Line>&);
    std::vector<Line> fromLrc (const juce::String&);
    juce::String timeTag (double seconds);   // "[01:23.45]"

    struct Model
    {
        juce::String id, name, file, url;
        juce::String sha256, sha1;   // (one of them: what whisper.cpp's page publishes for it)
        juce::int64 bytes = 0;       // about
        bool recommended = false;
    };
    const std::vector<Model>& models();
    const Model* findModel (const juce::String& id);
    juce::File folder();                     // where downloaded models go
    juce::File fileFor (const Model&);
    bool installed (const Model&);
    // Downloads and checks a model (any thread but the message thread). progress: 0..1; false cancels.
    bool download (const Model&, const std::function<bool (double)>& progress, juce::String& error);
    bool checksumMatches (const Model&, const juce::File&);
    juce::String sha1 (const juce::File&);   // (hex)
    juce::String sha1 (const void*, size_t);

    // Whether this build and this computer can transcribe; if not, why (in words for the person)
    bool available (juce::String& why);

    // The layer names that sound like singing: a microphone icon, or "Vocals", "Vox", "Voice", "Sing"...
    juce::StringArray guessVocals (const Project&);

    // The stretches with singing in them, in seconds: louder than thresholdDb (RMS over 50 ms), joined
    // across gaps shorter than joinGap, padded a little, and cut to at most maxLength each (whisper
    // listens to 30 s at a time). Silence between them isn't listened to, so nothing is made up there.
    std::vector<std::pair<double, double>> sungParts (const float* mono, int numSamples, double sampleRate,
                                                      double thresholdDb = -45.0, double joinGap = 1.5, double maxLength = 28.0);
    // Words whisper writes for sounds that aren't singing ("[Music]", "(applause)", "Thanks for watching!")
    bool notWords (const juce::String&);

    struct Languages { juce::StringArray codes, names; };
    const Languages& languages();   // "auto" first

    struct Result
    {
        std::vector<Line> lines;
        juce::String device;   // what it ran on ("Apple M2 (Metal)", "CPU, 8 threads")
        bool gpu = false;
        juce::String error;
    };
    // Listens to a mix of the vocal layers. Any thread but the message thread; it takes a while.
    // progress: 0..1; returning false cancels.
    Result transcribe (const juce::AudioBuffer<float>&, double sampleRate, const juce::File& model, const juce::String& language,
                       const std::function<bool (double)>& progress, bool allowGpu = true);
}
