// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DrumsFromAudio.h"
#include "DrumTranscriber.h"
#include "AudioImport.h"

namespace DrumsFromAudio
{
std::unique_ptr<juce::AudioBuffer<float>> read (const juce::File& f, double& sampleRate, juce::String& error, double* loopBpm)
{
    if (! f.existsAsFile()) { error = f.getFileName() + " can't be found."; return nullptr; }
    if (AudioImport::isLoopFile (f))   // a REX loop: played at its own tempo, twice (so a hit on the loop's end isn't lost)
    {
        auto loop = AudioImport::readLoop (f, error);
        if (loop == nullptr) return nullptr;
        const auto st = AudioImport::render (*loop, loop->bpm, 2.0 * loop->lengthQuarters * 60.0 / loop->bpm);
        auto mono = std::make_unique<juce::AudioBuffer<float>> (1, st.getNumSamples());
        mono->clear();
        for (int c = 0; c < st.getNumChannels(); ++c) mono->addFrom (0, 0, st, c, 0, st.getNumSamples(), 0.5f);
        sampleRate = loop->sampleRate;
        if (loopBpm != nullptr) *loopBpm = loop->bpm;
        return mono;
    }
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (f));
    if (r == nullptr) { error = "Couldn't read " + f.getFileName() + " as audio (WAV, AIFF, FLAC, OGG or MP3)."; return nullptr; }
    const auto maxLen = (juce::int64) (r->sampleRate * 60 * 20);   // 20 minutes is plenty
    if (r->lengthInSamples <= 0 || r->lengthInSamples > maxLen) { error = f.getFileName() + " is empty or longer than 20 minutes."; return nullptr; }
    const int n = (int) r->lengthInSamples;
    juce::AudioBuffer<float> st ((int) juce::jmax (1u, r->numChannels), n);
    r->read (&st, 0, n, 0, true, true);
    auto mono = std::make_unique<juce::AudioBuffer<float>> (1, n);
    mono->clear();
    for (int c = 0; c < st.getNumChannels(); ++c) mono->addFrom (0, 0, st, c, 0, n, 1.0f / (float) st.getNumChannels());
    sampleRate = r->sampleRate;
    return mono;
}

namespace
{
    constexpr double hopSeconds = 0.005;
    // How much new energy starts in each 5 ms (half-wave rectified change of the level, in
    // a few bands, so a hat over a held cymbal still counts)
    std::vector<float> onsetCurve (const juce::AudioBuffer<float>& mono, double sr)
    {
        const int hop = juce::jmax (1, (int) std::lround (sr * hopSeconds));
        const int frames = mono.getNumSamples() / hop;
        const float* x = mono.getReadPointer (0);
        std::vector<float> out ((size_t) juce::jmax (0, frames), 0.0f);
        // three bands from simple one-pole filters: low (kick), mid (snare), high (hats)
        float lp1 = 0, lp2 = 0;
        const float a1 = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 150.0 / sr);
        const float a2 = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 2500.0 / sr);
        float prev[3] = { 0, 0, 0 };
        for (int f = 0; f < frames; ++f)
        {
            double e[3] = { 0, 0, 0 };
            for (int i = f * hop; i < (f + 1) * hop; ++i)
            {
                lp1 = a1 * lp1 + (1 - a1) * x[i];
                lp2 = a2 * lp2 + (1 - a2) * x[i];
                const float b[3] = { lp1, lp2 - lp1, x[i] - lp2 };
                for (int k = 0; k < 3; ++k) e[k] += (double) b[k] * b[k];
            }
            float flux = 0;
            for (int k = 0; k < 3; ++k)
            {
                const float v = (float) std::log1p (1000.0 * e[k] / hop);
                flux += juce::jmax (0.0f, v - prev[k]);
                prev[k] = v;
            }
            out[(size_t) f] = flux;
        }
        return out;
    }
}

