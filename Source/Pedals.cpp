// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Pedals.h"
#include "NamAmp.h"

using namespace rf;

const std::vector<PedalType>& pedalTypes()
{
    static const std::vector<PedalType> t {
        { "boost",      "Boost",      "A clean boost: more level into the amp, with a little brightness on TONE" },
        { "overdrive",  "Overdrive",  "A mid-hump overdrive in the style of the classic green pedals: tightens and pushes the amp" },
        { "distortion", "Distortion", "A hard-clipping distortion: crunch to heavy saturation on its own" },
        { "fuzz",       "Fuzz",       "A thick, buzzy fuzz with a woolly low end" } };
    return t;
}

juce::String pedalLabel (const PedalSettings& p)
{
    if (p.isNam()) return p.namName.isNotEmpty() ? p.namName : juce::String ("Capture");
    for (auto& t : pedalTypes()) if (p.type == t.id) return t.label;
    return "Overdrive";
}

// ---------------------------------------------------------------- settings
juce::var PedalSettings::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("on", on);
    o->setProperty ("source", source);
    o->setProperty ("type", type);
    if (nam.isNotEmpty()) { o->setProperty ("nam", nam); o->setProperty ("namName", namName); }
    o->setProperty ("drive", drive); o->setProperty ("tone", tone); o->setProperty ("level", level);
    return juce::var (o);
}

PedalSettings PedalSettings::fromVar (const juce::var& v)
{
    PedalSettings p;
    auto f = [&v] (const char* k, float def) { return v.hasProperty (k) ? juce::jlimit (0.0f, 10.0f, (float) v[k]) : def; };
    p.on = v.hasProperty ("on") ? (bool) v["on"] : true;
    p.source = v["source"].toString() == "nam" ? "nam" : "classic";
    p.type = v["type"].toString();
    bool known = false;
    for (auto& t : pedalTypes()) known = known || p.type == t.id;
    if (! known) p.type = "overdrive";
    p.nam = v["nam"].toString(); p.namName = v["namName"].toString();
    if (p.source == "nam" && p.nam.isEmpty()) p.source = "classic";
    p.drive = f ("drive", 5); p.tone = f ("tone", 5); p.level = f ("level", 5);
    return p;
}

// ---------------------------------------------------------------- the chain
void PedalChain::prepare (double sampleRate)
{
    sr = sampleRate;
    reset();
}

void PedalChain::reset()
{
    for (auto& s : slots) for (auto* f : { &s.pre, &s.pre2, &s.tone, &s.post }) f->reset();
}

void PedalChain::set (const std::vector<PedalSettings>& pedals)
{
    count = juce::jmin ((int) pedals.size(), PedalSettings::kMax);
    for (int i = 0; i < count; ++i)
    {
        const auto& p = pedals[(size_t) i];
        auto& s = slots[(size_t) i];
        s.on = p.on;
        s.nam = p.isNam();
        if (s.nam)
        {
            // a capture: DRIVE is the level into it, LEVEL the level out, TONE a tilt after it
            s.in = dbToGain ((p.drive - 5.0f) * 2.4f);
            s.out = dbToGain ((p.level - 5.0f) * 3.0f);
            s.tone.set (Biquad::highshelf, sr, 1800, 0.707, (p.tone - 5.0f) * 1.6f);
            continue;
        }
        s.kind = p.type == "boost" ? 0 : p.type == "distortion" ? 2 : p.type == "fuzz" ? 3 : 1;
        switch (s.kind)
        {
            case 0:   // boost: up to +20 dB, clean
                s.drive = dbToGain (p.drive * 2.0f);
                s.tone.set (Biquad::highshelf, sr, 1500, 0.707, (p.tone - 5.0f) * 1.4f);
                s.out = dbToGain ((p.level - 5.0f) * 2.0f);
                break;
            case 1:   // overdrive: the lows are clipped less than the mids and highs, mixed back over the clean signal
                s.pre.set (Biquad::highpass, sr, 320, 0.5);
                s.pre2.set (Biquad::lowpass, sr, 5200, 0.7);
                s.drive = dbToGain (10.0f + p.drive * 3.4f);
                s.tone.set (Biquad::lowpass, sr, 700.0 + p.tone * 700.0, 0.7);
                s.out = 0.6f * dbToGain ((p.level - 5.0f) * 2.4f);
                break;
            case 2:   // distortion: everything above the lows, clipped hard
                s.pre.set (Biquad::highpass, sr, 90, 0.7);
                s.pre2.set (Biquad::lowpass, sr, 6000, 0.7);
                s.drive = dbToGain (12.0f + p.drive * 3.5f);
                s.tone.set (Biquad::lowpass, sr, 1000.0 + p.tone * 800.0, 0.7);
                s.post.set (Biquad::highpass, sr, 60, 0.7);
                s.out = 0.35f * dbToGain ((p.level - 5.0f) * 2.4f);
                break;
            default:  // fuzz: lots of gain, clipped unevenly (the buzz), the DC that leaves taken off
                s.pre.set (Biquad::highpass, sr, 110, 0.7);
                s.pre2.set (Biquad::lowpass, sr, 4000, 0.7);
                s.drive = dbToGain (20.0f + p.drive * 2.8f);
                s.bias = 0.3f;
                s.tone.set (Biquad::lowpass, sr, 500.0 + p.tone * 600.0, 0.7);
                s.post.set (Biquad::highpass, sr, 30, 0.7);
                s.out = 0.3f * dbToGain ((p.level - 5.0f) * 2.4f);
                break;
        }
    }
}

