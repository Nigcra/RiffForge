// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Drums.h"
#include "DrumPatterns.h"

using namespace rf;

// x = hit, X = accent, . = rest. 16 steps = one bar of 16ths in 4/4.
// Lane order: crash, ride, ohh, chh, tom, snare, kick
const char* laneLabel (int lane)
{
    static const char* names[] = { "Crash", "Ride", "Open Hat", "Hi-Hat", "Tom", "Snare", "Kick",
                                   "Crash 2", "China", "Splash", "Ride Bell", "Hat Pedal", "High Tom", "Mid Tom", "Low Tom", "Floor Tom", "Floor Tom 2" };
    static_assert (sizeof (names) / sizeof (names[0]) == Lane::count);
    return names[juce::jlimit (0, Lane::count - 1, lane)];
}

void setPatternFromStyle (DrumPart& d, const juce::String& style, int stepsPerBar)
{
    auto p = DrumPatterns::get().findByName (style);
    if (! p) p = DrumPatterns::get().find ("rf:rock");
    if (p) p->applyTo (d, stepsPerBar / 4);
}

void fitWholeRiff (DrumPart& d, int riffBars)
{
    riffBars = juce::jlimit (1, 64, riffBars);
    if (! d.wholeRiff || d.bars == riffBars || d.bars < 1) return;
    const int spb = d.stepsPerBar(), old = d.bars, tail = juce::jmin (4, old);
    auto fit = [&] (std::vector<uint8_t>& p)
    {
        std::vector<uint8_t> n ((size_t) (spb * riffBars), 0);
        for (int b = 0; b < riffBars; ++b)
        {
            const int from = b < old ? b : old - tail + (b - old) % tail;
            for (int i = 0; i < spb; ++i)
                if (const auto at = (size_t) (from * spb + i); at < p.size()) n[(size_t) (b * spb + i)] = p[at];
        }
        p = std::move (n);
    };
    for (auto& p : d.pattern) fit (p);
    for (auto& v : d.vel) if (! v.empty()) fit (v);
    for (auto& v : d.art) if (! v.empty()) fit (v);
    for (auto& v : d.feel) if (! v.empty()) fit (v);
    d.bars = riffBars;
}

void resizePattern (DrumPart& d, int stepsPerBar)
{
    const int bars = juce::jmax (1, d.bars), oldSpb = d.stepsPerBar();
    auto resize = [&] (std::vector<uint8_t>& p)
    {
        std::vector<uint8_t> n ((size_t) (stepsPerBar * bars), 0);
        for (int b = 0; b < bars && oldSpb > 0; ++b)
            for (int i = 0; i < stepsPerBar; ++i)
            {
                const size_t from = (size_t) (b * oldSpb + i % oldSpb);
                if (from < p.size()) n[(size_t) (b * stepsPerBar + i)] = p[from];
            }
        p = std::move (n);
    };
    for (auto& v : d.vel) if (! v.empty()) resize (v);
    for (auto& v : d.art) if (! v.empty()) resize (v);
    for (auto& v : d.feel) if (! v.empty()) resize (v);
    for (auto& p : d.pattern) resize (p);
}

void setGridRes (DrumPart& d, int res)
{
    res = juce::jlimit (1, 16, res);
    const int old = juce::jmax (1, d.res);
    if (res == old) return;
    const int len = d.length(), newLen = (int) ((juce::int64) len * res / old);
    auto rank = [] (int x) { return x == Step::accent ? 3 : x == Step::hit ? 2 : x == Step::ghost ? 1 : 0; };
    for (int l = 0; l < Lane::count; ++l)
    {
        std::vector<uint8_t> n ((size_t) newLen, 0), nv, na;
        auto& p = d.pattern[(size_t) l];
        auto& v = d.vel[(size_t) l];
        auto& a = d.art[(size_t) l];
        d.feel[(size_t) l].clear();   // (a new grid: the hits move, so their feel no longer fits)
        if (! v.empty()) nv.assign ((size_t) newLen, 0);
        if (! a.empty()) na.assign ((size_t) newLen, 0);
        for (int k = 0; k < len && k < (int) p.size(); ++k)
        {
            if (! p[(size_t) k]) continue;
            const int to = (int) std::lround ((double) k * res / old) % juce::jmax (1, newLen);
            if (rank (p[(size_t) k]) > rank (n[(size_t) to]))
            {
                n[(size_t) to] = p[(size_t) k];
                if (! nv.empty() && k < (int) v.size()) nv[(size_t) to] = v[(size_t) k];
                if (! na.empty() && k < (int) a.size()) na[(size_t) to] = a[(size_t) k];
            }
        }
        p = std::move (n); v = std::move (nv); a = std::move (na);
    }
    d.res = res;
}