double estimateTempo (const juce::AudioBuffer<float>& mono, double sr)
{
    auto o = onsetCurve (mono, sr);
    if (o.size() < 400) return 0;   // under 2 seconds
    // take away the local mean, so steady sound doesn't look like a beat
    std::vector<float> d (o.size());
    for (size_t i = 0; i < o.size(); ++i)
    {
        double m = 0; int c = 0;
        for (size_t k = i > 20 ? i - 20 : 0; k < juce::jmin (o.size(), i + 21); ++k) { m += o[k]; ++c; }
        d[i] = juce::jmax (0.0f, o[i] - (float) (m / c));
    }
    // autocorrelation over the beat lengths of 60 to 200 BPM, leaning a little towards 120
    // (so a 140 BPM beat isn't heard as 70)
    double bestScore = 0, best = 0;
    const int minLag = (int) std::floor (60.0 / 200.0 / hopSeconds), maxLag = (int) std::ceil (60.0 / 60.0 / hopSeconds);
    std::vector<double> ac ((size_t) maxLag * 2 + 2, 0.0);
    for (int lag = minLag / 2; lag <= maxLag * 2 && lag < (int) d.size() / 2; ++lag)
    {
        double s = 0;
        for (size_t i = 0; i + (size_t) lag < d.size(); ++i) s += (double) d[i] * d[i + (size_t) lag];
        ac[(size_t) lag] = s / (double) (d.size() - (size_t) lag);
    }
    for (int lag = minLag; lag <= maxLag && lag < (int) d.size() / 2; ++lag)
    {
        // the beat, and its double (a whole bar of hits lines up too)
        const double s = ac[(size_t) lag] + 0.5 * (2 * lag < (int) ac.size() ? ac[(size_t) (2 * lag)] : 0.0);
        const double bpm = 60.0 / (lag * hopSeconds);
        const double lean = std::exp (-0.5 * std::pow (std::log2 (bpm / 120.0) / 0.8, 2.0));
        if (s * lean > bestScore) { bestScore = s * lean; best = lag; }
    }
    if (best <= 0 || bestScore <= 0) return 0;
    // refine to a fraction of a hop from the neighbours
    const auto lag = (size_t) best;
    const double y0 = ac[lag - 1], y1 = ac[lag], y2 = ac[lag + 1];
    const double den = y0 - 2 * y1 + y2;
    const double shift = std::abs (den) > 1e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (y0 - y2) / den) : 0.0;
    return 60.0 / ((best + shift) * hopSeconds);
}

double firstHit (const juce::AudioBuffer<float>& mono, double sr)
{
    const float peak = mono.getMagnitude (0, 0, mono.getNumSamples());
    if (peak <= 0) return 0;
    const float* x = mono.getReadPointer (0);
    for (int i = 0; i < mono.getNumSamples(); ++i)
        if (std::abs (x[i]) > peak * 0.1f) return juce::jmax (0.0, i / sr - 0.010);   // (a little before, for the attack)
    return 0;
}

std::optional<Result> transcribe (const juce::AudioBuffer<float>& mono, double sr, double bpm, int beatsPerBar, int riffBars,
                                  double startSeconds, juce::String& error)
{
    if (bpm < 30 || bpm > 300) { error = "The tempo should be between 30 and 300 BPM."; return std::nullopt; }
    const double barSeconds = 60.0 / bpm * beatsPerBar;
    const double length = mono.getNumSamples() / sr - startSeconds;
    // the bars it holds (one cut a hair short still counts)
    const int bars = (int) std::floor (length / barSeconds + 0.1);
    if (bars < 1) { error = "The recording is shorter than one bar at " + juce::String (bpm, 1) + " BPM."; return std::nullopt; }
    DrumTranscriber::Segment s;
    s.audio = mono.getReadPointer (0);
    s.numSamples = mono.getNumSamples();
    s.riffStart = startSeconds;
    s.bars = bars;
    const auto perf = DrumTranscriber::transcribe ({ s }, sr, bpm, beatsPerBar);
    Result res;
    res.barsHeard = bars;
    res.hits = (int) perf.hits.size();
    if (res.hits < 4) { error = "Hardly any drum hits were found. Is it a drum recording, and is the tempo right?"; return std::nullopt; }
    std::optional<DrumPattern> p;
    if (bars >= riffBars) { p = DrumTranscriber::wholeRiff (perf, beatsPerBar, riffBars); res.wholeRiff = p.has_value(); }
    if (! p) p = DrumTranscriber::toPattern (perf, beatsPerBar);
    if (! p) { error = "Too little was played to make a drum part from."; return std::nullopt; }
    DrumTranscriber::fillHiddenTime (*p);
    p->bpm = (int) std::lround (bpm);
    res.pattern = *p;
    return res;
}
}
