// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "FxStrip.h"
#include "FxProcessor.h"

// =============================================================================== the settings
juce::String FxStrip::slotName (const juce::String& id)
{
    if (id == "filter") return "Filter";
    if (id == "drive")  return "Drive";
    if (id == "eq")     return "EQ";
    if (id == "comp")   return "Compressor";
    if (id == "mod")    return "Modulation";
    if (id == "delay")  return "Delay";
    if (id == "reverb") return "Reverb";
    return id;
}

bool FxStrip::isOn (const juce::String& s) const
{
    if (s == "filter") return filter.on;
    if (s == "drive")  return drive.on;
    if (s == "eq")     return eq.on;
    if (s == "comp")   return comp.on;
    if (s == "mod")    return mod.on;
    if (s == "delay")  return delay.on;
    if (s == "reverb") return reverb.on;
    return false;
}

void FxStrip::setOn (const juce::String& s, bool on)
{
    if (s == "filter") filter.on = on;
    else if (s == "drive")  drive.on = on;
    else if (s == "eq")     eq.on = on;
    else if (s == "comp")   comp.on = on;
    else if (s == "mod")    mod.on = on;
    else if (s == "delay")  delay.on = on;
    else if (s == "reverb") reverb.on = on;
}

juce::String FxStrip::summary() const
{
    juce::StringArray on;
    for (auto& id : slotIds()) if (isOn (id)) on.add (slotName (id));
    return on.joinIntoString (", ");
}

float FxStrip::delayMs (const Delay& d, double bpm)
{
    if (d.sync == "off" || bpm <= 0) return juce::jlimit (20.0f, 2000.0f, d.time);
    const double q = 60000.0 / bpm;   // a quarter note
    double ms = q;
    if (d.sync == "1/8")       ms = q / 2;
    else if (d.sync == "1/8d") ms = q * 0.75;
    else if (d.sync == "1/16") ms = q / 4;
    else if (d.sync == "1/4t") ms = q * 2.0 / 3.0;
    return (float) juce::jlimit (20.0, 2000.0, ms);
}

namespace
{
    float num (const juce::var& o, const char* key, float def, float lo, float hi)
    {
        const auto v = o.getProperty (key, juce::var());
        if (v.isVoid() || ! (v.isDouble() || v.isInt() || v.isInt64())) return def;
        const float f = (float) (double) v;
        return std::isfinite (f) ? juce::jlimit (lo, hi, f) : def;
    }
    juce::String pick (const juce::var& o, const char* key, const juce::String& def, const juce::StringArray& allowed)
    {
        const auto s = o.getProperty (key, def).toString();
        return allowed.contains (s) ? s : def;
    }
    bool flag (const juce::var& o, const char* key, bool def) { return (bool) o.getProperty (key, def); }
}

juce::var FxStrip::toVar() const
{
    const FxStrip def;
    auto* o = new juce::DynamicObject();
    auto slot = [&] (const char* key, std::function<void (juce::DynamicObject&)> fill)
    {
        auto* s = new juce::DynamicObject();
        fill (*s);
        o->setProperty (key, juce::var (s));
    };
    if (! (filter == def.filter)) slot ("filter", [&] (auto& s) { s.setProperty ("on", filter.on); s.setProperty ("type", filter.type); s.setProperty ("cutoff", filter.cutoff); s.setProperty ("resonance", filter.resonance); });
    if (! (drive == def.drive))   slot ("drive",  [&] (auto& s) { s.setProperty ("on", drive.on); s.setProperty ("type", drive.type); s.setProperty ("amount", drive.amount); s.setProperty ("tone", drive.tone); s.setProperty ("mix", drive.mix); });
    if (! (eq == def.eq))         slot ("eq",     [&] (auto& s) { s.setProperty ("on", eq.on); s.setProperty ("low", eq.low); s.setProperty ("mid", eq.mid); s.setProperty ("midFreq", eq.midFreq); s.setProperty ("high", eq.high); });
    if (! (comp == def.comp))     slot ("comp",   [&] (auto& s) { s.setProperty ("on", comp.on); s.setProperty ("threshold", comp.threshold); s.setProperty ("ratio", comp.ratio); s.setProperty ("attack", comp.attack); s.setProperty ("release", comp.release); s.setProperty ("makeup", comp.makeup); });
    if (! (mod == def.mod))       slot ("mod",    [&] (auto& s) { s.setProperty ("on", mod.on); s.setProperty ("type", mod.type); s.setProperty ("rate", mod.rate); s.setProperty ("depth", mod.depth); s.setProperty ("mix", mod.mix); });
    if (! (delay == def.delay))   slot ("delay",  [&] (auto& s) { s.setProperty ("on", delay.on); s.setProperty ("time", delay.time); s.setProperty ("sync", delay.sync); s.setProperty ("feedback", delay.feedback); s.setProperty ("mix", delay.mix); s.setProperty ("pingPong", delay.pingPong); });
    if (! (reverb == def.reverb)) slot ("reverb", [&] (auto& s) { s.setProperty ("on", reverb.on); s.setProperty ("size", reverb.size); s.setProperty ("damping", reverb.damping); s.setProperty ("mix", reverb.mix); });
    return juce::var (o);
}