double drumSwing (const DrumPart& d, int i, double stepDur)
{
    // (2.4.6: res is steps to a beat, and in x/8 a beat is an eighth: steps to a quarter are res * unit / 4)
    const int res = juce::jmax (1, d.res * Riff::validUnit (d.beatUnit) / 4);
    if (d.swing <= 0 || res % 4 != 0) return 0;
    const int sub = res / 4;   // steps to a 16th
    return swingOffset (i / sub, stepDur * sub, d.swing, d.unit);
}

PlayedStep playedStep (const DrumPart& d, int lane, int k)
{
    const auto& L = d.pattern[(size_t) lane];
    const int len = (int) L.size();
    if (len == 0) return {};
    k = ((k % len) + len) % len;
    const int spb = juce::jmax (1, d.stepsPerBar()), i = k % spb, res = juce::jmax (1, d.res);
    int v = L[(size_t) k];
    const float x = juce::jlimit (0.0f, 1.0f, d.intensity);
    const bool timeLane = lane == Lane::chh || lane == Lane::ride;

    if (x < 0.5f)
    {
        const float calm = (0.5f - x) * 2.0f;   // 0..1
        if (v == Step::ghost && calm > 0.3f) v = Step::off;
        if (v == Step::accent && calm > 0.5f) v = Step::hit;
        if (timeLane && v && ! onDiv (i, 2, res) && calm > 0.4f)
        {
            // 16ths on the hats or ride thin to 8ths, if the 8ths are there to keep time
            bool eighths = false;
            for (int j = 0; j < len && ! eighths; ++j) eighths = onDiv (j % spb, 2, res) && L[(size_t) j] != 0;
            if (eighths) v = Step::off;
        }
        if (Lane::isTom (lane) && calm > 0.8f) v = Step::off;
        // open hats close up
        if (calm > 0.6f)
        {
            if (lane == Lane::ohh) v = Step::off;
            else if (lane == Lane::chh && ! v && d.pattern[Lane::ohh][(size_t) k] != 0) v = Step::hit;
        }
    }
    else if (x > 0.5f)
    {
        const float hard = (x - 0.5f) * 2.0f;   // 0..1
        if (v == Step::hit && onDiv (i, 1, res) && (timeLane || lane == Lane::snare || lane == Lane::kick) && hard > 0.5f) v = Step::accent;
        if (v == Step::ghost && hard > 0.8f) v = Step::hit;
        if (lane == Lane::chh && v == Step::off && onDiv (i, 2, res) && hard > 0.4f)
        {
            // hats on the beat only: fill them in to 8ths (unless an open hat or the ride is there)
            bool onBeatsOnly = true, any = false;
            for (int j = 0; j < len; ++j) if (L[(size_t) j]) { any = true; onBeatsOnly = onBeatsOnly && onDiv (j % spb, 1, res); }
            if (any && onBeatsOnly && ! d.pattern[Lane::ohh][(size_t) k] && ! d.pattern[Lane::ride][(size_t) k]) v = Step::hit;
        }
        if (lane == Lane::crash && i == 0 && hard > 0.8f) v = Step::accent;   // a crash on every bar
    }
    if (! v) return {};
    // softer or harder overall (which also picks quieter or harder samples); 2.4.6: a hit's own loudness, when dragged
    const int own = v == L[(size_t) k] ? d.velAt (lane, k) : 0;
    const float vel = juce::jlimit (0.05f, 1.0f, (own > 0 ? (float) own / 127.0f : stepVelocity (v)) * (0.6f + 0.8f * x));
    // (a sidestick or a rimshot stays one however hard the drummer plays)
    const int art = d.artAt (lane, k);
    return { v, vel, v == L[(size_t) k] || ((art == Art::stick || art == Art::rim) && L[(size_t) k] != 0) ? art : 0 };
}

