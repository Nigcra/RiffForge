// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include "AppState.h"

// =====================================================================================
// AMP FORGE (2.4.3): the AMP RACK's blocks as a signal chain you arrange yourself.
//
// ForgeChain draws the riff's chain left to right (RackSettings::chain()) as cards with our own
// drawings of each block: stompboxes, an amp, a cab, rack units. Between the input and output
// meters:
//   - click a card to show its knobs (onSelect; AmpPanel shows the block's controls below)
//   - its power button switches it on and off, × (or dragging it down off the chain) takes it out
//   - drag it left or right to move it (chorus, delay and reverb stay at the end: they make the
//     guitar stereo)
//   - + adds a block: a pedal (up to eight), a gate, a compressor, the amp and cab, a second amp
//     and cab, chorus, delay, reverb; right-click a card to add one next to it
// Edits go straight into the riff's rack (st.riff().rack); onEdited says the chain changed.
// =====================================================================================
class ForgeChain : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit ForgeChain (AppState&);
    ~ForgeChain() override;

    std::function<void (const juce::String& id)> onSelect;   // a block was clicked (or added)
    std::function<void (const juce::String& what)> onEdited;  // blocks moved, added or taken out ("Moved Delay")
    std::function<void()> onSound;                             // a block switched on or off

    void setSelected (const juce::String& id) { selected = id; repaint(); }
    const juce::String& getSelected() const { return selected; }

    // What a block looks like on its card
    struct Look
    {
        juce::String kind;          // "pedal", "amp", "cab", "rack" (gate, comp), "fx" (chorus, delay, reverb)
        juce::String title, sub;    // "OVERDRIVE" / "Pedal 1"
        juce::Colour colour;
        bool on = true, capture = false;   // capture: plays a NAM capture or an IR
        int speakers = 4;           // cabs
        juce::String fx;            // "gate", "comp", "chorus", "delay", "reverb"
    };
    static Look lookFor (const RackSettings&, const juce::String& id);
    static void drawBlock (juce::Graphics&, juce::Rectangle<float> art, const Look&);
    static juce::String kindLabel (const juce::String& kind);   // "Second amp" for "amp2"

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    // Keys, once a block's clicked: Delete takes it out, Left/Right move it, Space switches it, Ctrl/Cmd+D duplicates it
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void layoutCards();
    int cardAt (juce::Point<float>) const;
    juce::Rectangle<float> powerButton (int i) const;
    juce::Rectangle<float> removeButton (int i) const;
    void showAddMenu (int atIndex, juce::Point<int> where);
    void addSwapMenu (juce::PopupMenu&, const juce::String& id, std::shared_ptr<std::vector<std::function<void()>>> actions);
    void edited (const juce::String& select, const juce::String& what);   // what: how Undo names it
    void toggle (const juce::String& id);
    void duplicate (const juce::String& id);
    void moveBy (const juce::String& id, int step);
    juce::String nameOf (const juce::String& id);   // "Overdrive", "Second amp"
    RackSettings& rack();

    AppState& st;
    juce::StringArray ids;
    std::vector<juce::Rectangle<float>> cards;
    juce::Rectangle<float> plus, inMeter, outMeter, lane;
    juce::String selected;
    int hover = -1, pressed = -1;
    bool dragging = false, dropToRemove = false;
    juce::Point<float> dragFrom, dragAt;
    float scroll = 0, contentWidth = 0;
    float inLevel = 0, outLevel = 0;   // 0..1, with a fall
};