FxStrip FxStrip::fromVar (const juce::var& v)
{
    FxStrip f;
    if (! v.isObject()) return f;
    if (auto s = v["filter"]; s.isObject())
    {
        f.filter.on = flag (s, "on", false);
        f.filter.type = pick (s, "type", "low", { "low", "high", "band" });
        f.filter.cutoff = num (s, "cutoff", 4000, 40, 18000);
        f.filter.resonance = num (s, "resonance", 1, 0, 10);
    }
    if (auto s = v["drive"]; s.isObject())
    {
        f.drive.on = flag (s, "on", false);
        f.drive.type = pick (s, "type", "soft", { "soft", "hard", "fuzz", "crush" });
        f.drive.amount = num (s, "amount", 4, 0, 10);
        f.drive.tone = num (s, "tone", 6, 0, 10);
        f.drive.mix = num (s, "mix", 100, 0, 100);
    }
    if (auto s = v["eq"]; s.isObject())
    {
        f.eq.on = flag (s, "on", false);
        f.eq.low = num (s, "low", 0, -15, 15);
        f.eq.mid = num (s, "mid", 0, -15, 15);
        f.eq.midFreq = num (s, "midFreq", 1000, 200, 5000);
        f.eq.high = num (s, "high", 0, -15, 15);
    }
    if (auto s = v["comp"]; s.isObject())
    {
        f.comp.on = flag (s, "on", false);
        f.comp.threshold = num (s, "threshold", -18, -50, 0);
        f.comp.ratio = num (s, "ratio", 4, 1, 20);
        f.comp.attack = num (s, "attack", 10, 0.5f, 100);
        f.comp.release = num (s, "release", 150, 20, 1000);
        f.comp.makeup = num (s, "makeup", 0, 0, 24);
    }
    if (auto s = v["mod"]; s.isObject())
    {
        f.mod.on = flag (s, "on", false);
        f.mod.type = pick (s, "type", "chorus", { "chorus", "flanger", "tremolo", "vibrato" });
        f.mod.rate = num (s, "rate", 1, 0.05f, 10);
        f.mod.depth = num (s, "depth", 50, 0, 100);
        f.mod.mix = num (s, "mix", 50, 0, 100);
    }
    if (auto s = v["delay"]; s.isObject())
    {
        f.delay.on = flag (s, "on", false);
        f.delay.time = num (s, "time", 375, 20, 2000);
        f.delay.sync = pick (s, "sync", "off", { "off", "1/4", "1/8", "1/8d", "1/16", "1/4t" });
        f.delay.feedback = num (s, "feedback", 35, 0, 95);
        f.delay.mix = num (s, "mix", 25, 0, 100);
        f.delay.pingPong = flag (s, "pingPong", false);
    }
    if (auto s = v["reverb"]; s.isObject())
    {
        f.reverb.on = flag (s, "on", false);
        f.reverb.size = num (s, "size", 50, 0, 100);
        f.reverb.damping = num (s, "damping", 50, 0, 100);
        f.reverb.mix = num (s, "mix", 25, 0, 100);
    }
    return f;
}

// =============================================================================== the sound
FxProcessor::FxProcessor() = default;
FxProcessor::~FxProcessor() = default;

void FxProcessor::prepare (double sampleRate, int block)
{
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    maxBlock = juce::jmax (1, block);
    modL.assign ((size_t) (sr * 0.06) + 8, 0.0f);
    modR.assign (modL.size(), 0.0f);
    dlL.assign ((size_t) (sr * 2.05) + 8, 0.0f);
    dlR.assign (dlL.size(), 0.0f);
    reverb.setSampleRate (sr);
    reset();
}