namespace
{
    // A number in [0, 1) that's always the same for the same pass, step, lane and purpose (so a
    // varied pass sounds the same when it's played again, rendered or exported)
    float chance (int pass, int k, int lane, int salt)
    {
        auto h = (juce::uint32) (pass * 73856093) ^ (juce::uint32) (k * 19349663) ^ (juce::uint32) ((lane + 7) * 83492791) ^ (juce::uint32) (salt * 2654435761u);
        h ^= h >> 16; h *= 0x7feb352d; h ^= h >> 15; h *= 0x846ca68b; h ^= h >> 16;
        return (float) (h & 0xffffff) / (float) 0x1000000;
    }
}

PlayedStep riffStep (const DrumPart& d, int riffBars, int lane, int k, int pass, bool newRiff, bool songFill)
{
    const int steps = juce::jmax (1, d.stepsPerBar()), patLen = d.length();
    if (patLen <= 0) return {};
    const int bar = k / steps, i = k % steps, res = juce::jmax (1, d.res), half = juce::jmax (1, res * Riff::validUnit (d.beatUnit) / 8);   // (the last 8th)
    const auto played = playedStep (d, lane, k % patLen);
    int v = played.value;
    float vel = played.velocity;
    const int fillLen = juce::jmin (steps, res * juce::jmax (1, Riff::validUnit (d.beatUnit) / 4));   // (a quarter note's worth, in x/8 too)
    const bool fillHere = d.fill || (songFill && d.songFills);   // 2.4.6: every pass, or into the next riff
    const bool inFill = fillHere && bar == riffBars - 1 && i >= steps - fillLen;   // the last beat
    if (inFill)
    {
        if (lane == Lane::snare) v = ((i - (steps - fillLen)) % 2 == 0) ? 2 : 1;
        else if (lane == Lane::tom) v = i >= steps - half ? 2 : 0;
        else if (lane != Lane::kick) v = 0;
    }
    if (lane == Lane::crash && k == 0 && d.crashOnStart && newRiff) v = 2;

    // VARIATION: little things a drummer changes from pass to pass. Pass 0 of a riff plays it as
    // written, so the first time you hear it is the pattern you picked.
    const float x = juce::jlimit (0.0f, 1.0f, d.variation);
    bool varied = false;
    if (x > 0 && ! inFill && pass > 0)
    {
        const auto at = [&] (int ln) { return d.pattern[(size_t) ln][(size_t) (k % patLen)] != 0; };
        // now and then, a short fill into the next pass on the last two 16ths
        const bool miniFill = ! fillHere && bar == riffBars - 1 && i >= steps - half && chance (pass, 0, 99, 1) < 0.3f * x;
        // the hats open on the last 8th of a bar
        const bool openHat = ! miniFill && i == steps - half && at (Lane::chh) && chance (pass, k, 99, 2) < 0.35f * x;
        if (miniFill)
        {
            if (lane == Lane::snare) { v = i == steps - 1 ? 2 : 1; varied = true; }
            else if (lane == Lane::tom) { v = i == steps - 1 ? 1 : 0; varied = true; }
            else if (lane != Lane::kick && lane != Lane::crash) v = 0;
        }
        else if (openHat && lane == Lane::chh) v = 0;
        else if (openHat && lane == Lane::ohh) { v = 1; varied = true; }
        else if (lane == Lane::snare && ! v && ! onDiv (i, 2, res) && ! at (Lane::kick)
                 && (at (Lane::snare) || d.pattern[Lane::snare][(size_t) ((k + 1) % patLen)] != 0)
                 && chance (pass, k, lane, 3) < 0.15f * x) { v = Step::ghost; varied = true; }   // a ghost note by the backbeat
        else if (lane == Lane::snare && ! v && ! onDiv (i, 2, res) && chance (pass, k, lane, 4) < 0.05f * x) { v = Step::ghost; varied = true; }
        else if (lane == Lane::kick && ! v && onDiv (i, 2, res) && ! onDiv (i, 1, res) && ! at (Lane::snare) && chance (pass, k, lane, 5) < 0.08f * x) { v = 1; varied = true; }   // an extra kick
    }
    if (! v) return {};
    if (inFill || varied || vel <= 0 || Lane::isCrash (lane)) vel = juce::jlimit (0.05f, 1.0f, stepVelocity (v) * (0.6f + 0.8f * d.intensity));
    if (x > 0 && pass > 0) vel = juce::jlimit (0.05f, 1.0f, vel * (1.0f + (chance (pass, k, lane, 6) - 0.5f) * 0.3f * x));   // a touch of dynamics
    if (const float h = juce::jlimit (0.0f, 1.0f, d.humanize); h > 0)   // HUMANIZE: no two hits quite the same
        vel = juce::jlimit (0.05f, 1.0f, vel * (1.0f + (chance (pass, k, lane, 7) + chance (pass, k, lane, 8) - 1.0f) * 0.25f * h));
    return { v, vel, (inFill || varied) ? 0 : played.art };
}

