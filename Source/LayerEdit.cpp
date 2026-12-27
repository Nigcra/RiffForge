// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "LayerEdit.h"

namespace LayerEdit
{
namespace
{
using Buf = juce::AudioBuffer<float>;
using BufPtr = std::shared_ptr<const Buf>;
using I64 = juce::int64;
// (not juce::jmin<int64> etc.: with juce_dsp, those names also match its SIMD versions)
I64 lim (I64 lo, I64 hi, I64 v) { return v < lo ? lo : (v > hi ? hi : v); }
I64 mn (I64 a, I64 b) { return a < b ? a : b; }
I64 mx (I64 a, I64 b) { return a > b ? a : b; }

// The take with each of its buffers (audio and dry) changed by fn (a fresh copy; the original isn't touched).
Take mapped (const Take& t, const std::function<void (Buf&)>& fn)
{
    Take out = t;
    for (auto* p : { &out.audio, &out.dry })
        if (*p != nullptr)
        {
            auto b = std::make_shared<Buf> (**p);
            fn (*b);
            *p = b;
        }
    return out;
}

// The gain curve of a change to [from, to): 1 outside, `g` inside, ramped over `edge` at each end.
void applyCurve (Buf& b, juce::int64 from, juce::int64 to, float g, int edge)
{
    const juce::int64 n = b.getNumSamples();
    from = lim (0, n, from); to = lim (from, n, to);
    const juce::int64 len = to - from;
    if (len <= 0) return;
    const juce::int64 ramp = mn (edge, len / 2);
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        auto* d = b.getWritePointer (ch);
        for (juce::int64 i = from; i < to; ++i)
        {
            float k = 1.0f;
            if (ramp > 0 && i - from < ramp) k = (float) (i - from) / (float) ramp;
            else if (ramp > 0 && to - 1 - i < ramp) k = (float) (to - 1 - i) / (float) ramp;
            d[i] *= 1.0f + (g - 1.0f) * k;
        }
    }
}
}

int edgeSamples (double sampleRate) { return juce::jmax (2, (int) std::lround (sampleRate * 0.005)); }

const std::vector<int>& crossfadeChoices() { static const std::vector<int> c { 10, 50, 200 }; return c; }

Take copy (const Take& t, juce::int64 from, juce::int64 to)
{
    Take out; out.sampleRate = t.sampleRate;
    auto part = [&] (const BufPtr& b) -> BufPtr
    {
        if (b == nullptr) return nullptr;
        const juce::int64 a = lim (0, b->getNumSamples(), from), e = lim (a, b->getNumSamples(), to);
        auto c = std::make_shared<Buf> (b->getNumChannels(), (int) (e - a));
        for (int ch = 0; ch < b->getNumChannels(); ++ch) c->copyFrom (ch, 0, *b, ch, (int) a, (int) (e - a));
        return c;
    };
    out.audio = part (t.audio);
    out.dry = part (t.dry);
    return out;
}

Take silence (const Take& t, juce::int64 from, juce::int64 to)
{
    const int edge = edgeSamples (t.sampleRate);
    return mapped (t, [&] (Buf& b) { applyCurve (b, from, to, 0.0f, edge); });
}

Take gain (const Take& t, juce::int64 from, juce::int64 to, float db)
{
    const int edge = edgeSamples (t.sampleRate);
    const float g = juce::Decibels::decibelsToGain (db, -120.0f);
    return mapped (t, [&] (Buf& b) { applyCurve (b, from, to, g, edge); });
}

Take fade (const Take& t, juce::int64 from, juce::int64 to, bool in)
{
    return mapped (t, [&] (Buf& b)
    {
        const juce::int64 n = b.getNumSamples();
        const juce::int64 a = lim (0, n, from), e = lim (a, n, to);
        if (e <= a) return;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            auto* d = b.getWritePointer (ch);
            for (juce::int64 i = a; i < e; ++i)
            {
                const double x = (double) (i - a) / (double) mx (1, e - a - 1);
                d[i] *= (float) (in ? std::sin (x * juce::MathConstants<double>::halfPi) : std::cos (x * juce::MathConstants<double>::halfPi));
            }
        }
    });
}