void FxProcessor::reset() noexcept
{
    for (int c = 0; c < 2; ++c) { svfIc1[c] = svfIc2[c] = 0; driveLp[c] = crushHold[c] = 0; modFb[c] = 0; dlDamp[c] = 0; }
    filterCut = -1; crushCount = 0;
    eqLow.reset(); eqMid.reset(); eqHigh.reset(); eqSetValid = false;
    compEnv = 0;
    std::fill (modL.begin(), modL.end(), 0.0f); std::fill (modR.begin(), modR.end(), 0.0f);
    modPos = 0; modPhase = 0;
    std::fill (dlL.begin(), dlL.end(), 0.0f); std::fill (dlR.begin(), dlR.end(), 0.0f);
    dlPos = 0; dlTime = -1;
    reverb.reset();
    was = FxStrip();
}

void FxProcessor::process (const FxStrip& fx, float* L, float* R, int n, double bpm) noexcept
{
    if (sr <= 0 || n <= 0) return;
    // a slot that's just been switched on starts from silence (no tail left from when it was last on)
    if (fx.filter.on && ! was.filter.on) { for (int c = 0; c < 2; ++c) svfIc1[c] = svfIc2[c] = 0; filterCut = -1; }
    if (fx.drive.on && ! was.drive.on)   { for (int c = 0; c < 2; ++c) driveLp[c] = crushHold[c] = 0; crushCount = 0; }
    if (fx.eq.on && ! was.eq.on)         { eqLow.reset(); eqMid.reset(); eqHigh.reset(); }
    if (fx.comp.on && ! was.comp.on)     compEnv = 0;
    if (fx.mod.on && ! was.mod.on)       { std::fill (modL.begin(), modL.end(), 0.0f); std::fill (modR.begin(), modR.end(), 0.0f); modFb[0] = modFb[1] = 0; }
    if (fx.delay.on && ! was.delay.on)   { std::fill (dlL.begin(), dlL.end(), 0.0f); std::fill (dlR.begin(), dlR.end(), 0.0f); dlTime = -1; dlDamp[0] = dlDamp[1] = 0; }
    if (fx.reverb.on && ! was.reverb.on) reverb.reset();
    was.filter.on = fx.filter.on; was.drive.on = fx.drive.on; was.eq.on = fx.eq.on; was.comp.on = fx.comp.on;
    was.mod.on = fx.mod.on; was.delay.on = fx.delay.on; was.reverb.on = fx.reverb.on;

    if (fx.filter.on) filterBlock (fx.filter, L, R, n);
    if (fx.drive.on)  driveBlock (fx.drive, L, R, n);
    if (fx.eq.on)     eqBlock (fx.eq, L, R, n);
    if (fx.comp.on)   compBlock (fx.comp, L, R, n);
    if (fx.mod.on)    modBlock (fx.mod, L, R, n);
    if (fx.delay.on)  delayBlock (fx.delay, bpm, L, R, n);
    if (fx.reverb.on) reverbBlock (fx.reverb, L, R, n);
}

// ---- filter: low-, high- or band-pass, with resonance (a TPT state-variable filter)
void FxProcessor::filterBlock (const FxStrip::Filter& f, float* L, float* R, int n) noexcept
{
    const float target = juce::jlimit (20.0f, (float) (sr * 0.45), f.cutoff);
    filterCut = filterCut < 0 ? target : filterCut + (target - filterCut) * 0.35f;   // a turned knob glides
    const float g = (float) std::tan (juce::MathConstants<double>::pi * filterCut / sr);
    const float q = 0.55f + f.resonance * 1.2f;
    const float k = 1.0f / q;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const int mode = f.type == "high" ? 1 : f.type == "band" ? 2 : 0;
    float* ch[2] = { L, R };
    for (int c = 0; c < 2; ++c)
    {
        float ic1 = svfIc1[c], ic2 = svfIc2[c];
        for (int i = 0; i < n; ++i)
        {
            const float x = ch[c][i];
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
            ch[c][i] = mode == 0 ? v2 : mode == 1 ? x - k * v1 - v2 : v1 * k;   // (band-pass at unity in the middle)
        }
        svfIc1[c] = ic1; svfIc2[c] = ic2;
    }
}