double humanTiming (const DrumPart& d, int lane, int k, int pass)
{
    const float h = juce::jlimit (0.0f, 1.0f, d.humanize);
    if (h <= 0) return 0;
    const int f = Lane::family (lane);
    const double reach = (f == Lane::kick || f == Lane::snare ? 0.008 : 0.012) * h;
    // two draws added: mostly near the grid, now and then further off (as a player is)
    return (chance (pass, k, lane, 9) + chance (pass, k, lane, 10) - 1.0) * reach;
}

DrumPart defaultDrums (int beatsPerBar)
{
    DrumPart d;
    setPatternFromStyle (d, "Rock", beatsPerBar * 4);
    return d;
}

double swingOffset (int i, double stepDur, float swing, int unit)
{
    if (swing <= 0) return 0;
    // 8th shuffle: the off-beat 8th moves towards the last triplet, and the 16ths either side
    // of it to the triplet grid too (so a "1-trip-let" played into a pattern lands right)
    if (unit == 8) { static const double k[] = { 0, 0.333, 0.667, 0.333 }; return swing * stepDur * k[i % 4]; }
    return (i % 2 == 1) ? swing * stepDur * 0.333 : 0;
}

// ---------------------------------------------------------------- synth
void DrumSynth::prepare (double sampleRate)
{
    sr = sampleRate;
    auto pass = [] (Biquad& b) { b.b0 = 1; b.b1 = b.b2 = b.a1 = b.a2 = 0; };
    for (auto& f : laneF1) pass (f);
    for (auto& f : laneF2) pass (f);
    laneF1[Lane::kick].set (Biquad::lowpass, sr, 3000, 0.707);
    stickF1.set (Biquad::bandpass, sr, 2600, 1.4);
    stickF2.set (Biquad::highpass, sr, 700, 0.707);
    laneF1[Lane::snare].set (Biquad::highpass, sr, 1400, 0.707);
    laneF1[Lane::chh].set (Biquad::highpass, sr, 7500, 0.707);
    laneF2[Lane::chh].set (Biquad::bandpass, sr, 10000, 0.8);
    laneF1[Lane::ohh].set (Biquad::highpass, sr, 7000, 0.707);
    laneF2[Lane::ohh].set (Biquad::bandpass, sr, 9500, 0.7);
    laneF1[Lane::ride].set (Biquad::bandpass, sr, 6000, 2.5);
    laneF1[Lane::crash].set (Biquad::highpass, sr, 3500, 0.707);
    rideTone.set (Biquad::bandpass, sr, 3150, 8);
    reset();
}

void DrumSynth::reset()
{
    for (auto& v : voices) v.lane = -1;
    for (auto& v : sampleVoices) v.region = nullptr;
}

DrumSynth::Voice& DrumSynth::allocate()
{
    Voice* best = &voices[0];
    for (auto& v : voices)
    {
        if (v.lane < 0) return v;
        if (v.age > best->age) best = &v;
    }
    return *best;
}

