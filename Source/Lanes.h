// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "AppState.h"
#include "FxEditor.h"
#include "LayerDrawer.h"

// Track lanes for the selected riff: the Virtual Drummer's and Bassist's lanes (only while they're on in
// this riff), then the recorded layers, with a playhead overlay.
class LanesComponent : public juce::Component
{
public:
    static constexpr int headW = 452;   // (2.4.4: room for the FX button)
    static int rowH() { return Theme::soft() ? 60 : 52; }   // (Bloom in the Window's waveforms are a little taller)
    explicit LanesComponent (AppState&);
    void rebuild();
    void setPlayhead (double progress, bool recording);   // progress < 0 hides it
    void resized() override;
    void paint (juce::Graphics&) override;   // (a riff with no layers yet says how to start)
    int getNumLayers() const { return juce::jmax (0, rows.size() - virtualRows); }   // rows = drums, bass (when on), then one per layer
    int firstLayerRow() const { return virtualRows; }   // how many lanes come before the first layer's (0 to 2)
    // the lanes, the RIFF FX lane, an open drawer and + ADD LAYER
    int preferredHeight() const { return rowH() * (st.riff().numLayers() + virtualRows + (st.riff().fxOff ? 0 : 1)) + 52 + (drawer != nullptr ? drawer->preferredHeight() : 0); }
    double playProgress() const { return overlay.progress; }   // 0..1 through the riff, < 0 while it isn't playing
    const std::vector<std::pair<float, float>>& peaksFor (const juce::String& takeId);
    void openComp (int layer);   // COMP TAKES next to that layer's lane
    void pickIcon (int layer);   // the instrument shown on it (LayerIcons.h)
    // Import audio: a WAV/AIFF/FLAC/OGG/MP3 as it is, or a REX loop at the riff's tempo, into a
    // layer of the selected riff (-1: its first empty layer, or a new one), with undo.
    void chooseAudioFor (int layer);
    void importAudio (const juce::File&, int layer);
    // FX or PLUGINS in a drawer under a layer of the selected riff (layer -1: RIFF FX, under its lane).
    // A second click closes it; only one is open at a time.
    void toggleDrawer (LayerDrawer::Kind, int layer);
    bool isDrawerOpen (LayerDrawer::Kind k, int layer) const { return drawer != nullptr && drawer->shows (k, st.selRiff, layer); }
    void layerPluginsChanged() { rebuild(); }   // one loaded (or couldn't): its drawer and the keys show it
    int layerTop (int layer) const;   // where that layer's lane starts (a drawer above it pushes it down)
    std::function<void()> onHeightChanged;   // a drawer opened, closed or grew: the lanes need sizing again
    std::function<void (juce::Rectangle<int>)> onShowArea;   // a drawer opened: size the lanes and scroll so this shows

private:
    struct Overlay : juce::Component
    {
        double progress = -1; bool rec = false;
        int bottom = 0;                 // the playhead runs down to here (the last lane)...
        juce::Rectangle<int> hole;      // ...but not over an open drawer
        void paint (juce::Graphics&) override;
    };
    AppState& st;
    juce::OwnedArray<juce::Component> rows;
    // + ADD LAYER: an empty lane after the others, drawn as a dashed outline
    struct GhostLane : juce::Button
    {
        GhostLane() : juce::Button ("+ ADD LAYER") {}
        juce::String hint;   // a riff with no layers yet says how to start
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };
    GhostLane addLayerBtn;
    std::unique_ptr<juce::Component> busRow;   // RIFF FX, as a lane of its own after the layers
    int virtualRows = 0;   // the drum and bass lanes shown (they come first)
    int drumRow = -1, bassRow = -1;   // which rows they are (-1: not shown)
    int rowOf (int lane) const;       // the row of a layer, or of the drums or bass (LayerDrawer's codes); -1: none
    Overlay overlay;
    std::map<juce::String, std::vector<std::pair<float, float>>> peakCache;
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<LayerDrawer> drawer;
    int fxDevice = 2;   // the FX drawer's device on show (MOD + DELAY + REVERB first)
    void setIcon (const juce::String& riffId, int layer, const juce::String& icon, bool everyRiff);
};