// ---- drive: soft saturation, hard clipping, a lopsided fuzz, or a bit-crusher
void FxProcessor::driveBlock (const FxStrip::Drive& d, float* L, float* R, int n) noexcept
{
    const float amt = juce::jlimit (0.0f, 10.0f, d.amount);
    const float pre = juce::Decibels::decibelsToGain (amt * 3.6f);             // up to +36 dB into the shaper
    const float post = juce::Decibels::decibelsToGain (-amt * 2.2f);           // roughly level-matched
    const float wet = d.mix / 100.0f;
    const float fc = 800.0f * std::pow (20.0f, juce::jlimit (0.0f, 10.0f, d.tone) / 10.0f);   // 800 Hz .. 16 kHz
    const float lp = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (fc, (float) (sr * 0.45)) / (float) sr);
    const int type = d.type == "hard" ? 1 : d.type == "fuzz" ? 2 : d.type == "crush" ? 3 : 0;
    // crush: fewer bits and a lower rate as the amount goes up
    const float levels = std::pow (2.0f, 15.0f - amt * 1.25f);
    const float hold = 1.0f + amt * 1.6f;
    float* ch[2] = { L, R };
    float count = crushCount;
    for (int c = 0; c < 2; ++c)
    {
        count = crushCount;
        float z = driveLp[c], held = crushHold[c];
        for (int i = 0; i < n; ++i)
        {
            const float x = ch[c][i];
            float y;
            if (type == 3)
            {
                if ((count += 1.0f) >= hold) { count -= hold; held = std::round (x * levels) / levels; }
                y = held;
            }
            else
            {
                const float v = x * pre;
                y = type == 0 ? std::tanh (v)
                  : type == 1 ? juce::jlimit (-1.0f, 1.0f, v)
                              : std::tanh (v + 0.35f) - 0.33638f;   // tanh (0.35): no DC at rest
                y *= post;
            }
            z += lp * (y - z);
            ch[c][i] = x + wet * (z - x);
        }
        driveLp[c] = z; crushHold[c] = held;
    }
    crushCount = count;
}

// ---- EQ: low shelf (120 Hz), a sweepable mid, high shelf (6 kHz)
void FxProcessor::Biquad::lowShelf (double sr, double f, double dB) noexcept
{
    const double A = std::pow (10.0, dB / 40.0), w = juce::MathConstants<double>::twoPi * f / sr;
    const double cw = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sa = 2.0 * std::sqrt (A) * al;
    const double a0 = (A + 1) + (A - 1) * cw + sa;
    b0 = (float) (A * ((A + 1) - (A - 1) * cw + sa) / a0);
    b1 = (float) (2 * A * ((A - 1) - (A + 1) * cw) / a0);
    b2 = (float) (A * ((A + 1) - (A - 1) * cw - sa) / a0);
    a1 = (float) (-2 * ((A - 1) + (A + 1) * cw) / a0);
    a2 = (float) (((A + 1) + (A - 1) * cw - sa) / a0);
}

void FxProcessor::Biquad::highShelf (double sr, double f, double dB) noexcept
{
    const double A = std::pow (10.0, dB / 40.0), w = juce::MathConstants<double>::twoPi * f / sr;
    const double cw = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt (2.0), sa = 2.0 * std::sqrt (A) * al;
    const double a0 = (A + 1) - (A - 1) * cw + sa;
    b0 = (float) (A * ((A + 1) + (A - 1) * cw + sa) / a0);
    b1 = (float) (-2 * A * ((A - 1) + (A + 1) * cw) / a0);
    b2 = (float) (A * ((A + 1) + (A - 1) * cw - sa) / a0);
    a1 = (float) (2 * ((A - 1) - (A + 1) * cw) / a0);
    a2 = (float) (((A + 1) - (A - 1) * cw - sa) / a0);
}

void FxProcessor::Biquad::peak (double sr, double f, double q, double dB) noexcept
{
    const double A = std::pow (10.0, dB / 40.0), w = juce::MathConstants<double>::twoPi * f / sr;
    const double cw = std::cos (w), al = std::sin (w) / (2.0 * q);
    const double a0 = 1 + al / A;
    b0 = (float) ((1 + al * A) / a0);
    b1 = (float) (-2 * cw / a0);
    b2 = (float) ((1 - al * A) / a0);
    a1 = (float) (-2 * cw / a0);
    a2 = (float) ((1 - al / A) / a0);
}