// ---------------------------------------------------------------- sampled kit
// General MIDI notes for each lane; toms walk down the kit as a fill moves through the bar.
static int laneNote (const SampleKit& kit, int lane, float barPos, juce::uint32 hit, int art = 0)
{
    auto pick = [&kit] (std::initializer_list<int> notes) { for (int n : notes) if (kit.hasKey (n)) return n; return -1; };
    switch (lane)
    {
        case Lane::kick:  return pick ({ 36, 35 });
        case Lane::snare: return art == Art::stick ? pick ({ 37, 38, 40 }) : pick ({ 38, 40 });
        case Lane::chh:   return pick ({ 42, 44 });
        case Lane::ohh:   return pick ({ 46, 42 });
        case Lane::ride:  return pick ({ 51, 59, 53 });
        case Lane::crash: return (hit & 1) ? pick ({ 57, 49 }) : pick ({ 49, 57 });     // alternate the two crashes
        case Lane::tom:   return barPos < 0.5f ? pick ({ 48, 45, 47 }) : barPos < 0.9f ? pick ({ 45, 47, 41 }) : pick ({ 41, 43 });
        // 2.4.6 lanes: their own General MIDI note, else the nearest drum the kit has
        case Lane::crash2: return pick ({ 57, 49 });
        case Lane::china:  return pick ({ 52, 49, 57 });
        case Lane::splash: return pick ({ 55, 49, 57 });
        case Lane::bell:   return pick ({ 53, 51, 59 });
        case Lane::pedal:  return pick ({ 44, 42 });
        case Lane::tom1:   return pick ({ 50, 48, 47 });
        case Lane::tom2:   return pick ({ 48, 47, 45 });
        case Lane::tom3:   return pick ({ 45, 47, 43 });
        case Lane::tom4:   return pick ({ 43, 41, 45 });
        case Lane::tom5:   return pick ({ 41, 43 });
        default: return -1;
    }
}

