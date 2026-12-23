// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>

// An FX strip (2.4.4): seven effects in a fixed order, for mixing what's been recorded.
//   Filter -> Drive -> EQ -> Compressor -> Modulation -> Delay -> Reverb
// There's one on every layer (its recorded sound), one on every riff (the riff's mix, with or without
// the drums and bass) and one on the song (everything, before the master limiter). Every slot starts
// off; a strip with nothing on costs nothing. None of them delays the sound (no latency to make up).
// The settings are in the units shown (Hz, dB, ms, %), so the knobs and the DSP read the same numbers.
struct FxStrip
{
    struct Filter
    {
        bool on = false;
        juce::String type = "low";   // low (low-pass), high (high-pass), band (band-pass)
        float cutoff = 4000;         // Hz, 40 .. 18000
        float resonance = 1;         // 0 .. 10
        bool operator== (const Filter&) const = default;
    } filter;
    struct Drive
    {
        bool on = false;
        juce::String type = "soft";  // soft (warm saturation), hard (clipping), fuzz (lopsided, buzzy), crush (bits and rate)
        float amount = 4;            // 0 .. 10
        float tone = 6;              // 0 .. 10 (dark .. bright)
        float mix = 100;             // %
        bool operator== (const Drive&) const = default;
    } drive;
    struct Eq
    {
        bool on = false;
        float low = 0, mid = 0, high = 0;   // dB, -15 .. +15 (low shelf 120 Hz, mid peak, high shelf 6 kHz)
        float midFreq = 1000;               // Hz, 200 .. 5000
        bool operator== (const Eq&) const = default;
    } eq;
    struct Comp
    {
        bool on = false;
        float threshold = -18;       // dB, -50 .. 0
        float ratio = 4;             // 1 .. 20
        float attack = 10;           // ms, 0.5 .. 100
        float release = 150;         // ms, 20 .. 1000
        float makeup = 0;            // dB, 0 .. 24
        bool operator== (const Comp&) const = default;
    } comp;
    struct Mod
    {
        bool on = false;
        juce::String type = "chorus";   // chorus, flanger, tremolo, vibrato
        float rate = 1.0f;              // Hz, 0.05 .. 10
        float depth = 50;               // %
        float mix = 50;                 // % (vibrato is all wet)
        bool operator== (const Mod&) const = default;
    } mod;
    struct Delay
    {
        bool on = false;
        float time = 375;               // ms, 20 .. 2000 (when sync is off)
        juce::String sync = "off";      // off, 1/4, 1/8, 1/8d, 1/16, 1/4t (to the riff's tempo)
        float feedback = 35;            // %, 0 .. 95
        float mix = 25;                 // %
        bool pingPong = false;
        bool operator== (const Delay&) const = default;
    } delay;
    struct Reverb
    {
        bool on = false;
        float size = 50;                // %
        float damping = 50;             // %
        float mix = 25;                 // %
        bool operator== (const Reverb&) const = default;
    } reverb;

    bool active() const { return filter.on || drive.on || eq.on || comp.on || mod.on || delay.on || reverb.on; }
    int numOn() const { return (int) filter.on + drive.on + eq.on + comp.on + mod.on + delay.on + reverb.on; }
    // The slots, in order: their ids and names (for the editor, history and tooltips)
    static const juce::StringArray& slotIds() { static const juce::StringArray ids { "filter", "drive", "eq", "comp", "mod", "delay", "reverb" }; return ids; }
    static juce::String slotName (const juce::String& id);
    bool isOn (const juce::String& slot) const;
    void setOn (const juce::String& slot, bool on);
    // "Reverb, Delay": what's on, for a tooltip ({} when nothing is)
    juce::String summary() const;
    // A delay synced to the tempo: its time in ms at this BPM (time itself when sync is off)
    static float delayMs (const Delay&, double bpm);

    juce::var toVar() const;                 // only what differs from the defaults is written
    static FxStrip fromVar (const juce::var&);
    bool operator== (const FxStrip&) const = default;
};

// 2.4.5: FX presets (like RiffWorks): a whole strip with a name. A few come with RiffForge; your own are
// kept in the app's settings (not the song), so every song, and every layer, riff and MASTER FX, can use them.
namespace FxPresets
{
    struct Preset { juce::String name; FxStrip fx; };
    const std::vector<Preset>& builtIn();
    std::vector<Preset> mine (juce::PropertySet&);                                  // sorted by name
    void save (juce::PropertySet&, const juce::String& name, const FxStrip&);        // (the same name: replaced)
    void remove (juce::PropertySet&, const juce::String& name);
    constexpr const char* settingsKey = "fxPresets";
}