void FxProcessor::eqBlock (const FxStrip::Eq& e, float* L, float* R, int n) noexcept
{
    if (! eqSetValid || ! (eqSet == e))
    {
        eqLow.lowShelf (sr, 120.0, e.low);
        eqMid.peak (sr, juce::jlimit (100.0, sr * 0.4, (double) e.midFreq), 0.9, e.mid);
        eqHigh.highShelf (sr, juce::jmin (6000.0, sr * 0.4), e.high);
        eqSet = e; eqSetValid = true;
    }
    const bool lo = e.low != 0, mi = e.mid != 0, hi = e.high != 0;
    float* ch[2] = { L, R };
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            float x = ch[c][i];
            if (lo) x = eqLow.run (x, c);
            if (mi) x = eqMid.run (x, c);
            if (hi) x = eqHigh.run (x, c);
            ch[c][i] = x;
        }
}

// ---- compressor: stereo-linked, peak-sensing, with a soft 6 dB knee
void FxProcessor::compBlock (const FxStrip::Comp& c, float* L, float* R, int n) noexcept
{
    const float att = std::exp (-1.0f / (juce::jmax (0.5f, c.attack) * 0.001f * (float) sr));
    const float rel = std::exp (-1.0f / (juce::jmax (20.0f, c.release) * 0.001f * (float) sr));
    const float slope = 1.0f - 1.0f / juce::jmax (1.0f, c.ratio), knee = 6.0f;
    float env = compEnv;
    for (int i = 0; i < n; ++i)
    {
        const float level = juce::jmax (std::abs (L[i]), std::abs (R[i]));
        env = level > env ? att * env + (1 - att) * level : rel * env + (1 - rel) * level;
        const float over = juce::Decibels::gainToDecibels (env, -120.0f) - c.threshold;
        float gr = 0;
        if (over >= knee / 2) gr = slope * over;
        else if (over > -knee / 2) gr = slope * (over + knee / 2) * (over + knee / 2) / (2 * knee);
        const float g = juce::Decibels::decibelsToGain (c.makeup - gr);
        L[i] *= g; R[i] *= g;
    }
    compEnv = env;
}

// ---- modulation: chorus, flanger and vibrato (a short swept delay line), or tremolo (volume)
void FxProcessor::modBlock (const FxStrip::Mod& m, float* L, float* R, int n) noexcept
{
    const double inc = juce::MathConstants<double>::twoPi * juce::jlimit (0.05f, 10.0f, m.rate) / sr;
    const float depth = juce::jlimit (0.0f, 100.0f, m.depth) / 100.0f, mix = juce::jlimit (0.0f, 100.0f, m.mix) / 100.0f;
    if (m.type == "tremolo")
    {
        for (int i = 0; i < n; ++i)
        {
            const float g = 1.0f - mix * depth * (0.5f + 0.5f * (float) std::sin (modPhase));
            L[i] *= g; R[i] *= g;
            if ((modPhase += inc) > juce::MathConstants<double>::twoPi) modPhase -= juce::MathConstants<double>::twoPi;
        }
        return;
    }
    const int type = m.type == "flanger" ? 1 : m.type == "vibrato" ? 2 : 0;
    const float base = (type == 1 ? 0.0012f : type == 2 ? 0.006f : 0.012f) * (float) sr;
    const float swing = (type == 1 ? 0.0035f : type == 2 ? 0.005f : 0.008f) * (float) sr * depth;
    const float fb = type == 1 ? 0.55f * depth + 0.15f : 0.0f;
    const float wet = type == 2 ? 1.0f : mix;
    const int size = (int) modL.size();
    if (size < 8) return;
    auto read = [size] (const std::vector<float>& buf, int pos, float delay)
    {
        float rp = (float) pos - delay;
        while (rp < 0) rp += (float) size;
        const int i0 = (int) rp; const float fr = rp - (float) i0;
        const float a = buf[(size_t) (i0 % size)], b = buf[(size_t) ((i0 + 1) % size)];
        return a + fr * (b - a);
    };
    for (int i = 0; i < n; ++i)
    {
        const float lfoL = (float) std::sin (modPhase), lfoR = (float) std::sin (modPhase + juce::MathConstants<double>::halfPi);
        const float dL = juce::jlimit (1.0f, (float) size - 3, base + swing * (0.5f + 0.5f * lfoL));
        const float dR = juce::jlimit (1.0f, (float) size - 3, base + swing * (0.5f + 0.5f * (type == 2 ? lfoL : lfoR)));
        modL[(size_t) modPos] = L[i] + fb * modFb[0];
        modR[(size_t) modPos] = R[i] + fb * modFb[1];
        const float yL = read (modL, modPos, dL), yR = read (modR, modPos, dR);
        modFb[0] = yL; modFb[1] = yR;
        L[i] += wet * (yL - L[i]);
        R[i] += wet * (yR - R[i]);
        if (++modPos >= size) modPos = 0;
        if ((modPhase += inc) > juce::MathConstants<double>::twoPi) modPhase -= juce::MathConstants<double>::twoPi;
    }
}

