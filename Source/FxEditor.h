// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "AppState.h"

// The FX strip editor (2.4.4): the seven slots side by side, each switched on by its name, with its
// few knobs. It edits one strip: a layer's, a riff's or the song's. Every change is live and undoable.
class FxStripEditor : public juce::Component
{
public:
    enum class Kind { layer, riff, song };
    FxStripEditor (AppState&, Kind, const juce::String& riffId, int layer);
    ~FxStripEditor() override;

    // Opens it in a box pointing at `anchor` (an FX button)
    static void open (AppState&, Kind, const juce::String& riffId, int layer, juce::Component& anchor);
    // The FX button's look: lit when the strip has anything on, its tooltip says what
    static void styleButton (juce::TextButton&, const FxStrip&, const juce::String& what);

    void paint (juce::Graphics&) override;
    void resized() override;

    FxStrip* strip();      // null if its layer or riff has gone
    juce::String title() const;

private:
    struct Card;
    void edited (bool onOff);   // after a change: undo, the sound, the buttons
    AppState& st;
    Kind kind;
    juce::String riffId;
    int layer;
    juce::OwnedArray<Card> cards;
    juce::TextButton copyAll, allOff;
    juce::ToggleButton drumsBass { "Drums and bass too" };
    juce::ToggleButton songDrums { "Virtual Drummer" }, songBass { "Virtual Bassist" };   // FX4ALL
    juce::String subtitle;
    static constexpr int cardW = 132, cardH = 280, gap = 8;
};

// An FX button (2.4.4). While FX4ALL (the song's FX) has anything on, every FX button glows in
// FX4ALL's colour around its edges, so it's clear that more than this riff's FX are playing.
class FxButton : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    bool isFx4All = false;   // the FX4ALL button itself: lit in its colour
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        juce::TextButton::paintButton (g, over, down);
        if (! Theme::fx4allOn) return;
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const float rad = Theme::corner (Theme::modern() ? 7.0f : 3.0f, r.getHeight());
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (Theme::fx4all.withAlpha (0.9f - 0.28f * (float) i));
            g.drawRoundedRectangle (r.reduced ((float) i), juce::jmax (0.0f, rad - (float) i), 1.3f);
        }
    }
};