bool paste (const Take& into, const Take& clip, juce::int64 at, int xfadeSamples, juce::int64 maxLength, Take& out, juce::String& error)
{
    if (clip.audio == nullptr || clip.audio->getNumSamples() == 0) { error = "there's nothing to paste"; return false; }
    if (into.audio != nullptr && std::abs (into.sampleRate - clip.sampleRate) > 0.5)
    {
        error = "the copied audio is at " + juce::String (clip.sampleRate / 1000.0, 1) + " kHz and this layer at " + juce::String (into.sampleRate / 1000.0, 1) + " kHz";
        return false;
    }
    at = mx (0, at);
    const juce::int64 have = into.audio != nullptr ? into.audio->getNumSamples() : 0;
    const juce::int64 clipLen = mn (clip.audio->getNumSamples(), mx (0, maxLength - at));
    if (clipLen <= 0) { error = "that's past the end of the riff"; return false; }
    const juce::int64 len = juce::jmax (have, at + clipLen);
    const int xf = (int) mn (xfadeSamples, clipLen / 2);

    // One buffer (audio or dry): the old one (or silence) with the clip over it.
    auto layer = [&] (const BufPtr& old, const BufPtr& add, int channels) -> BufPtr
    {
        auto b = std::make_shared<Buf> (channels, (int) len);
        b->clear();
        if (old != nullptr)
            for (int ch = 0; ch < channels; ++ch) b->copyFrom (ch, 0, *old, juce::jmin (ch, old->getNumChannels() - 1), 0, old->getNumSamples());
        for (int ch = 0; ch < channels; ++ch)
        {
            auto* d = b->getWritePointer (ch);
            const float* s = add != nullptr ? add->getReadPointer (juce::jmin (ch, add->getNumChannels() - 1)) : nullptr;
            for (juce::int64 i = 0; i < clipLen; ++i)
            {
                const float in = s != nullptr ? s[i] : 0.0f;
                const juce::int64 p = at + i;
                const bool oldThere = p < (old != nullptr ? old->getNumSamples() : 0);
                double w = 1.0;   // how much of the clip (equal power: the old fades as cos, the clip comes in as sin)
                if (xf > 0 && i < xf && oldThere) w = (double) i / xf;
                else if (xf > 0 && clipLen - 1 - i < xf && p + 1 < have) w = (double) (clipLen - 1 - i) / xf;
                if (w >= 1.0) d[p] = in;
                else
                {
                    const double a = w * juce::MathConstants<double>::halfPi;
                    d[p] = (float) (d[p] * std::cos (a) + in * std::sin (a));
                }
            }
        }
        return b;
    };
    out = {};
    out.sampleRate = into.audio != nullptr ? into.sampleRate : clip.sampleRate;
    out.audio = layer (into.audio, clip.audio, 2);
    // the dry guitar: joined the same way when both have one; when only the layer has one, the pasted part's
    // dry would be missing, so re-amping couldn't bring the pasted part back: the edited take has none
    if (into.dry != nullptr && clip.dry != nullptr) out.dry = layer (into.dry, clip.dry, 1);
    else if (into.audio == nullptr && clip.dry != nullptr) out.dry = layer (nullptr, clip.dry, 1);
    else out.dry = nullptr;
    return true;
}

Take nudge (const Take& t, juce::int64 from, juce::int64 to, juce::int64 by, int xf, juce::int64 maxLength)
{
    if (t.audio == nullptr || by == 0) return t;
    const juce::int64 n = t.audio->getNumSamples();
    from = lim (0, n, from); to = lim (from, n, to);
    if (to <= from) return t;
    juce::int64 at = from + by, cs = from;
    if (at < 0) { cs -= at; at = 0; }
    const Take base = silence (t, from, to);
    if (cs >= to || at >= maxLength) return base;
    Take out; juce::String err;
    if (! paste (base, copy (t, cs, to), at, xf, juce::jmax (maxLength, n), out, err)) return t;
    return out;
}