// ---- delay: stereo or ping-pong, free or in time with the riff, each repeat a little darker
void FxProcessor::delayBlock (const FxStrip::Delay& d, double bpm, float* L, float* R, int n) noexcept
{
    const int size = (int) dlL.size();
    if (size < 8) return;
    const float target = juce::jlimit (1.0f, (float) size - 4, FxStrip::delayMs (d, bpm) * 0.001f * (float) sr);
    if (dlTime < 0) dlTime = target;
    const float fb = juce::jlimit (0.0f, 0.95f, d.feedback / 100.0f), mix = juce::jlimit (0.0f, 1.0f, d.mix / 100.0f);
    const float damp = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (5500.0f, (float) (sr * 0.45)) / (float) sr);
    auto read = [size] (const std::vector<float>& buf, int pos, float delay)
    {
        float rp = (float) pos - delay;
        while (rp < 0) rp += (float) size;
        const int i0 = (int) rp; const float fr = rp - (float) i0;
        const float a = buf[(size_t) (i0 % size)], b = buf[(size_t) ((i0 + 1) % size)];
        return a + fr * (b - a);
    };
    for (int i = 0; i < n; ++i)
    {
        dlTime += (target - dlTime) * 0.0007f;   // a changed time glides, like tape
        float yL = read (dlL, dlPos, dlTime), yR = read (dlR, dlPos, dlTime);
        dlDamp[0] += damp * (yL - dlDamp[0]); dlDamp[1] += damp * (yR - dlDamp[1]);
        yL = dlDamp[0]; yR = dlDamp[1];
        const float inL = L[i], inR = R[i];
        if (d.pingPong)
        {   // the input goes in on the left; each repeat crosses to the other side
            dlL[(size_t) dlPos] = std::tanh ((inL + inR) * 0.5f + fb * yR);
            dlR[(size_t) dlPos] = std::tanh (fb * yL);
        }
        else
        {
            dlL[(size_t) dlPos] = std::tanh (inL + fb * yL);
            dlR[(size_t) dlPos] = std::tanh (inR + fb * yR);
        }
        L[i] = inL + mix * yL;
        R[i] = inR + mix * yR;
        if (++dlPos >= size) dlPos = 0;
    }
}

// ---- reverb (JUCE's Freeverb)
void FxProcessor::reverbBlock (const FxStrip::Reverb& r, float* L, float* R, int n) noexcept
{
    const float m = juce::jlimit (0.0f, 1.0f, r.mix / 100.0f);
    juce::Reverb::Parameters p;
    p.roomSize = 0.3f + 0.68f * juce::jlimit (0.0f, 1.0f, r.size / 100.0f);
    p.damping = juce::jlimit (0.0f, 1.0f, r.damping / 100.0f);
    p.wetLevel = m * 0.45f;
    p.dryLevel = 1.0f - m * 0.35f;
    p.width = 1.0f;
    p.freezeMode = 0.0f;
    if (p.roomSize != revParams.roomSize || p.damping != revParams.damping || p.wetLevel != revParams.wetLevel || p.dryLevel != revParams.dryLevel)
    {
        reverb.setParameters (p);
        revParams = p;
    }
    reverb.processStereo (L, R, n);
}

