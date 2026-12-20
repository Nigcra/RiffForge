// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "AppState.h"

// Track lanes for the selected riff: drum lane + 8 recorded tracks, with a playhead overlay.
class LanesComponent : public juce::Component
{
public:
    static constexpr int headW = 420;
    static int rowH() { return Theme::fluent() ? 60 : 50; }   // (Windowsill's waveforms are a little taller)
    explicit LanesComponent (AppState&);
    void rebuild();
    void setPlayhead (double progress, bool recording);   // progress < 0 hides it
    void resized() override;
    void paint (juce::Graphics&) override;   // (a riff with no layers yet says how to start)
    int getNumLayers() const { return juce::jmax (0, rows.size() - 2); }   // rows = drums, bass, then one per layer
    int preferredHeight() const { return rowH() * (st.riff().numLayers() + 2) + 46; }
    double playProgress() const { return overlay.progress; }   // 0..1 through the riff, < 0 while it isn't playing
    const std::vector<std::pair<float, float>>& peaksFor (const juce::String& takeId);
    void openComp (int layer);   // COMP TAKES next to that layer's lane

private:
    struct Overlay : juce::Component
    {
        double progress = -1; bool rec = false;
        void paint (juce::Graphics&) override;
    };
    AppState& st;
    juce::OwnedArray<juce::Component> rows;
    juce::TextButton addLayerBtn { "+ ADD LAYER" };
    Overlay overlay;
    std::map<juce::String, std::vector<std::pair<float, float>>> peakCache;
};