std::vector<juce::int64> onsets (const Take& t, juce::int64 from, juce::int64 to)
{
    std::vector<juce::int64> found;
    if (t.audio == nullptr) return found;
    const auto& b = *t.audio;
    const juce::int64 n = b.getNumSamples();
    from = lim (0, n, from); to = lim (from, n, to);
    const int hop = juce::jmax (32, (int) std::lround (t.sampleRate * 0.005));
    const int hops = (int) ((to - from) / hop);
    if (hops < 3) return found;
    // per 5 ms: the level of the signal's change from sample to sample (brightness weighted, so a pick
    // attack stands out from a ringing chord), in dB
    auto mono = [&] (juce::int64 i) { float v = 0; for (int ch = 0; ch < b.getNumChannels(); ++ch) v += b.getSample (ch, (int) i); return v; };
    std::vector<float> e ((size_t) hops);
    float top = -200.0f;
    for (int k = 0; k < hops; ++k)
    {
        double sum = 0;
        float prev = mono (juce::jmax ((juce::int64) 0, from + (juce::int64) k * hop - 1));
        for (int i = 0; i < hop; ++i)
        {
            const float v = mono (from + (juce::int64) k * hop + i);
            sum += (double) (v - prev) * (v - prev); prev = v;
        }
        e[(size_t) k] = 10.0f * std::log10 ((float) (sum / hop) + 1.0e-12f);
        top = juce::jmax (top, e[(size_t) k]);
    }
    const int minGap = juce::jmax (1, (int) std::lround (0.060 * t.sampleRate / hop));
    int last = -minGap;
    for (int k = 2; k < hops; ++k)
    {
        const float rise = e[(size_t) k] - juce::jmax (e[(size_t) k - 1], e[(size_t) k - 2]);
        if (rise < 6.0f || e[(size_t) k] < top - 45.0f || k - last < minGap) continue;
        // keep going while it still climbs, then place it on the attack's first sample in the hops before
        int peak = k;
        while (peak + 1 < hops && e[(size_t) peak + 1] > e[(size_t) peak]) ++peak;
        const juce::int64 a = from + (juce::int64) (k - 1) * hop, z = from + (juce::int64) (peak + 1) * hop;
        float most = 0;
        for (juce::int64 i = a; i < z && i < n; ++i) most = juce::jmax (most, std::abs (mono (i)));
        juce::int64 at = a;
        for (juce::int64 i = a; i < z && i < n; ++i) if (std::abs (mono (i)) >= most * 0.2f) { at = i; break; }
        if (! found.empty() && at - found.back() < (juce::int64) minGap * hop) continue;
        found.push_back (at);
        last = peak;
        k = peak;
    }
    return found;
}

Take quantize (const Take& t, juce::int64 from, juce::int64 to, double grid, float strength, int xf, int* moved)
{
    if (moved != nullptr) *moved = 0;
    const auto on = onsets (t, from, to);
    if (on.empty() || grid <= 1.0 || strength <= 0.0f) return t;
    const juce::int64 n = t.audio->getNumSamples();
    to = lim (0, n, to);
    Take out = silence (t, on.front(), to);
    for (size_t i = 0; i < on.size(); ++i)
    {
        const juce::int64 s = on[i], e = i + 1 < on.size() ? on[i + 1] : to;
        if (e <= s) continue;
        const double target = std::round ((double) s / grid) * grid;
        const juce::int64 shift = (juce::int64) std::llround ((target - (double) s) * juce::jlimit (0.0f, 1.0f, strength));
        if (shift != 0 && moved != nullptr) ++*moved;
        juce::int64 at = s + shift, cs = s;
        if (at < 0) { cs -= at; at = 0; }
        if (cs >= e) continue;
        Take next; juce::String err;
        if (paste (out, copy (t, cs, e), at, xf, n, next, err)) out = next;
    }
    return out;
}
}