// ---- 2.4.5: FX presets
namespace FxPresets
{
const std::vector<Preset>& builtIn()
{
    static const std::vector<Preset> list = []
    {
        std::vector<Preset> v;
        auto add = [&v] (const char* name, auto&& set) { FxStrip f; set (f); v.push_back ({ name, f }); };
        add ("Slapback", [] (FxStrip& f) { f.delay.on = true; f.delay.time = 110; f.delay.feedback = 10; f.delay.mix = 30; });
        add ("Dotted-eighth echo", [] (FxStrip& f) { f.delay.on = true; f.delay.sync = "1/8d"; f.delay.feedback = 40; f.delay.mix = 28; });
        add ("Dub echo", [] (FxStrip& f) { f.filter.on = true; f.filter.type = "low"; f.filter.cutoff = 3200; f.filter.resonance = 2;
                                           f.delay.on = true; f.delay.sync = "1/4"; f.delay.feedback = 62; f.delay.mix = 35; f.delay.pingPong = true; });
        add ("Big room", [] (FxStrip& f) { f.reverb.on = true; f.reverb.size = 80; f.reverb.damping = 40; f.reverb.mix = 35; });
        add ("Ambient swell", [] (FxStrip& f) { f.delay.on = true; f.delay.sync = "1/4"; f.delay.feedback = 60; f.delay.mix = 30;
                                                f.reverb.on = true; f.reverb.size = 92; f.reverb.damping = 30; f.reverb.mix = 45; });
        add ("Wide chorus", [] (FxStrip& f) { f.mod.on = true; f.mod.type = "chorus"; f.mod.rate = 0.8f; f.mod.depth = 60; f.mod.mix = 50; });
        add ("Jet flanger", [] (FxStrip& f) { f.mod.on = true; f.mod.type = "flanger"; f.mod.rate = 0.25f; f.mod.depth = 75; f.mod.mix = 50; });
        add ("Tremolo", [] (FxStrip& f) { f.mod.on = true; f.mod.type = "tremolo"; f.mod.rate = 5; f.mod.depth = 70; f.mod.mix = 100; });
        add ("Tight comp", [] (FxStrip& f) { f.comp.on = true; f.comp.threshold = -24; f.comp.ratio = 4; f.comp.attack = 5; f.comp.release = 120; f.comp.makeup = 6; });
        add ("Telephone", [] (FxStrip& f) { f.filter.on = true; f.filter.type = "band"; f.filter.cutoff = 1500; f.filter.resonance = 3;
                                            f.drive.on = true; f.drive.type = "soft"; f.drive.amount = 3; f.drive.tone = 7; });
        add ("Lo-fi", [] (FxStrip& f) { f.drive.on = true; f.drive.type = "crush"; f.drive.amount = 5; f.drive.mix = 60;
                                        f.filter.on = true; f.filter.type = "low"; f.filter.cutoff = 5000; f.filter.resonance = 1; });
        add ("Bright and present", [] (FxStrip& f) { f.eq.on = true; f.eq.low = -3; f.eq.mid = 2; f.eq.midFreq = 2500; f.eq.high = 4; });
        return v;
    }();
    return list;
}

std::vector<Preset> mine (juce::PropertySet& s)
{
    std::vector<Preset> v;
    const auto all = juce::JSON::parse (s.getValue (settingsKey, "[]"));
    if (auto* a = all.getArray())
        for (auto& p : *a)
        {
            const auto name = p.getProperty ("name", "").toString().trim();
            if (name.isNotEmpty()) v.push_back ({ name, FxStrip::fromVar (p["fx"]) });
        }
    std::sort (v.begin(), v.end(), [] (const Preset& a, const Preset& b) { return a.name.compareNatural (b.name) < 0; });
    return v;
}

static void write (juce::PropertySet& s, const std::vector<Preset>& v)
{
    juce::Array<juce::var> a;
    for (auto& p : v)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("name", p.name);
        o->setProperty ("fx", p.fx.toVar());
        a.add (juce::var (o));
    }
    s.setValue (settingsKey, juce::JSON::toString (juce::var (a), true));
}

void save (juce::PropertySet& s, const juce::String& name, const FxStrip& fx)
{
    auto v = mine (s);
    const auto n = name.trim();
    if (n.isEmpty()) return;
    v.erase (std::remove_if (v.begin(), v.end(), [&] (const Preset& p) { return p.name.equalsIgnoreCase (n); }), v.end());
    v.push_back ({ n, fx });
    write (s, v);
}

void remove (juce::PropertySet& s, const juce::String& name)
{
    auto v = mine (s);
    v.erase (std::remove_if (v.begin(), v.end(), [&] (const Preset& p) { return p.name == name; }), v.end());
    write (s, v);
}
}