int PedalChain::process (float* io, int n) noexcept
{
    int latency = 0;
    for (int i = 0; i < count; ++i) latency += processOne (i, io, n);
    return latency;
}

int PedalChain::processOne (int i, float* io, int n) noexcept
{
    if (i < 0 || i >= count) return 0;
    int latency = 0;
    {
        auto& s = slots[(size_t) i];
        if (! s.on) return 0;
        if (s.nam)
        {
            auto* cap = caps[(size_t) i];
            if (cap == nullptr) return 0;   // missing, or still loading: bypassed
            juce::FloatVectorOperations::multiply (io, s.in, n);
            cap->process (io, n);
            latency += cap->latencySamples();
            for (int k = 0; k < n; ++k) io[k] = s.tone.process (io[k]) * s.out;
            return latency;
        }
        switch (s.kind)
        {
            case 0:
                for (int k = 0; k < n; ++k) io[k] = s.tone.process (io[k] * s.drive) * s.out;
                break;
            case 1:
                for (int k = 0; k < n; ++k)
                {
                    const float x = io[k];
                    const float clipped = std::tanh (s.drive * s.pre2.process (s.pre.process (x)));
                    io[k] = s.tone.process (x + 0.5f * clipped) * s.out;
                }
                break;
            case 2:
                for (int k = 0; k < n; ++k)
                {
                    const float v = s.drive * s.pre2.process (s.pre.process (io[k]));
                    const float y = juce::jlimit (-1.0f, 1.0f, v * (1.0f - 0.15f * std::fabs (juce::jlimit (-1.0f, 1.0f, v))));
                    io[k] = s.post.process (s.tone.process (std::tanh (2.0f * y))) * s.out;
                }
                break;
            default:
                for (int k = 0; k < n; ++k)
                {
                    const float v = s.drive * s.pre2.process (s.pre.process (io[k])) + s.bias;
                    const float y = v > 0 ? std::tanh (v) : juce::jmax (-0.6f, std::tanh (1.5f * v));
                    io[k] = s.tone.process (s.post.process (y)) * s.out;
                }
                break;
        }
    }
    return latency;
}

int PedalChain::latencyFor (const std::vector<PedalSettings>& pedals, double sampleRate)
{
    int captures = 0;
    for (int i = 0; i < juce::jmin ((int) pedals.size(), PedalSettings::kMax); ++i)
        if (pedals[(size_t) i].on && pedals[(size_t) i].isNam()) ++captures;
    return captures * NamCapture::resampleLatency (sampleRate, 48000.0);
}
