// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <deque>

// A safety limiter for the master output and for exports. It only turns down peaks that would go
// over the ceiling (-1 dB) and lets them come back up smoothly; everything under the ceiling is left
// exactly as it is. (It replaces juce::dsp::Limiter, which also compresses everything above -10 dB at
// 4:1, adds make-up gain equal to its threshold and hard-clips at 0 dB: songs came out louder and
// squashed than they were mixed, with clipped drum hits in exports.)
struct PeakLimiter
{
    // live: no delay (it can't look ahead, so the gain drops on the very sample that's too loud)
    void prepare (double sampleRate, float ceilingDb = -1.0f, float releaseMs = 100.0f)
    {
        ceiling = juce::Decibels::decibelsToGain (ceilingDb);
        release = releaseCoefficient (sampleRate, releaseMs);
        gain = 1.0f;
    }
    void reset() { gain = 1.0f; }

    void process (float* L, float* R, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float p = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            const float target = p > ceiling ? ceiling / p : 1.0f;
            gain = juce::jmin (target, gain + (1.0f - gain) * release);
            L[i] *= gain;
            R[i] *= gain;
        }
    }

    // exports: looks ahead, so the gain comes down smoothly over the few ms before a peak instead of
    // on the peak itself. Works in place, in one pass, with memory for the look-ahead only.
    static void processOffline (juce::AudioBuffer<float>& b, double sampleRate, float ceilingDb = -1.0f,
                                float lookaheadMs = 5.0f, float releaseMs = 100.0f)
    {
        const int n = b.getNumSamples(), chans = b.getNumChannels();
        if (n == 0 || chans == 0) return;
        const float ceil = juce::Decibels::decibelsToGain (ceilingDb);
        const float rel = releaseCoefficient (sampleRate, releaseMs);
        const int la = juce::jmax (1, (int) std::lround (sampleRate * lookaheadMs / 1000.0));
        auto targetAt = [&] (int i)
        {
            float p = 0;
            for (int c = 0; c < chans; ++c) p = juce::jmax (p, std::abs (b.getSample (c, i)));
            return p > ceil ? ceil / p : 1.0f;
        };
        // Stage 1: m[k] = the lowest target in [k, k + la] (a sliding minimum, so the gain is already
        // down when the peak arrives). Stage 2: s[k] = the average of m over [k - la + 1, k], a smooth
        // ramp down that still reaches the peak's target. Stage 3: smooth release back up. A final
        // min with the sample's own target guarantees the ceiling, even right at the start.
        std::deque<std::pair<int, float>> window;   // increasing targets: the front is the window's minimum
        std::vector<float> ring ((size_t) la, 1.0f);
        double ringSum = la;
        float g = 1.0f;
        for (int j = 0; j < n + la; ++j)
        {
            const float t = j < n ? targetAt (j) : 1.0f;
            while (! window.empty() && window.back().second >= t) window.pop_back();
            window.emplace_back (j, t);
            const int k = j - la;                    // the sample whose gain is now known
            if (k < 0) continue;
            while (window.front().first < k) window.pop_front();
            const float m = window.front().second;   // min of target[k .. k + la]
            auto& slot = ring[(size_t) (k % la)];
            ringSum += (double) m - slot;
            slot = m;
            const float s = (float) (ringSum / la);
            g = juce::jmin (s, g + (1.0f - g) * rel);
            const float gk = juce::jmin (g, targetAt (k));
            if (gk < 1.0f)
                for (int c = 0; c < chans; ++c) b.setSample (c, k, b.getSample (c, k) * gk);
        }
    }

private:
    static float releaseCoefficient (double sampleRate, float ms)
    {
        return (float) (1.0 - std::exp (-1.0 / juce::jmax (1.0, sampleRate * ms / 1000.0)));
    }
    float ceiling = 0.891f, release = 0.0002f, gain = 1.0f;
};