void DrumSynth::triggerSample (int lane, float vel, float barPos, int art, float level)
{
    const int note = laneNote (*kit, lane, barPos, hits++, art);
    if (note < 0) return;
    // A real drummer never hits twice exactly the same: nudge velocity, level and pitch a touch.
    const int midiVel = juce::jlimit (1, 127, (int) std::lround (24.0f + vel * 96.0f + (rand01() - 0.5f) * 10.0f));
    const auto* region = kit->find (note, midiVel);
    if (region == nullptr || region->sample == nullptr || region->sample->data.empty()) return;

    // hi-hat choke etc.: regions marked off_by=<this group> stop quickly
    if (region->group != 0)
        for (auto& v : sampleVoices)
            if (v.region != nullptr && v.region->offBy == region->group && v.fadeStep == 0)
                v.fadeStep = (float) (1.0 / (0.006 * sr));

    SampleVoice* slot = &sampleVoices[0];
    for (auto& v : sampleVoices)
    {
        if (v.region == nullptr) { slot = &v; break; }
        if (v.age > slot->age) slot = &v;               // steal the oldest
    }
    auto& v = *slot;
    v = SampleVoice();
    v.region = region;
    v.lane = lane;
    if (lane == Lane::ohh && (art == Art::half || art == Art::crack)) v.chokeIn = (int) ((art == Art::half ? 0.2 : 0.09) * sr);   // a kit with one open hat: damp it early
    v.step = region->sample->rate / sr * (1.0 + (rand01() - 0.5) * 0.008);
    const float velCurve = (float) (midiVel * midiVel) / (127.0f * 127.0f);      // SFZ default amp_veltrack
    const float g = velCurve * region->gain * kit->trim * juce::Decibels::decibelsToGain ((rand01() - 0.5f) * 1.5f) * mix[(size_t) Lane::mixGroup (lane)] * level;
    const float a = (region->pan + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
    v.gl = g * std::cos (a) * juce::MathConstants<float>::sqrt2;
    v.gr = g * std::sin (a) * juce::MathConstants<float>::sqrt2;
}

void DrumSynth::renderSamples (float* L, float* R, int n, float gain)
{
    for (auto& v : sampleVoices)
    {
        if (v.region == nullptr) continue;
        const auto& d = v.region->sample->data;
        const double len = (double) d.size() - 1.0;
        const float k = gain / 32767.0f;
        for (int i = 0; i < n; ++i)
        {
            if (v.pos >= len || v.fade <= 0.0f) { v.region = nullptr; break; }
            const auto idx = (size_t) v.pos;
            const float frac = (float) (v.pos - (double) idx);
            const float s = ((float) d[idx] + ((float) d[idx + 1] - (float) d[idx]) * frac) * k * v.fade;
            L[i] += s * v.gl; R[i] += s * v.gr;
            v.pos += v.step;
            if (v.fadeStep > 0) v.fade -= v.fadeStep;
            else if (v.chokeIn >= 0 && --v.chokeIn < 0) v.fadeStep = (float) (1.0 / (0.04 * sr));
        }
        v.age += (juce::uint32) n;
    }
}

void DrumSynth::rimCrack (float vel)
{
    auto& v = allocate();
    v = Voice();
    v.lane = Lane::snare; v.vel = vel;
    auto decay = [this] (double seconds) { return (float) std::exp (std::log (1.0e-4) / (seconds * sr)); };
    v.nf1.copyCoefficients (laneF1[(size_t) Lane::snare]);
    v.nf2.copyCoefficients (laneF2[(size_t) Lane::snare]);
    const float m = mix[(size_t) Lane::mixGroup (Lane::snare)];
    v.noiseAmp = 0.42f * vel * m; v.noiseDecay = decay (0.025);
    v.freq = 1250; v.freqEnd = 900; v.freqMul = std::pow (900.0 / 1250.0, 1.0 / (0.02 * sr)); v.triangle = true;
    v.toneAmp = 0.42f * vel * m; v.toneDecay = decay (0.08);
    v.length = (int) (0.11 * sr);
}

void DrumSynth::trigger (int lane, float vel, float barPos, int art)
{
    // 2.4.6: a rimshot is the rim and the head struck at once. A kit without one of its own plays its snare
    // harder with the rim on top: its own sidestick (the sampled kits), or a crack made here.
    if (lane == Lane::snare && art == Art::rim && ! (sfzKit != nullptr && sfzKit->laneMap().rimshot >= 0))
    {
        const float hard = juce::jmin (1.0f, vel * 1.15f);
        trigger (lane, hard, barPos, Art::normal);
        if (sfzKit == nullptr && kit != nullptr && kit->hasKey (37)) triggerSample (lane, hard, barPos, Art::stick, 0.6f);
        else rimCrack (hard);
        return;
    }
    if (sfzKit != nullptr)
    {
        const int midiVel = juce::jlimit (1, 127, (int) std::lround (24.0f + vel * 96.0f + (rand01() - 0.5f) * 10.0f));
        sfzKit->trigger (lane, midiVel, barPos, hits++, art);
        return;
    }
    // a closed hat or the pedal stops an open hat that's ringing (not one struck at the same moment).
    // Downloaded kits do it themselves (off_by).
    if (lane == Lane::chh || lane == Lane::pedal) damp (Lane::ohh, true);
    if (kit != nullptr) { triggerSample (lane, vel, barPos, art); return; }
    auto& v = allocate();
    v = Voice();
    v.lane = lane; v.vel = vel; v.age = 0;
    auto decay = [this] (double seconds) { return (float) std::exp (std::log (1.0e-4) / (seconds * sr)); };
    auto sweep = [this] (double f0, double f1, double seconds) { return std::pow (f1 / f0, 1.0 / (seconds * sr)); };
    const int fam = Lane::family (lane);   // the classic kit plays the 2.4.6 lanes as variations of the first seven
    v.nf1.copyCoefficients (laneF1[(size_t) fam]);
    v.nf2.copyCoefficients (laneF2[(size_t) fam]);
    switch (fam)
    {
        case Lane::kick:
            v.freq = 165; v.freqEnd = 48; v.freqMul = sweep (165, 48, 0.09);
            v.toneAmp = 1.1f * vel; v.toneDecay = decay (0.42);
            v.noiseAmp = 0.25f * vel; v.noiseDecay = decay (0.015);
            v.length = (int) (0.5 * sr); break;
        case Lane::snare:
            if (art == Art::stick)
            {   // 2.4.6: a sidestick: the stick's knock on the rim, no snare wires
                v.noiseAmp = 0.3f * vel; v.noiseDecay = decay (0.012);
                v.freq = 1150; v.freqEnd = 820; v.freqMul = sweep (1150, 820, 0.02); v.triangle = true;
                v.toneAmp = 0.6f * vel; v.toneDecay = decay (0.07);
                v.length = (int) (0.1 * sr); break;
            }
            v.noiseAmp = 0.55f * vel; v.noiseDecay = decay (0.19);
            v.freq = 200; v.freqEnd = 150; v.freqMul = sweep (200, 150, 0.1); v.triangle = true;
            v.toneAmp = 0.55f * vel; v.toneDecay = decay (0.1);
            v.length = (int) (0.3 * sr); break;
        case Lane::chh:
            if (lane == Lane::pedal) { v.noiseAmp = 0.3f * vel; v.noiseDecay = decay (0.03); v.length = (int) (0.06 * sr); break; }
            v.noiseAmp = 0.35f * vel * 2.0f; v.noiseDecay = decay (0.045); v.length = (int) (0.08 * sr); break;
        case Lane::ohh:
        {   // 2.4.6: half open and just a crack ring shorter (and a touch quieter)
            const double ring = art == Art::half ? 0.16 : art == Art::crack ? 0.085 : 0.32;
            v.noiseAmp = 0.3f * vel * (art == Art::crack ? 1.6f : 2.0f); v.noiseDecay = decay (ring); v.length = (int) ((ring + 0.08) * sr); break;
        }
        case Lane::ride:
            if (lane == Lane::bell)
            {
                v.noiseAmp = 0.12f * vel; v.noiseDecay = decay (0.4);
                v.freq = v.freqEnd = 2350; v.square = true; v.useToneFilter = true; v.tf.copyCoefficients (rideTone);
                v.toneAmp = 0.35f * vel; v.toneDecay = decay (0.9);
                v.length = (int) (1.0 * sr); break;
            }
            v.noiseAmp = 0.28f * vel * 1.5f; v.noiseDecay = decay (0.6);
            v.freq = v.freqEnd = 3150; v.square = true; v.useToneFilter = true; v.tf.copyCoefficients (rideTone);
            v.toneAmp = 0.12f * vel * 2.0f; v.toneDecay = decay (0.5);
            v.length = (int) (0.7 * sr); break;
        case Lane::crash:
        {
            const double len = lane == Lane::splash ? 0.6 : lane == Lane::china ? 1.2 : lane == Lane::crash2 ? 1.9 : 1.6;
            v.noiseAmp = (lane == Lane::china ? 0.48f : lane == Lane::splash ? 0.32f : 0.4f) * vel;
            v.noiseDecay = decay (len); v.length = (int) ((len + 0.2) * sr); break;
        }
        case Lane::tom:
        {
            // the five toms of 2.4.6 step down from the high tom; the old tom lane plays as it always has
            static const double top[] = { 240, 205, 175, 145, 120 };
            const double f0 = lane == Lane::tom ? 190 : top[lane - Lane::tom1], f1 = f0 * 105.0 / 190.0;
            v.freq = f0; v.freqEnd = f1; v.freqMul = sweep (f0, f1, 0.3);
            v.toneAmp = 0.85f * vel; v.toneDecay = decay (0.35); v.length = (int) (0.4 * sr); break;
        }
        default: v.lane = -1; break;
    }
    const float m = mix[(size_t) Lane::mixGroup (lane)];   // KIT MIXER
    v.toneAmp *= m; v.noiseAmp *= m; v.clickAmp *= m;
}

void DrumSynth::click (int level)
{
    auto& v = allocate();
    v = Voice();
    v.lane = Lane::count;
    v.freq = v.freqEnd = level >= 2 ? 1760 : level == 1 ? 1397 : 1175;
    v.toneAmp = level >= 2 ? 0.6f : level == 1 ? 0.5f : 0.4f;
    v.toneDecay = (float) std::exp (std::log (1.0e-4) / (0.05 * sr));
    v.length = (int) (0.08 * sr);
}

void DrumSynth::setMix (const std::array<float, Lane::mixCount>& g)
{
    mix = g;
    if (sfzKit != nullptr) sfzKit->setMix (g);
}

void DrumSynth::sticks (bool downbeat)
{
    // two sticks clacked together: a short woody knock, a bright crack on top
    auto& v = allocate();
    v = Voice();
    v.lane = Lane::count;
    v.nf1.copyCoefficients (stickF1); v.nf2.copyCoefficients (stickF2);
    v.noiseAmp = downbeat ? 1.6f : 1.2f;
    v.noiseDecay = (float) std::exp (std::log (1.0e-4) / (0.03 * sr));
    v.freq = v.freqEnd = downbeat ? 1900 : 1700; v.triangle = true;
    v.toneAmp = downbeat ? 0.45f : 0.35f;
    v.toneDecay = (float) std::exp (std::log (1.0e-4) / (0.025 * sr));
    v.length = (int) (0.06 * sr);
}

void DrumSynth::choke (int lane)
{
    if (lane < 0 || lane >= Lane::count) return;
    if (sfzKit != nullptr) { sfzKit->choke (lane); return; }
    damp (lane, false);
}

void DrumSynth::damp (int lane, bool ringingOnly)
{
    for (auto& v : sampleVoices)
        if (v.region != nullptr && v.lane == lane && v.fadeStep == 0 && (! ringingOnly || v.age > 0)) v.fadeStep = (float) (1.0 / (0.05 * sr));
    const float fast = (float) std::exp (std::log (1.0e-4) / (0.05 * sr));
    for (auto& v : voices)
        if (v.lane == lane && (! ringingOnly || v.age > 0))
        {
            v.noiseDecay = juce::jmin (v.noiseDecay, fast); v.toneDecay = juce::jmin (v.toneDecay, fast);
            v.length = juce::jmin (v.length, v.age + (int) (0.06 * sr));
        }
}

void DrumSynth::render (float* L, float* R, int n, float gain, float clickGain, float* clickL, float* clickR)
{
    if (clickL == nullptr) { clickL = L; clickR = R; }   // the metronome can go elsewhere (not into the drum room)
    if (sfzKit != nullptr) sfzKit->render (L, R, n, gain * sfzKit->laneMap().trim);
    renderSamples (L, R, n, gain);
    gain *= 0.56f;   // kit trim (-5 dB): the raw voices peak above full scale
    const double twoPi = 2.0 * 3.141592653589793;
    for (auto& v : voices)
    {
        if (v.lane < 0) continue;
        const float g = v.lane == Lane::count ? clickGain : gain;
        const int todo = juce::jmin (n, v.length - v.age);
        for (int i = 0; i < todo; ++i)
        {
            float s = 0;
            if (v.toneAmp > 1.0e-5f)
            {
                double w;
                if (v.square) w = v.phase < 0.5 ? 1.0 : -1.0;
                else if (v.triangle) w = 4.0 * std::fabs (v.phase - 0.5) - 1.0;
                else w = std::sin (twoPi * v.phase);
                float t = (float) w * v.toneAmp;
                if (v.useToneFilter) t = v.tf.process (t);
                s += t;
                v.phase += v.freq / sr; if (v.phase >= 1.0) v.phase -= 1.0;
                if (v.freq > v.freqEnd) v.freq = juce::jmax (v.freqEnd, v.freq * v.freqMul);
                v.toneAmp *= v.toneDecay;
            }
            if (v.noiseAmp > 1.0e-5f)
            {
                s += v.nf2.process (v.nf1.process (noise.next())) * v.noiseAmp;
                v.noiseAmp *= v.noiseDecay;
            }
            s *= g;
            if (v.lane == Lane::count) { clickL[i] += s; clickR[i] += s; }
            else { L[i] += s; R[i] += s; }
        }
        v.age += todo;
        if (v.age >= v.length) v.lane = -1;
    }
}
