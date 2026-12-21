// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>

// =====================================================================================
// The AMP RACK view as a guitar rig (2.4.3, "The Rig"): three rows, the way the guitar goes.
//   PEDALBOARD     the gate, the compressor and the pedals as stompboxes on a board, a + slot,
//                  and a tag pointing on to the amp
//   AMP & CAB      the amp head (its model and six knobs) and the cab beside it
//   EFFECTS RACK   chorus, delay and reverb as rack units
// AmpPanel makes the parts and puts the controls in them (knobs, menus, small buttons); a part
// draws itself and its on/off switch (a stompbox's footswitch, the amp's lamp, a unit's LED).
// =====================================================================================
struct RigPart : juce::Component, juce::SettableTooltipClient
{
    enum class Kind { stomp, addSlot, amp, cab, fx };
    RigPart (Kind k, const juce::String& t) : kind (k), title (t) { setRepaintsOnMouseActivity (true); }

    Kind kind;
    juce::String title, sub;           // "FUZZ" / "Pedal 2"
    juce::Colour colour { 0xff8e5cd9 };
    bool on = true, hasSwitch = true;
    int speakers = 4;                  // a cab's speakers (1, 2 or 4)
    bool capture = false;              // an IR (a cab) or a capture (shown as a tag)
    juce::Image mark;                  // the T3K mark, for a tone from TONE3000
    std::function<void (bool)> onToggle;
    std::function<void()> onClick;     // the + slot

    // the controls in it, owned here: knobs in a row, up to two menus, small buttons along the top
    template <typename T> T* addKnob (T* k) { owned.add (k); knobs.push_back (k); addAndMakeVisible (k); return k; }
    juce::ComboBox* addMenu (juce::ComboBox* c) { owned.add (c); menus.push_back (c); addAndMakeVisible (c); return c; }
    juce::Button* addButton (juce::Button* b) { owned.add (b); buttons.push_back (b); addAndMakeVisible (b); return b; }

    int preferredWidth() const;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> switchArea() const;
    juce::OwnedArray<juce::Component> owned;
    std::vector<juce::Component*> knobs, menus;
    std::vector<juce::Button*> buttons;
};

class RigView : public juce::Component
{
public:
    RigPart* add (RigPart* p) { parts.add (p); addAndMakeVisible (p); return p; }
    void clear() { parts.clear(); }
    // Places the parts; returns the height it takes. With a height, the rig is drawn smaller (down to
    // kMinScale, its shape kept) so it fits without scrolling; it only scrolls below that. With room to
    // spare it's drawn bigger (up to kMaxScale) so it fills the tab.
    int layout (int width, int height = 0);
    float getScale() const { return scale; }
    static constexpr float kMinScale = 0.7f, kMaxScale = 1.4f;
    void paint (juce::Graphics&) override;
private:
    // At full size, in the rig's own coordinates. For short windows, two more compact arrangements:
    //   inLine:   the pedalboard, the amp and the cab on one row (the way the signal goes), the effects under them
    //   fxBeside: the effects rack next to the pedalboard instead of on a row of its own
    // Returns 0 when that arrangement doesn't fit the width.
    enum class Arrangement { rows, inLine, fxBeside };
    int place (int width, Arrangement);
    float scale = 1.0f;
    juce::OwnedArray<RigPart> parts;
    juce::Rectangle<int> board, ampRow, fxRow;
    bool showTag = true;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels;
};
