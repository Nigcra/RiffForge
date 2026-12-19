// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include "DSP.h"

class NamCapture;

// =====================================================================================
// Pedals (2.4.2): up to four stompboxes in a row, before the amp. Each is one of the
// built-in pedals (boost, overdrive, distortion, fuzz) or a NAM capture (a pedal from
// TONE3000, say), with DRIVE, TONE and LEVEL.
//
// PedalChain plays them, mono and in place, and knows nothing of the rack around it, so
// the same chain can sit anywhere a mono guitar goes (per-layer effects, later).
// =====================================================================================
struct PedalSettings
{
    bool on = true;
    juce::String source = "classic";   // "classic" or "nam"
    juce::String type = "overdrive";   // classic: boost, overdrive, distortion, fuzz
    juce::String nam, namName;         // nam: the capture's id and name (so a song can say what's missing)
    float drive = 5, tone = 5, level = 5;   // 0..10

    static constexpr int kMax = 8;   // (AMP FORGE; the AMP RACK shows four)
    bool isNam() const { return source == "nam" && nam.isNotEmpty(); }
    juce::var toVar() const;
    static PedalSettings fromVar (const juce::var&);
    bool operator== (const PedalSettings&) const = default;
};

struct PedalType { const char* id; const char* label; const char* about; };
const std::vector<PedalType>& pedalTypes();
juce::String pedalLabel (const PedalSettings&);   // "Overdrive", or the capture's name

class PedalChain
{
public:
    // Not on the audio thread.
    void prepare (double sampleRate);
    // Audio thread: takes these settings (coefficients; no allocation). captures[i]: pedal i's capture,
    // when it plays one and it's loaded (null: that pedal is bypassed until it is).
    void set (const std::vector<PedalSettings>& pedals);
    void setCaptures (const std::array<NamCapture*, PedalSettings::kMax>& captures) { caps = captures; }
    // Audio thread: n mono samples in place. Returns the delay the captures added (resampling), in samples.
    int process (float* io, int n) noexcept;
    // Audio thread: just pedal i (AMP FORGE puts pedals anywhere in the chain). Returns its capture's delay.
    int processOne (int i, float* io, int n) noexcept;
    void reset();

    // The delay pedals with these settings add at this rate, assuming captures made at 48 kHz
    // (nearly all are). For reporting the rack's latency.
    static int latencyFor (const std::vector<PedalSettings>&, double sampleRate);

private:
    struct Slot
    {
        bool on = false, nam = false;
        int kind = 1;              // 0 boost, 1 overdrive, 2 distortion, 3 fuzz
        float in = 1, out = 1, drive = 1, mix = 0, bias = 0;
        rf::Biquad pre, pre2, tone, post;
    };
    std::array<Slot, PedalSettings::kMax> slots;
    std::array<NamCapture*, PedalSettings::kMax> caps {};
    int count = 0;
    double sr = 48000.0;
};
