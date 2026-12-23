// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "FxEditor.h"
#include "AudioImport.h"
#include "Folders.h"
#include "Lanes.h"
#include "MidiLearn.h"
#include "LayerEdit.h"
#include "LayerIcons.h"
#include "CompEditor.h"
#include "Drums.h"

static constexpr int kPeakBin = 256;

namespace
{
void miniButton (juce::TextButton& b, const char* txt, const char* tip)
{
    b.setButtonText (txt); b.setTooltip (tip); b.setClickingTogglesState (false);
    b.getProperties().set ("bold", true);
}

void drawBeatGrid (juce::Graphics& g, juce::Rectangle<int> r, int bars, int bpb)
{
    const int beats = bars * bpb;
    for (int b = 0; b <= beats; ++b)
    {
        if (Theme::soft() && (b == 0 || b == beats)) continue;   // (its clips have their own edges)
        const int x = r.getX() + (int) std::lround ((double) b / beats * r.getWidth());
        g.setColour (b % bpb == 0 ? Theme::gridBar : Theme::gridBeat);
        g.fillRect (x, r.getY(), 1, r.getHeight());
    }
}

// ---- Bloom in the Window: recordings, drums and bass lie on the lanes as light cards in their layer's colour
juce::Colour clipFill (juce::Colour c, float amount = 0.16f) { return Theme::mix (c, Theme::fieldBg, amount); }

// The card, `covered` (0..1) of the lane long, with the beats marked faintly; returns its area.
juce::Rectangle<float> drawClip (juce::Graphics& g, juce::Rectangle<int> body, juce::Colour c, int bars, int bpb, float amount = 0.16f, float covered = 1.0f)
{
    const auto lane = body.toFloat().reduced (0.0f, 4.0f).withTrimmedRight (2.0f);
    const auto r = lane.withWidth (lane.getWidth() * covered);
    g.setColour (clipFill (c, amount)); g.fillRoundedRectangle (r, 6);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (r.toNearestInt());
        drawBeatGrid (g, body, bars, bpb);
    }
    g.setColour (Theme::mix (c, Theme::panel, 0.55f)); g.drawRoundedRectangle (r.reduced (0.5f), 6, 1.0f);
    return r;
}

// Where layers have their R: a lane the Virtual Drummer or Bassist plays, nothing to record on.
// A four-pointed spark in the lane's colour; a click opens its tab.
struct VirtualBadge : juce::Button
{
    VirtualBadge() : juce::Button ("Virtual") {}
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (24.0f, 24.0f);
        g.setColour (down ? Theme::mix (Theme::panel2, Theme::bg, 0.5f) : Theme::panel2);
        g.fillEllipse (r);
        g.setColour (over ? Theme::text.withAlpha (0.7f) : Theme::line2);
        g.drawEllipse (r.reduced (0.75f), 1.5f);
        const auto c = r.getCentre();
        const float o = 6.5f, i = 1.9f;   // the points, and the waist between them
        juce::Path p;
        p.startNewSubPath (c.x, c.y - o);
        p.lineTo (c.x + i, c.y - i); p.lineTo (c.x + o, c.y); p.lineTo (c.x + i, c.y + i);
        p.lineTo (c.x, c.y + o); p.lineTo (c.x - i, c.y + i); p.lineTo (c.x - o, c.y); p.lineTo (c.x - i, c.y - i);
        p.closeSubPath();
        g.setColour (spark); g.fillPath (p);
    }
    juce::Colour spark;
};

struct RowBase : juce::Component, juce::SettableTooltipClient
{
    RowBase (AppState& s) : st (s) {}
    LanesComponent* lanes = nullptr;   // (set as it's added)
    int hw() const { return lanes != nullptr ? lanes->headW : LanesComponent::mainHeadW; }
    void paint (juce::Graphics& g) override
    {
        juce::Graphics::ScopedSaveState keep (g);
        if (Theme::soft())
        {
            g.setColour (Theme::line); g.fillRect (0, getHeight() - 1, getWidth(), 1);
            g.setColour (accent.isOpaque() ? accent : Theme::line2);
            g.fillRoundedRectangle (36.0f, (float) getHeight() * 0.5f - 14.0f, 4.0f, 28.0f, 2.0f);
            if (sign.isNotEmpty())   // the drums' and bass's instrument, where layers have theirs
                LayerIcons::draw (g, juce::Rectangle<float> (40.0f, (float) (getHeight() - 28) * 0.5f, 28.0f, 28.0f).reduced (3), sign, Theme::muted, Theme::panel.withAlpha (1.0f));
            const auto area = bodyArea();
            g.reduceClipRegion (realBody());   // (zoomed: the riff runs past the lane both ways)
            if (! hasClip())
            {   // an empty lane: every other bar a little lighter
                const int bars = juce::jmax (1, st.riff().bars);
                g.setColour (Theme::screen); g.fillRect (area);
                g.setColour (Theme::mix (Theme::screen, Theme::panel, 0.45f));
                for (int b = 0; b < bars; b += 2)
                    g.fillRect (juce::Rectangle<float> ((float) area.getX() + (float) area.getWidth() * (float) b / (float) bars, (float) area.getY(),
                                                        (float) area.getWidth() / (float) bars, (float) area.getHeight()));
                drawBeatGrid (g, area, st.riff().bars, st.riff().beatsPerBar);
            }
            paintBody (g, area);
            return;
        }
        auto head = getLocalBounds().removeFromLeft (hw());
        g.setColour (Theme::panel); g.fillRect (head);
        g.setColour (Theme::line);
        g.fillRect (head.getRight() - 1, 0, 1, getHeight());
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
        if (accent.isOpaque()) { g.setColour (accent); g.fillRect (0, 0, 3, getHeight() - 1); }
        if (sign.isNotEmpty()) LayerIcons::draw (g, juce::Rectangle<float> (40.0f, (float) (getHeight() - 28) * 0.5f, 28.0f, 28.0f).reduced (3), sign, Theme::muted, Theme::panel.withAlpha (1.0f));
        auto body = bodyArea();
        g.reduceClipRegion (realBody());
        if (tint.getAlpha() > 0) { g.setColour (tint); g.fillRect (realBody()); }
        drawBeatGrid (g, body, st.riff().bars, st.riff().beatsPerBar);
        paintBody (g, body);
    }
    // The lane as shown, and (2.4.5, zoomed in the editor) the whole riff's lane, which may run past it both ways:
    // everything is drawn and placed on bodyArea(), and clipped to realBody()
    juce::Rectangle<int> realBody() const { return getLocalBounds().withTrimmedLeft (hw()).withTrimmedBottom (1); }
    juce::Rectangle<int> bodyArea() const { return lanes != nullptr ? lanes->virtualBody (realBody()) : realBody(); }
    virtual void paintBody (juce::Graphics&, juce::Rectangle<int>) {}
    virtual bool hasClip() const { return false; }   // something to show on the lane
    AppState& st; juce::Colour accent { 0x00000000 }, tint { 0x00000000 };
    juce::String sign;   // the icon of a lane that isn't a layer (drums, bass)
};

struct DrumRow : RowBase
{
    DrumRow (AppState& s) : RowBase (s)
    {
        sign = "drums";
        name.setText ("Drums", juce::dontSendNotification);
        name.setFont (juce::FontOptions (14.0f, Theme::soft() ? juce::Font::plain : juce::Font::bold));
        name.setColour (juce::Label::textColourId, Theme::soft() ? Theme::text : Theme::muted);
        miniButton (m, "M", "Mute drums"); miniButton (so, "S", "Solo drums");
        m.setToggleState (st.riff().drumMute, juce::dontSendNotification);
        so.setToggleState (st.riff().drumSolo, juce::dontSendNotification);
        m.getProperties().set ("onColour", (juce::int64) Theme::mute.getARGB());
        m.onClick = [this] { auto& r = st.riff(); r.drumMute = ! r.drumMute; st.changed (R_EDITOR); };
        so.onClick = [this] { auto& r = st.riff(); r.drumSolo = ! r.drumSolo; st.changed (R_EDITOR); };
        vol.setSliderStyle (juce::Slider::LinearHorizontal);
        vol.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        vol.setRange (0, Riff::maxDrumVolume, 0.01);   // up to +6 dB: some kits and imports need it
        vol.setValue (st.riff().drumVolume, juce::dontSendNotification);
        vol.setDoubleClickReturnValue (true, 0.8);
        vol.setTooltip ("Drum volume in this riff");
        vol.onValueChange = [this] { st.riff().drumVolume = (float) vol.getValue(); st.changed (0); };
        MidiLearn::get().add (vol, "drums.vol", "Drum volume");
        styleLbl.setText (st.riff().drums.style, juce::dontSendNotification);   // (the lane is only there while the drummer is on)
        styleLbl.setColour (juce::Label::textColourId, Theme::muted);
        styleLbl.setFont (juce::FontOptions (12.0f));
        badge.spark = Theme::accent;
        badge.setTitle ("Virtual Drummer");
        badge.setTooltip ("Played by the Virtual Drummer, not recorded. Click to open it (switch it off there).");
        badge.onClick = [this] { if (st.showTab) st.showTab ("VIRTUAL DRUMMER"); };
        for (auto* c : std::initializer_list<juce::Component*> { &badge, &name, &m, &so, &vol, &styleLbl }) addAndMakeVisible (c);
        setTooltip ("Click the lane to open the Virtual Drummer");
    }
    void resized() override
    {
        auto r = getLocalBounds().removeFromLeft (hw()).reduced (8, (getHeight() - 26) / 2);
        badge.setBounds (r.removeFromLeft (26)); r.removeFromLeft (6);   // (where layers have R)
        name.setBounds (r.removeFromLeft (80).withTrimmedLeft (30));   // (the icon's column: see sign)
        m.setBounds (r.removeFromLeft (26)); r.removeFromLeft (4);
        so.setBounds (r.removeFromLeft (26)); r.removeFromLeft (6);
        vol.setBounds (r.removeFromLeft (96).withY (3).withBottom (getHeight() - 3)); r.removeFromLeft (8);   // (its value shows under the track)
        styleLbl.setBounds (r);
    }
    void paintBody (juce::Graphics& g, juce::Rectangle<int> body) override
    {
        const auto& d = st.riff().drums;
        if (! d.enabled) return;
        const int steps = d.stepsPerBar(), total = steps * st.riff().bars, patLen = juce::jmax (1, d.length());
        const int lanes[] = { Lane::kick, Lane::snare, Lane::chh };
        if (Theme::soft())
        {
            const auto clip = drawClip (g, body, Theme::trackColour (7), st.riff().bars, st.riff().beatsPerBar, 0.08f);
            if (steps <= 0) return;
            const juce::Colour pads[] = { Theme::accent, Theme::trackColour (1), Theme::trackColour (7) };
            const float row = (clip.getHeight() - 5.0f) / 3.0f, col = clip.getWidth() / (float) total;
            for (int k = 0; k < 3; ++k)
                for (int i = 0; i < total; ++i)
                {
                    const int v = playedStep (d, lanes[k], i % patLen).value;
                    if (! v) continue;
                    const float w = juce::jmax (2.0f, col - juce::jmin (4.0f, col * 0.25f));
                    g.setColour (pads[k].withAlpha (v == Step::accent ? 1.0f : v == Step::ghost ? 0.35f : 0.8f));
                    g.fillRoundedRectangle (clip.getX() + (float) i * col + (col - w) * 0.5f, clip.getY() + 3.5f + (float) k * row, w, row - 2.5f, juce::jmin (2.5f, w * 0.4f));
                }
            return;
        }
        const juce::Colour cols[] = { Theme::accent, juce::Colour (0xffff6b9a), Theme::muted };
        for (int k = 0; k < 3; ++k)
            for (int i = 0; i < total; ++i)
            {
                const int v = playedStep (d, lanes[k], i % patLen).value;   // as played at the riff's intensity
                if (! v || steps <= 0) continue;
                const float x = body.getX() + (float) i / total * body.getWidth();
                g.setColour (cols[k].withAlpha (v == Step::accent ? 1.0f : v == Step::ghost ? 0.3f : 0.6f));
                g.fillRect (x + 1, (float) body.getY() + 9 + k * 12, juce::jmax (2.0f, (float) body.getWidth() / total - 2), 7.0f);
            }
    }
    bool hasClip() const override { return st.riff().drums.enabled; }
    void mouseDown (const juce::MouseEvent& e) override { if (e.x > hw() && st.showTab) st.showTab ("VIRTUAL DRUMMER"); }
    VirtualBadge badge; juce::Label name, styleLbl; juce::TextButton m, so; ValueSlider vol;
};

// The Virtual Bassist's lane: its notes, higher notes drawn higher.
struct BassRow : RowBase
{
    BassRow (AppState& s) : RowBase (s)
    {
        sign = "bass";
        name.setText ("Bass", juce::dontSendNotification);
        name.setFont (juce::FontOptions (14.0f, Theme::soft() ? juce::Font::plain : juce::Font::bold));
        name.setColour (juce::Label::textColourId, Theme::soft() ? Theme::text : Theme::muted);
        miniButton (m, "M", "Mute bass"); miniButton (so, "S", "Solo bass");
        m.setToggleState (st.riff().bassMute, juce::dontSendNotification);
        so.setToggleState (st.riff().bassSolo, juce::dontSendNotification);
        m.getProperties().set ("onColour", (juce::int64) Theme::mute.getARGB());
        m.onClick = [this] { auto& r = st.riff(); r.bassMute = ! r.bassMute; st.changed (R_EDITOR); };
        so.onClick = [this] { auto& r = st.riff(); r.bassSolo = ! r.bassSolo; st.changed (R_EDITOR); };
        vol.setSliderStyle (juce::Slider::LinearHorizontal);
        vol.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        vol.setRange (0, 1.2, 0.01);
        vol.setValue (st.riff().bassVolume, juce::dontSendNotification);
        vol.setDoubleClickReturnValue (true, 0.8);
        vol.setTooltip ("Bass volume in this riff");
        vol.onValueChange = [this] { st.riff().bassVolume = (float) vol.getValue(); st.changed (0); };
        MidiLearn::get().add (vol, "bass.vol", "Bass volume");
        const auto& b = st.riff().bass;
        styleLbl.setText (b.style.isNotEmpty() ? b.style : juce::String ("on"), juce::dontSendNotification);   // (only there while the bassist is on)
        styleLbl.setColour (juce::Label::textColourId, Theme::muted);
        styleLbl.setFont (juce::FontOptions (12.0f));
        badge.spark = Theme::soft() ? Theme::trackColour (6) : juce::Colour (0xff4fc3f7);   // (its notes' colour)
        badge.setTitle ("Virtual Bassist");
        badge.setTooltip ("Played by the Virtual Bassist, not recorded. Click to open it (switch it off there).");
        badge.onClick = [this] { if (st.showTab) st.showTab ("VIRTUAL BASSIST"); };
        for (auto* c : std::initializer_list<juce::Component*> { &badge, &name, &m, &so, &vol, &styleLbl }) addAndMakeVisible (c);
        setTooltip ("Click the lane to open the Virtual Bassist");
    }
    void resized() override
    {
        auto r = getLocalBounds().removeFromLeft (hw()).reduced (8, (getHeight() - 26) / 2);
        badge.setBounds (r.removeFromLeft (26)); r.removeFromLeft (6);   // (where layers have R)
        name.setBounds (r.removeFromLeft (80).withTrimmedLeft (30));   // (the icon's column: see sign)
        m.setBounds (r.removeFromLeft (26)); r.removeFromLeft (4);
        so.setBounds (r.removeFromLeft (26)); r.removeFromLeft (6);
        vol.setBounds (r.removeFromLeft (96).withY (3).withBottom (getHeight() - 3)); r.removeFromLeft (8);   // (its value shows under the track)
        styleLbl.setBounds (r);
    }
    void paintBody (juce::Graphics& g, juce::Rectangle<int> body) override
    {
        const auto& b = st.riff().bass;
        if (! hasClip()) return;
        const int total = b.stepsPerBar * st.riff().bars;
        int lo = 127, hi = 0;
        for (auto& n : b.notes) { lo = juce::jmin (lo, n.pitch); hi = juce::jmax (hi, n.pitch); }
        const float span = (float) juce::jmax (12, hi - lo);
        const float top = (float) body.getY() + 8, h = (float) body.getHeight() - 22;
        if (Theme::soft()) drawClip (g, body, Theme::trackColour (6), st.riff().bars, st.riff().beatsPerBar);
        g.setColour (Theme::soft() ? Theme::trackColour (6) : juce::Colour (0xff4fc3f7));
        for (int rep = 0; rep * b.length() < total; ++rep)
            for (auto& n : b.notes)
            {
                const int at = rep * b.length() + n.step;
                if (at >= total) continue;
                const float x = body.getX() + (float) at / total * body.getWidth();
                const float w = juce::jmax (2.0f, (float) juce::jmin (n.length, total - at) / total * body.getWidth() - 1.5f);
                const float y = top + (1.0f - (float) (n.pitch - lo) / span) * h;
                g.setOpacity (0.45f + 0.55f * n.velocity / 127.0f);
                g.fillRoundedRectangle (x, y, w, 6.0f, 2.0f);
            }
    }
    bool hasClip() const override
    {
        const auto& b = st.riff().bass;
        return b.enabled && ! b.notes.empty() && b.length() > 0 && b.stepsPerBar * st.riff().bars > 0 && b.stepsPerBar == st.riff().beatsPerBar * 4;
    }
    void mouseDown (const juce::MouseEvent& e) override { if (e.x > hw() && st.showTab) st.showTab ("VIRTUAL BASSIST"); }
    VirtualBadge badge; juce::Label name, styleLbl; juce::TextButton m, so; ValueSlider vol;
};

struct TrackRow : RowBase
{
    TrackRow (AppState& s, LanesComponent& o, int i) : RowBase (s), owner (o), index (i)
    {
        const auto layerName = st.riff().layerName (i);
        const auto& mx = st.riff().mix[(size_t) i];          // this riff's volume, pan, mute and solo
        accent = Theme::trackColour (i);
        takeId = st.riff().takes[(size_t) i];
        if (st.armed == i) tint = Theme::rec.withAlpha (0.05f);
        miniButton (arm, "R", "Arm this layer for recording (or press 1-9). Click again to disarm it.");
        arm.getProperties().set ("round", true);
        arm.getProperties().set ("onColour", (juce::int64) Theme::rec.getARGB());
        arm.getProperties().set ("textColour", (juce::int64) Theme::rec.getARGB());
        arm.setToggleState (st.armed == i, juce::dontSendNotification);
        arm.onClick = [this] { st.armed = st.armed == index ? -1 : index; st.refresh (R_EDITOR); };   // click again to disarm
        {
            // long names ("Rhythm Take 2") get smaller to fit the box rather than being cut off
            const float w = (float) juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (14.0f, juce::Font::bold), layerName);
            const float size = juce::jlimit (10.5f, 14.0f, 14.0f * 76.0f / juce::jmax (1.0f, w));
            name.setFont (Theme::soft() ? Skin::ui (size, true) : juce::Font (juce::FontOptions (size, juce::Font::bold)));
        }
        icon.set (LayerIcons::shown (mx.icon, layerName));
        icon.setTooltip (LayerIcons::label (LayerIcons::shown (mx.icon, layerName)) + ": click to choose another icon for this layer");
        icon.setTitle ("Icon");
        icon.onPick = [this] { owner.pickIcon (index); };
        icon.addMouseListener (this, false);       // right-click: the layer menu, as on the name
        name.setText (layerName, juce::dontSendNotification);
        name.setCaretPosition (0);
        name.setTooltip (layerName);
        name.setJustification (juce::Justification::centredLeft);
        name.setIndents (4, 0);
        name.setPopupMenuEnabled (false);          // right-click on the name opens the layer menu instead
        name.addMouseListener (this, false);
        setTooltip (rowTip());
        name.onFocusLost = name.onReturnKey = [this] { auto& r = st.riff(); if (index < r.numLayers()) r.names[(size_t) index] = name.getText(); st.changed (0, false); };
        miniButton (m, "M", "Mute"); miniButton (so, "S", "Solo");
        m.getProperties().set ("onColour", (juce::int64) Theme::mute.getARGB());
        m.setToggleState (mx.mute, juce::dontSendNotification);
        so.setToggleState (mx.solo, juce::dontSendNotification);
        m.onClick = [this] { auto& x = st.riff().mix[(size_t) index]; x.mute = ! x.mute; st.changed (R_EDITOR); };
        so.onClick = [this] { auto& x = st.riff().mix[(size_t) index]; x.solo = ! x.solo; st.changed (R_EDITOR); };
        miniButton (fx, "FX", "");
        FxStripEditor::styleButton (fx, mx.fx, "Layer FX");
        fx.layerFxOn = st.riff().fx.active();   // beta 3: shows when this riff's LAYER FX covers this layer too
        fx.onClick = [this] { FxStripEditor::open (st, FxStripEditor::Kind::layer, st.selRiff, index, fx); };
        for (auto* sl : { &vol, &pan })
        {
            sl->setSliderStyle (juce::Slider::LinearHorizontal);
            sl->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        }
        vol.setRange (0, 1.2, 0.01); vol.setValue (mx.volume, juce::dontSendNotification); vol.setDoubleClickReturnValue (true, 0.8); vol.setTooltip ("Volume in this riff (double-click for the default)");
        pan.setRange (-1, 1, 0.05); pan.setValue (mx.pan, juce::dontSendNotification); pan.setDoubleClickReturnValue (true, 0); pan.setTooltip ("Pan in this riff (double-click to centre)");
        vol.onValueChange = [this] { st.riff().mix[(size_t) index].volume = (float) vol.getValue(); st.changed (0); };
        pan.onValueChange = [this] { st.riff().mix[(size_t) index].pan = (float) pan.getValue(); st.changed (0); };
        // 2.4.5: MIDI learn, by the layer's number (so it follows the layer in every riff)
        MidiLearn::get().add (vol, "layer" + juce::String (index + 1) + ".vol", "Volume of layer " + juce::String (index + 1));
        MidiLearn::get().add (pan, "layer" + juce::String (index + 1) + ".pan", "Pan of layer " + juce::String (index + 1));
        miniButton (del, "X", "Delete this layer (or select it and press Delete)");
        del.getProperties().set ("flat", true);   // (Bloom in the Window: a plain cross)
        // COMP: on a layer with takes to comp (after recording with TAKES: LOOP)
        if (CompEditor::hasTakes (st, st.selRiff, i))
        {
            const int n = CompEditor::candidateCount (st, st.selRiff, i);
            comp.setButtonText ("COMP");
            comp.getProperties().set ("bold", true);
            comp.setTooltip ("Build " + layerName + " from the best bars of its " + juce::String (n) + " takes (or arm it and press C)");
            comp.onClick = [this] { if (st.openComp) st.openComp (index); };
            addAndMakeVisible (comp);
        }
        del.onClick = [this] { st.deleteLayer (index); };
        clear.setButtonText ("Clear"); clear.getProperties().set ("ghost", true);
        clear.setTooltip ("Delete this take");
        clear.onClick = [this]
        {
            auto& r = st.riff();
            r.takes[(size_t) index] = {};
            st.changed (R_EDITOR | R_RIFFS);
            st.sayWithUndo ("Cleared " + r.layerName (index));
        };
        for (auto* lbl : { &panL, &panR })
        {
            lbl->setFont (juce::FontOptions (10.0f, juce::Font::bold));
            lbl->setColour (juce::Label::textColourId, Theme::muted);
            lbl->setJustificationType (juce::Justification::centred);
            lbl->setInterceptsMouseClicks (false, false);
            lbl->setBorderSize ({});
        }
        panL.setText ("L", juce::dontSendNotification); panR.setText ("R", juce::dontSendNotification);
        for (auto* c : std::initializer_list<juce::Component*> { &arm, &icon, &name, &m, &so, &fx, &vol, &panL, &pan, &panR, &del }) addAndMakeVisible (c);
        addChildComponent (clear);
        // 2.4.5: VOL opens the layer's volume envelope on its lane
        miniButton (envBtn, "VOL", "Volume envelope: click the lane to add points, drag them, double-click one to delete it, right-click for Silence, fades and Reset");
        envBtn.setClickingTogglesState (true);
        envBtn.setToggleState (envOpen(), juce::dontSendNotification);
        envBtn.onClick = [this] { if (envBtn.getToggleState()) owner.envShown.insert (index); else owner.envShown.erase (index); repaint(); };
        addChildComponent (envBtn);
        envBtn.setVisible (owner.editor && takeId.isNotEmpty());   // (on the main screen: right-click the layer, Volume envelope)
        if (owner.editor)
        {   // 2.4.5: the LAYER EDITOR's lanes: name, M, S, FX and VOL
            for (auto* c : std::initializer_list<juce::Component*> { &arm, &icon, &vol, &pan, &panL, &panR, &del, &comp }) c->setVisible (false);
            envBtn.setButtonText ("VOL");
            envBtn.setTooltip ("Show this layer's volume envelope on its lane: click to add points, drag them, double-click one to delete it, right-click for Silence, fades and Reset");
        }
        dim = mx.mute || (st.riff().anySolo() && ! mx.solo);   // (as the engine hears it)
        setWantsKeyboardFocus (true);   // (its keys go on up to the main window's shortcuts)
    }
    void resized() override
    {
        if (owner.editor)
        {
            auto r = getLocalBounds().removeFromLeft (hw()).reduced (12, 0).withTrimmedLeft (34);
            r = r.withSizeKeepingCentre (r.getWidth(), 58);
            name.setBounds (r.removeFromTop (26));
            r.removeFromTop (6);
            for (auto* b : std::initializer_list<juce::Component*> { &m, &so, &fx, &envBtn })
            {
                b->setBounds (r.removeFromLeft (b == &envBtn ? 42 : 30).withHeight (26));
                r.removeFromLeft (6);
            }
            clear.setBounds (getWidth() - 70, 6, 60, 22);
            return;
        }
        auto r = getLocalBounds().removeFromLeft (hw()).reduced (8, (getHeight() - 26) / 2);
        arm.setBounds (r.removeFromLeft (26)); r.removeFromLeft (6);
        icon.setBounds (r.removeFromLeft (28).withSizeKeepingCentre (28, 28)); r.removeFromLeft (2);
        name.setBounds (r.removeFromLeft (84).expanded (0, 2)); r.removeFromLeft (4);
        m.setBounds (r.removeFromLeft (26)); r.removeFromLeft (4);
        so.setBounds (r.removeFromLeft (26)); r.removeFromLeft (4);
        fx.setBounds (r.removeFromLeft (30)); r.removeFromLeft (6);
        del.setBounds (r.removeFromRight (22).withSizeKeepingCentre (22, 22)); r.removeFromRight (8);
        vol.setBounds (r.removeFromLeft (64).withY (3).withBottom (getHeight() - 3)); r.removeFromLeft (10);   // (values show under the tracks)
        panL.setBounds (r.removeFromLeft (10));
        panR.setBounds (r.removeFromRight (10));
        pan.setBounds (r.expanded (4, 0).withY (3).withBottom (getHeight() - 3));
        clear.setBounds (getWidth() - 70, 6, 60, 22);
        envBtn.setBounds (hw() + 6, 6, 40, 20);
        comp.setBounds (getWidth() - 140, 6, 62, 22);
    }
    void mouseEnter (const juce::MouseEvent&) override { clear.setVisible (takeId.isNotEmpty()); }
    void paint (juce::Graphics& g) override
    {
        RowBase::paint (g);
        juce::Graphics::ScopedSaveState keep (g);
        g.reduceClipRegion (realBody());
        paintSelection (g);
        if (hasClip()) paintEnvelope (g);
    }
    bool onEnvelope (const juce::MouseEvent& e) const { return e.eventComponent == this && envOpen() && hasClip() && realBody().contains (e.getPosition()); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (onEnvelope (e))
        {
            if (e.mods.isPopupMenu()) { showEnvMenu (e); return; }
            dragging = pointNear (e.position);
            if (dragging < 0)
            {   // a new point on the line where you clicked (or where you clicked, if the line's elsewhere)
                const double b = beatAt ((float) e.x, ! e.mods.isShiftDown());
                env().add (b, gainAt ((float) e.y));
                const auto& pts = env().points;
                for (int i = 0; i < (int) pts.size(); ++i) if (std::abs (pts[(size_t) i].beat - b) < 1.0e-6) dragging = i;
            }
            repaint();
            return;
        }
        const bool onBody = e.eventComponent == this && realBody().contains (e.getPosition());
        if (e.mods.isPopupMenu())
        {
            const double b = beatAt ((float) e.x, ! e.mods.isShiftDown());
            if (onBody && owner.editor && owner.hasSelection() && owner.sel.layer == index && b >= owner.sel.from - 1.0e-9 && b <= owner.sel.to + 1.0e-9) showEditMenu();
            else showLayerMenu (onBody && owner.editor ? b : -1.0);
            return;
        }
        // 2.4.5 Beta 2 (Marcus): parts of layers are only edited in the LAYER EDITOR, so a stray click on the
        // main screen never changes a take. There, right-click a layer: Edit in the layer editor...
        if (onBody && owner.editor)
        {   // 2.4.5: drag across the lane to select part of the layer (snapped to 16ths of a beat; Shift: anywhere).
            // The lane takes the keyboard (out of the name box, say), so Ctrl+C, Ctrl+X, Ctrl+V and Delete reach the editing.
            grabKeyboardFocus();
            selecting = true;
            selAnchor = beatAt ((float) e.x, ! e.mods.isShiftDown());
            owner.select (index, selAnchor, selAnchor);
        }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (selecting && e.eventComponent == this)
        {
            const double b = beatAt ((float) e.x, ! e.mods.isShiftDown());
            owner.select (index, selAnchor, b);
            setTooltip (LanesComponent::beatText (st.riff(), owner.sel.from) + " to " + LanesComponent::beatText (st.riff(), owner.sel.to));
            return;
        }
        if (dragging < 0 || e.eventComponent != this) return;
        auto& pts = env().points;
        if (dragging >= (int) pts.size()) { dragging = -1; return; }
        const double lo = dragging > 0 ? pts[(size_t) dragging - 1].beat : 0.0, hi = dragging + 1 < (int) pts.size() ? pts[(size_t) dragging + 1].beat : totalBeats();
        pts[(size_t) dragging].beat = juce::jlimit (lo, hi, beatAt ((float) e.x, ! e.mods.isShiftDown()));
        pts[(size_t) dragging].gain = gainAt ((float) e.y);
        setTooltip (juce::String (juce::roundToInt (pts[(size_t) dragging].gain * 100.0f)) + "%");
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (selecting) { selecting = false; setTooltip (rowTip()); return; }
        if (dragging < 0 || e.eventComponent != this) return;
        dragging = -1;
        setTooltip (rowTip());
        envChanged ("Volume envelope of");
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (! onEnvelope (e))
        {   // 2.4.5: double-click the lane: select that bar
            if (! owner.editor || e.eventComponent != this || ! realBody().contains (e.getPosition())) return;
            const int bpb = juce::jmax (1, st.riff().beatsPerBar);
            const double bar = std::floor (beatAt ((float) e.x, false) / bpb) * bpb;
            owner.select (index, bar, juce::jmin (totalBeats(), bar + bpb));
            return;
        }
        const int i = pointNear (e.position);
        if (i < 0) return;
        env().points.erase (env().points.begin() + i);
        dragging = -1;
        envChanged ("Volume envelope of");
    }

    // Put `take` into riff/track. what: what that was, for the message and for undo.
    void placeTake (const juce::String& riffId, int track, const juce::String& take, const juce::String& what)
    {
        auto* r = st.project.findRiff (riffId);
        if (! r) return;
        r->takes[(size_t) track] = take;
        st.history.name (what);
        st.changed (R_EDITOR | R_RIFFS);
        st.sayWithUndo (what);
    }

    static juce::String rowTip() { return "Drag across a layer to select part of it (cut, copy, paste, volume, fades: right-click it). Right-click elsewhere for the layer menu"; }

    // 2.4.5: the selected part of this layer (or where a paste goes)
    void paintSelection (juce::Graphics& g)
    {
        const auto& s = owner.sel;
        if (s.riffId != st.selRiff || s.layer != index) return;
        const auto a = envArea();
        const float x1 = xOf (s.from), x2 = xOf (s.to);
        if (s.range())
        {
            const auto r = juce::Rectangle<float> (x1, (float) bodyArea().getY(), juce::jmax (1.0f, x2 - x1), (float) bodyArea().getHeight());
            g.setColour (Theme::text.withAlpha (0.16f)); g.fillRect (r);
            g.setColour (Theme::text.withAlpha (0.75f));
            g.fillRect (r.withWidth (1.5f)); g.fillRect (r.withX (r.getRight() - 1.5f).withWidth (1.5f));
        }
        else
        {
            g.setColour (Theme::text.withAlpha (0.8f));
            g.fillRect (juce::Rectangle<float> (x1 - 0.75f, a.getY() - 4.0f, 1.5f, a.getHeight() + 8.0f));
        }
    }

    void showEditMenu()
    {
        using E = LanesComponent::Edit;
        const auto& s = owner.sel;
        const bool has = hasClip();
        const bool canPaste = st.editClip.audio != nullptr && st.editClip.audio->getNumSamples() > 0;
        juce::PopupMenu m, vol, xf;
        m.addSectionHeader (st.riff().layerName (index) + ": " + LanesComponent::beatText (st.riff(), s.from) + " to " + LanesComponent::beatText (st.riff(), s.to));
        m.addItem (1, "Cut  (Ctrl+X)", has);
        m.addItem (2, "Copy  (Ctrl+C)", has);
        m.addItem (3, canPaste ? "Paste here  (Ctrl+V: " + st.editClipLabel + ")" : juce::String ("Paste here  (Ctrl+V)"), canPaste);
        m.addItem (4, "Silence  (Delete)", has);
        m.addSeparator();
        const float steps[] { 6, 3, 1, -1, -3, -6, -12 };
        for (int i = 0; i < 7; ++i) vol.addItem (10 + i, (steps[i] > 0 ? "Louder: +" : "Softer: ") + juce::String (steps[i], 0) + " dB");
        m.addSubMenu ("Volume of this part", vol, has);
        m.addItem (20, "Fade in", has);
        m.addItem (21, "Fade out", has);
        const int ms = st.props.getUserSettings()->getIntValue ("editCrossfadeMs", 10);
        for (int c : LayerEdit::crossfadeChoices()) xf.addItem (30 + c, juce::String (c) + " ms", true, c == ms);
        m.addSubMenu ("Crossfade when pasting", xf);
        m.addSeparator();
        m.addItem (40, "Select none  (Esc)");
        m.addItem (41, "Layer menu...");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, steps] (int r)
        {
            if (r == 1) owner.edit (E::cut);
            else if (r == 2) owner.edit (E::copy);
            else if (r == 3) owner.edit (E::paste);
            else if (r == 4) owner.edit (E::silence);
            else if (r >= 10 && r < 17) owner.edit (E::gain, steps[r - 10]);
            else if (r == 20) owner.edit (E::fadeIn);
            else if (r == 21) owner.edit (E::fadeOut);
            else if (r >= 30 && r < 1000) st.props.getUserSettings()->setValue ("editCrossfadeMs", r - 30);
            else if (r == 40) owner.edit (E::selectNone);
            else if (r == 41) showLayerMenu();
        });
    }

    void showLayerMenu (double beat = -1.0)
    {
        const bool has = takeId.isNotEmpty() && st.project.takes.count (takeId) > 0;
        const bool canPaste = st.layerClipboard.isNotEmpty() && st.project.takes.count (st.layerClipboard) > 0;
        const auto& tracks = st.riff().names;   // this riff's layers
        juce::PopupMenu m, toLayer, toRiff;
        for (int t = 0; t < (int) tracks.size(); ++t)
            if (t != index)
                toLayer.addItem (100 + t, juce::String (t + 1) + "  " + tracks[(size_t) t]
                                 + (st.riff().takes[(size_t) t].isNotEmpty() ? "  (replace)" : ""), has);
        // another riff: onto its layer with the same name, or a new layer with this one's name
        for (size_t k = 0; k < st.project.riffs.size(); ++k)
        {
            const auto& rf = st.project.riffs[k];
            if (rf.id == st.selRiff) continue;
            const auto at = std::find (rf.names.begin(), rf.names.end(), tracks[(size_t) index]);
            const auto note = at == rf.names.end() ? juce::String ("  (new layer)")
                            : rf.takes[(size_t) (at - rf.names.begin())].isNotEmpty() ? juce::String ("  (replace)") : juce::String();
            toRiff.addItem (200 + (int) k, rf.name + note, has);
        }
        m.addSectionHeader ("Layer " + juce::String (index + 1) + ": " + tracks[(size_t) index]);
        if (owner.editor)
        {   // 2.4.5: part of a layer (LayerEdit.h), in the LAYER EDITOR only
            const bool canPasteAudio = beat >= 0 && st.editClip.audio != nullptr && st.editClip.audio->getNumSamples() > 0;
            if (canPasteAudio) m.addItem (11, "Paste " + st.editClipLabel + " at " + LanesComponent::beatText (st.riff(), beat));
            m.addItem (12, "Select all of it (to edit)", has);
        }
        else
        {
            juce::PopupMenu::Item open ("Edit in the layer editor...");
            open.itemID = 13;
            open.setColour (Theme::accent);
            m.addItem (std::move (open));
        }
        m.addSeparator();
        m.addItem (1, "Copy layer", has);
        m.addItem (2, canPaste ? "Paste layer here  (" + st.layerClipboardLabel + ")" : juce::String ("Paste layer here"), canPaste);
        m.addSeparator();
        m.addSubMenu ("Copy to layer", toLayer, has);
        m.addSubMenu ("Copy to riff", toRiff, has && st.project.riffs.size() > 1);
        m.addSeparator();
        const bool canComp = has && CompEditor::candidateCount (st, st.selRiff, index) >= 2;
        m.addItem (6, canComp ? juce::String ("Comp takes...") : juce::String ("Comp takes...  (record more takes with TAKES: LOOP)"), canComp);
        m.addSeparator();
        m.addItem (7, has ? juce::String ("Import audio (replace)...") : juce::String ("Import audio..."), true);
        m.addItem (10, "Bounce layers to a new layer...", has && st.riff().numLayers() < kMaxLayers);
        m.addSeparator();
        m.addItem (3, "Clear recording", has);
        m.addItem (4, "Delete layer" + juce::String (has ? "..." : ""), true);
        m.addItem (8, "Icon...", true);
        if (owner.editor) m.addItem (9, "Volume envelope", has, envOpen());
        m.addItem (5, "Add new layer", st.riff().numLayers() < kMaxLayers);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, has, beat] (int r)
        {
            if (r == 11) { owner.select (index, beat, beat); owner.edit (LanesComponent::Edit::paste); return; }
            if (r == 12) { owner.select (index, 0.0, totalBeats()); return; }
            if (r == 13) { if (st.openLayerEditor) st.openLayerEditor (index); return; }
            const auto riffId = st.selRiff;
            const auto tracks = st.riff().names;
            if (index >= (int) tracks.size()) return;
            if (r == 1 && has)
            {
                st.layerClipboard = takeId;
                st.layerClipboardLabel = st.riff().name + " / " + tracks[(size_t) index];
                st.toast ("Copied " + st.layerClipboardLabel + " - right-click another layer to paste", {}, {});
            }
            else if (r == 2) placeTake (riffId, index, st.layerClipboard, "Pasted " + st.layerClipboardLabel + " into " + tracks[(size_t) index]);
            else if (r == 3) clear.triggerClick();
            else if (r == 6) { if (st.openComp) st.openComp (index); }
            else if (r == 7) owner.chooseAudioFor (index);
            else if (r == 10) owner.bounce (index);
            else if (r == 8) owner.pickIcon (index);
            else if (r == 9) { envBtn.setToggleState (! envOpen(), juce::dontSendNotification); envBtn.onClick(); }
            else if (r == 4) st.deleteLayer (index);
            else if (r == 5) st.addLayer();
            else if (r >= 100 && r < 100 + (int) tracks.size())
                placeTake (riffId, r - 100, takeId, "Copied " + tracks[(size_t) index] + " to " + tracks[(size_t) (r - 100)]);
            else if (r >= 200 && r - 200 < (int) st.project.riffs.size())
            {
                auto& dest = st.project.riffs[(size_t) (r - 200)];
                const auto nm = tracks[(size_t) index];
                int at = (int) (std::find (dest.names.begin(), dest.names.end(), nm) - dest.names.begin());
                if (at >= dest.numLayers())
                {
                    at = Project::addLayer (dest, nm);
                    if (at < 0) { st.toast (dest.name + " already has " + juce::String (kMaxLayers) + " layers", {}, {}); return; }
                    dest.mix[(size_t) at] = st.riff().mix[(size_t) index];
                }
                placeTake (dest.id, at, takeId, "Copied " + nm + " to riff " + dest.name);
            }
        });
    }
    void mouseExit (const juce::MouseEvent& e) override { if (! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition())) clear.setVisible (false); }
    void paintBody (juce::Graphics& g, juce::Rectangle<int> body) override
    {
        if (dim) { g.setColour (Theme::bg.withAlpha (0.4f)); g.fillRect (body); }
        auto it = st.project.takes.find (takeId);
        if (takeId.isEmpty() || it == st.project.takes.end())
        {
            g.setColour (Theme::muted.withAlpha (0.65f));
            g.setFont (Skin::font (12.0f));
            g.drawText (st.armed == index ? "Armed - press Record to record this riff" : owner.editor ? "Empty  (paste a part here: click, then Ctrl+V)" : "Empty  (record, or drop an audio file or REX loop on RiffForge)", realBody().withTrimmedLeft (14), juce::Justification::centredLeft);
            return;
        }
        const auto& peaks = owner.peaksFor (takeId);
        const double riffSamples = st.project.riffSeconds (st.riff()) * it->second.sampleRate;
        const double binsPerPx = riffSamples / kPeakBin / body.getWidth();
        const auto col = Theme::trackColour (index);
        const float covered = (float) juce::jmin (1.0, it->second.audio->getNumSamples() / riffSamples);
        if (Theme::soft()) { paintBars (g, body, peaks, binsPerPx, col, covered); return; }
        g.setColour (col.withAlpha (0.13f));
        g.fillRect (body.toFloat().withWidth (body.getWidth() * covered).reduced (0, 2));
        g.setColour (dim ? col.withAlpha (0.4f) : col);
        const float mid = (float) body.getCentreY(), half = body.getHeight() / 2.0f - 3;
        const auto shown = g.getClipBounds();
        for (int x = juce::jmax (0, shown.getX() - body.getX()); x < juce::jmin (body.getWidth(), shown.getRight() - body.getX()); ++x)
        {
            const size_t a = (size_t) (x * binsPerPx), b = juce::jmax (a + 1, (size_t) ((x + 1) * binsPerPx));
            if (a >= peaks.size()) break;
            float mn = 0, mx = 0;
            for (size_t k = a; k < b && k < peaks.size(); ++k) { mn = juce::jmin (mn, peaks[k].first); mx = juce::jmax (mx, peaks[k].second); }
            const float y1 = mid - juce::jmin (1.0f, mx * 1.3f) * half, y2 = mid - juce::jmax (-1.0f, mn * 1.3f) * half;
            g.fillRect ((float) body.getX() + x, y1, 1.0f, juce::jmax (1.0f, y2 - y1));
        }
    }
    bool hasClip() const override { return takeId.isNotEmpty() && st.project.takes.count (takeId) > 0; }

    // Bloom in the Window: the take as round bars, each as tall as the loudest moment it covers. While the riff
    // plays, the part still to come is paler.
    void paintBars (juce::Graphics& g, juce::Rectangle<int> body, const std::vector<std::pair<float, float>>& peaks, double binsPerPx, juce::Colour col, float covered)
    {
        const auto clip = drawClip (g, body, col, st.riff().bars, st.riff().beatsPerBar, 0.16f, covered);
        const float pitch = 5.0f, mid = clip.getCentreY(), half = clip.getHeight() * 0.5f - 3.0f;
        const double progress = owner.playProgress();
        const float now = progress >= 0 ? (float) body.getX() + (float) progress * (float) body.getWidth() : clip.getRight();
        juce::Path played, coming;
        const auto shown = g.getClipBounds().toFloat();
        for (int i = 0; (float) (i + 1) * pitch <= clip.getWidth(); ++i)
        {
            if (clip.getX() + (float) (i + 1) * pitch < shown.getX() || clip.getX() + (float) i * pitch > shown.getRight()) continue;
            const size_t a = (size_t) (i * pitch * binsPerPx), b = juce::jmax (a + 1, (size_t) ((i + 1) * pitch * binsPerPx));
            if (a >= peaks.size()) break;
            float peak = 0;
            for (size_t k = a; k < b && k < peaks.size(); ++k) peak = juce::jmax (peak, -peaks[k].first, peaks[k].second);
            const float x = clip.getX() + (float) i * pitch + 1.0f, h = juce::jmax (1.5f, juce::jmin (1.0f, peak * 1.3f) * half);
            auto& p = x + 1.5f <= now ? played : coming;
            p.addRoundedRectangle (x, mid - h, 3.0f, h * 2.0f, 1.5f);
        }
        const float alpha = dim ? 0.4f : 1.0f;
        g.setColour (Theme::mix (col, clipFill (col), 0.5f).withAlpha (alpha)); g.fillPath (coming);
        g.setColour (Theme::mix (col, Theme::text, 0.88f).withAlpha (alpha)); g.fillPath (played);
    }
    LanesComponent& owner; int index; juce::String takeId; bool dim = false;
    LayerIconButton icon;
    juce::TextButton arm, m, so, clear, del, comp, envBtn; FxButton fx; juce::TextEditor name; ValueSlider vol, pan { ValueSlider::pan }; juce::Label panL, panR;

    // ---- 2.4.5: the volume envelope (VOL): a line over the take, points to add, drag and delete
    int dragging = -1;   // the point being dragged
    bool selecting = false; double selAnchor = 0;   // 2.4.5: dragging out a selection
    bool envOpen() const { return owner.envShown.count (index) > 0; }
    Envelope& env() { return st.riff().mix[(size_t) index].env; }
    double totalBeats() const { return juce::jmax (1, st.riff().bars * st.riff().beatsPerBar); }
    juce::Rectangle<float> envArea() const { return bodyArea().toFloat().reduced (0.0f, 6.0f).withTrimmedRight (2.0f); }
    float xOf (double beat) const { const auto a = envArea(); return a.getX() + (float) (beat / totalBeats()) * a.getWidth(); }
    float yOf (float gain) const { const auto a = envArea(); return a.getBottom() - gain * a.getHeight(); }
    double beatAt (float x, bool snap) const
    {
        const auto a = envArea();
        const double b = juce::jlimit (0.0, totalBeats(), (double) (x - a.getX()) / a.getWidth() * totalBeats());
        const int div = owner.snapDiv;
        return snap && div > 0 ? std::round (b * div) / div : b;   // (to a 16th of a beat, or the editor's SNAP; Shift: anywhere)
    }
    float gainAt (float y) const { const auto a = envArea(); return juce::jlimit (0.0f, 1.0f, (a.getBottom() - y) / a.getHeight()); }
    int pointNear (juce::Point<float> p) const
    {
        const auto& pts = st.riff().mix[(size_t) index].env.points;
        for (int i = 0; i < (int) pts.size(); ++i)
            if (p.getDistanceFrom ({ xOf (pts[(size_t) i].beat), yOf (pts[(size_t) i].gain) }) < 7.0f) return i;
        return -1;
    }
    void paintEnvelope (juce::Graphics& g)
    {
        const auto& e = st.riff().mix[(size_t) index].env;
        if (! e.active() && ! envOpen()) return;
        const auto a = envArea();
        const bool open = envOpen();
        const auto col = open ? Theme::accent : Theme::mix (Theme::accent, Theme::muted, 0.5f).withAlpha (0.8f);
        juce::Path line;
        if (! e.active()) { line.startNewSubPath (a.getX(), yOf (1.0f)); line.lineTo (a.getRight(), yOf (1.0f)); }
        else
        {
            line.startNewSubPath (a.getX(), yOf (e.points.front().gain));
            for (auto& pt : e.points) line.lineTo (xOf (pt.beat), yOf (pt.gain));
            line.lineTo (a.getRight(), yOf (e.points.back().gain));
        }
        if (open)
        {   // under the line: a light wash, so the quiet parts read at a glance
            juce::Path wash (line);
            wash.lineTo (a.getRight(), a.getBottom()); wash.lineTo (a.getX(), a.getBottom()); wash.closeSubPath();
            g.setColour (col.withAlpha (0.10f)); g.fillPath (wash);
        }
        g.setColour (col); g.strokePath (line, juce::PathStrokeType (open ? 2.0f : 1.5f));
        if (open)
            for (int i = 0; i < (int) e.points.size(); ++i)
            {
                const juce::Point<float> c { xOf (e.points[(size_t) i].beat), yOf (e.points[(size_t) i].gain) };
                g.setColour (i == dragging ? Theme::text : col); g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (c));
                g.setColour (Theme::panel); g.drawEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (c), 1.0f);
            }
    }
    void envChanged (const juce::String& what)
    {
        st.history.name (what + " " + st.riff().layerName (index));
        st.changed (0);
        repaint();
    }
    void showEnvMenu (const juce::MouseEvent& e)
    {
        const double beat = beatAt ((float) e.x, false);
        const int bpb = st.riff().beatsPerBar;
        const double beatStart = std::floor (beat), barStart = std::floor (beat / bpb) * bpb;
        juce::PopupMenu m;
        m.addSectionHeader ("Volume envelope: " + st.riff().layerName (index));
        m.addItem (1, "Silence this beat");
        m.addItem (2, "Silence this bar");
        m.addItem (3, "Fade in over this bar");
        m.addItem (4, "Fade out over this bar");
        m.addSeparator();
        m.addItem (5, "Delete this point", pointNear (e.position) >= 0);
        m.addItem (6, "Reset envelope", env().active());
        m.addItem (7, "Hide envelope");
        const int nearPt = pointNear (e.position);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, beatStart, barStart, bpb, nearPt] (int r)
        {
            if (index >= st.riff().numLayers()) return;
            const double total = totalBeats(), fade = 1.0 / 16.0;   // (a 64th of a bar in 4/4: short enough to keep the edge, long enough not to click)
            auto& en = env();
            if (r == 1) { en.silence (beatStart, juce::jmin (total, beatStart + 1), fade); envChanged ("Silence in"); }
            else if (r == 2) { en.silence (barStart, juce::jmin (total, barStart + bpb), fade); envChanged ("Silence in"); }
            else if (r == 3) { const float to = en.at (barStart + bpb); en.add (barStart, 0.0f); en.add (barStart + bpb, to); envChanged ("Fade in"); }
            else if (r == 4) { const float from = en.at (barStart); en.add (barStart, from); en.add (barStart + bpb, 0.0f); envChanged ("Fade out"); }
            else if (r == 5 && nearPt >= 0 && nearPt < (int) en.points.size()) { en.points.erase (en.points.begin() + nearPt); envChanged ("Volume envelope of"); }
            else if (r == 6) { en.points.clear(); envChanged ("Reset the volume envelope of"); }
            else if (r == 7) { owner.envShown.erase (index); envBtn.setToggleState (false, juce::dontSendNotification); repaint(); }
        });
    }
};
}

void LanesComponent::pickIcon (int layer)
{
    const auto& r = st.riff();
    const int row = layer + virtualRows;   // (drums and bass when they're on, then the layers)
    if (layer < 0 || layer >= r.numLayers() || row >= rows.size()) return;
    const auto name = r.layerName (layer);
    int others = -1;             // (not this one)
    for (auto& x : st.project.riffs) others += (int) std::count (x.names.begin(), x.names.end(), name);
    auto picker = std::make_unique<LayerIconPicker> (name, r.mix[(size_t) layer].icon, others);
    picker->onChoose = [sp = juce::Component::SafePointer<LanesComponent> (this), riffId = r.id, layer] (const juce::String& icon, bool everyRiff)
    {
        if (sp != nullptr) sp->setIcon (riffId, layer, icon, everyRiff);
    };
    juce::CallOutBox::launchAsynchronously (std::move (picker), rows[row]->localAreaToGlobal (juce::Rectangle<int> (38, 8, 30, rowH() - 16)), nullptr);
}

// ---- 2.4.5: editing part of a layer (LayerEdit.h)
double LanesComponent::totalBeats() const { return juce::jmax (1, st.riff().bars * st.riff().beatsPerBar); }

juce::Rectangle<int> LanesComponent::virtualBody (juce::Rectangle<int> shown) const
{
    const double total = totalBeats();
    if (viewBeats <= 0 || viewBeats >= total) return shown;
    const double w = shown.getWidth() * total / viewBeats;
    return { (int) std::lround (shown.getX() - viewFrom / total * w), shown.getY(), (int) std::lround (w), shown.getHeight() };
}

void LanesComponent::repaintLanes()
{
    for (auto* r : rows) r->repaint();
    overlay.repaint();
}

bool LanesComponent::hasSelection() const
{
    return sel.riffId == st.selRiff && sel.layer >= 0 && sel.layer < st.riff().numLayers() && sel.range();
}

void LanesComponent::select (int layer, double from, double to)
{
    sel = { st.selRiff, layer, juce::jmin (from, to), juce::jmax (from, to) };
    for (auto* r : rows) r->repaint();
    if (onSelection) onSelection();
}

juce::String LanesComponent::beatText (const Riff& r, double beat)
{
    const int bpb = juce::jmax (1, r.beatsPerBar);
    const int bar = (int) std::floor (beat / bpb + 1.0e-9);
    const double inBar = beat - bar * bpb;
    const bool whole = std::abs (inBar - std::round (inBar)) < 1.0e-6;
    return "bar " + juce::String (bar + 1) + ", beat " + (whole ? juce::String ((int) std::round (inBar) + 1) : juce::String (inBar + 1.0, 2));
}

bool LanesComponent::edit (Edit what, float db)
{
    if (what == Edit::selectNone) { select (-1, 0, 0); return true; }
    auto& r = st.riff();
    if (sel.riffId != st.selRiff || sel.layer < 0 || sel.layer >= r.numLayers()) return false;
    if (what != Edit::paste && ! sel.range()) return false;
    const int layer = sel.layer;
    const auto takeId = r.takes[(size_t) layer];
    const auto it = st.project.takes.find (takeId);
    const bool has = takeId.isNotEmpty() && it != st.project.takes.end() && it->second.audio != nullptr;
    const Take none;
    const Take& take = has ? it->second : none;
    const double sr = has ? take.sampleRate : (st.editClip.audio != nullptr ? st.editClip.sampleRate : 48000.0);
    const double perBeat = st.project.riffSeconds (r) * sr / juce::jmax (1, r.bars * r.beatsPerBar);
    const auto from = (juce::int64) std::llround (sel.from * perBeat), to = (juce::int64) std::llround (sel.to * perBeat);
    const auto riffLen = (juce::int64) std::llround (st.project.riffSeconds (r) * sr);
    const auto name = r.layerName (layer);
    const auto where = beatText (r, sel.from) + (sel.range() ? " to " + beatText (r, sel.to) : juce::String());
    if (what == Edit::copy || what == Edit::cut)
    {
        if (! has) { st.say (name + " has nothing recorded to " + (what == Edit::cut ? "cut" : "copy")); return true; }
        st.editClip = LayerEdit::copy (take, from, to);
        st.editClipLabel = name + ", " + where;
        if (what == Edit::copy) { st.toast ("Copied " + st.editClipLabel + " - click where it goes and press Ctrl+V (or right-click: Paste)", {}, {}); return true; }
    }
    if (what == Edit::paste && (st.editClip.audio == nullptr || st.editClip.audio->getNumSamples() == 0))
    {
        st.say ("Nothing to paste: select part of a layer and copy or cut it first");
        return true;
    }
    if (! has && what != Edit::paste) { st.say (name + " has nothing recorded yet"); return true; }
    Take out;
    juce::String did;
    switch (what)
    {
        case Edit::cut:     out = LayerEdit::silence (take, from, to); did = "Cut " + where + " of " + name; break;
        case Edit::silence: out = LayerEdit::silence (take, from, to); did = "Silenced " + where + " of " + name; break;
        case Edit::gain:    out = LayerEdit::gain (take, from, to, db); did = (db > 0 ? "+" : "") + juce::String (db, 0) + " dB on " + where + " of " + name; break;
        case Edit::fadeIn:  out = LayerEdit::fade (take, from, to, true); did = "Faded in " + name + ", " + where; break;
        case Edit::fadeOut: out = LayerEdit::fade (take, from, to, false); did = "Faded out " + name + ", " + where; break;
        case Edit::paste:
        {
            const int ms = (int) st.props.getUserSettings()->getIntValue ("editCrossfadeMs", 10);
            juce::String err;
            if (! LayerEdit::paste (take, st.editClip, from, (int) std::lround (sr * ms / 1000.0), riffLen, out, err)) { st.say ("Couldn't paste: " + err); return true; }
            did = "Pasted " + st.editClipLabel + " into " + name + " at " + beatText (r, sel.from);
            // (the pasted part is the selection now, so it can be moved on or changed straight away)
            const double clipBeats = (double) st.editClip.audio->getNumSamples() / perBeat;
            sel.to = juce::jmin ((double) (r.bars * r.beatsPerBar), sel.from + clipBeats);
            break;
        }
        case Edit::copy: case Edit::selectNone: break;
    }
    const auto id = newId();
    st.project.takes[id] = out;
    r.takes[(size_t) layer] = id;
    st.history.name (did);
    st.changed (R_EDITOR | R_RIFFS);
    st.sayWithUndo (did);
    return true;
}

void LanesComponent::setIcon (const juce::String& riffId, int layer, const juce::String& icon, bool everyRiff)
{
    auto* r = st.project.findRiff (riffId);
    if (r == nullptr || layer >= r->numLayers()) return;
    const auto name = r->layerName (layer);
    r->mix[(size_t) layer].icon = icon;
    if (everyRiff)
        for (auto& x : st.project.riffs)
            for (int i = 0; i < x.numLayers(); ++i)
                if (x.names[(size_t) i] == name) x.mix[(size_t) i].icon = icon;
    st.changed (R_EDITOR, false);
}

namespace
{
// The BOUNCE window's list: a tick for each layer with a recording, and whether to mute them afterwards
struct BounceList : juce::Component
{
    BounceList (const Riff& r, int first)
    {
        for (int i = 0; i < r.numLayers(); ++i)
        {
            if (r.takes[(size_t) i].isEmpty()) continue;
            const auto& m = r.mix[(size_t) i];
            auto* b = boxes.add (new juce::ToggleButton (juce::String (i + 1) + "  " + r.names[(size_t) i] + (m.mute ? "  (muted)" : "")));
            b->setToggleState (i == first || (first < 0 && ! m.mute), juce::dontSendNotification);
            b->setColour (juce::ToggleButton::textColourId, Theme::text);
            addAndMakeVisible (b);
            layers.push_back (i);
        }
        muteAfter.setToggleState (true, juce::dontSendNotification);
        muteAfter.setColour (juce::ToggleButton::textColourId, Theme::text);
        muteAfter.setTooltip ("So the riff sounds the same: the bounced layer plays them instead. They're kept, to unmute or bounce again.");
        addAndMakeVisible (muteAfter);
        setSize (420, juce::jmin (8, boxes.size()) * 26 + 40);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        muteAfter.setBounds (r.removeFromBottom (30));
        r.removeFromBottom (6);
        for (auto* b : boxes) b->setBounds (r.removeFromTop (26));
    }
    std::vector<int> chosen() const
    {
        std::vector<int> out;
        for (int k = 0; k < boxes.size(); ++k) if (boxes[k]->getToggleState()) out.push_back (layers[(size_t) k]);
        return out;
    }
    juce::OwnedArray<juce::ToggleButton> boxes;
    std::vector<int> layers;
    juce::ToggleButton muteAfter { "Mute the layers bounced" };
};
}

void LanesComponent::bounce (int layer)
{
    const auto& riff = st.riff();
    if (riff.numLayers() >= kMaxLayers) { st.say (riff.name + " already has " + juce::String (kMaxLayers) + " layers"); return; }
    auto* list = new BounceList (riff, layer);
    bounceList.reset (list);
    auto* aw = new juce::AlertWindow ("Bounce layers",
        "Mixes the layers you tick into one new layer in " + riff.name + ", as they sound now: their volume, pan, volume envelope and FX. "
        "LAYER FX, RIFF GAIN and FX4ALL still play on top.", juce::MessageBoxIconType::NoIcon, this);
    aw->addCustomComponent (list);
    aw->addButton ("Bounce", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, list, riffId = riff.id] (int result)
    {
        const auto chosen = list->chosen();
        const bool mute = list->muteAfter.getToggleState();
        bounceList.reset();
        if (result != 1) return;
        if (chosen.empty()) { st.say ("Tick at least one layer to bounce"); return; }
        Take t; juce::String err;
        if (! bounceLayers (st.project, riffId, chosen, t, err)) { st.say ("Couldn't bounce: " + err); return; }
        auto* r = st.project.findRiff (riffId);
        if (r == nullptr) return;
        const int at = Project::addLayer (*r, "Bounce");
        if (at < 0) { st.say (r->name + " already has " + juce::String (kMaxLayers) + " layers"); return; }
        // a name of its own in this riff: Bounce, Bounce 2...
        for (int n = 2; std::count (r->names.begin(), r->names.end(), r->names[(size_t) at]) > 1; ++n) r->names[(size_t) at] = "Bounce " + juce::String (n);
        const auto id = newId();
        st.project.takes[id] = t;
        r->takes[(size_t) at] = id;
        auto& m = r->mix[(size_t) at];
        m.volume = 1.0f; m.pan = 0.0f;   // (the volumes and pans are in it already)
        if (mute) for (int i : chosen) { r->mix[(size_t) i].mute = true; r->mix[(size_t) i].solo = false; }
        juce::StringArray names;
        for (int i : chosen) names.add (r->names[(size_t) i]);
        const auto what = "Bounced " + names.joinIntoString (", ") + " to " + r->names[(size_t) at];
        st.history.name (what);
        st.changed (R_EDITOR | R_RIFFS);
        st.sayWithUndo (what + (mute ? " (they're muted)" : ""));
    }), true);
}

void LanesComponent::chooseAudioFor (int layer)
{
    chooser = std::make_unique<juce::FileChooser> ("Import audio into " + st.riff().layerName (layer) + ": a recording or a REX loop",
                                                   Folders::projects (st.props.getUserSettings()), AudioImport::wildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [sp = juce::Component::SafePointer<LanesComponent> (this), layer] (const juce::FileChooser& fc)
        {
            if (sp != nullptr && fc.getResult().existsAsFile()) sp->importAudio (fc.getResult(), layer);
        });
}

void LanesComponent::importAudio (const juce::File& f, int layer)
{
    const auto& riff = st.riff();
    const auto riffId = riff.id;
    const double bpm = riff.bpm, seconds = st.project.riffSeconds (riff);
    st.say ("Importing " + f.getFileName() + "...");
    juce::Thread::launch ([sp = juce::Component::SafePointer<LanesComponent> (this), f, layer, riffId, bpm, seconds]
    {
        juce::String err;
        std::shared_ptr<AudioImport::Audio> a (AudioImport::read (f, bpm, seconds, err).release());
        juce::MessageManager::callAsync ([sp, f, layer, riffId, a, err, seconds]
        {
            if (sp == nullptr) return;
            auto& st = sp->st;
            if (a == nullptr) { st.toast (err, {}, {}); return; }
            auto* r = st.project.findRiff (riffId);
            if (r == nullptr) return;
            // which layer: the one asked for, else the first empty one, else a new one
            int at = layer;
            if (at < 0 || at >= r->numLayers())
            {
                at = (int) (std::find (r->takes.begin(), r->takes.end(), juce::String()) - r->takes.begin());
                if (at >= r->numLayers()) at = Project::addLayer (*r, f.getFileNameWithoutExtension());
                if (at < 0) { st.toast (r->name + " already has " + juce::String (kMaxLayers) + " layers", {}, {}); return; }
            }
            Take t;
            t.sampleRate = a->sampleRate;
            t.audio = std::make_shared<const juce::AudioBuffer<float>> (a->audio);
            const auto id = newId();
            st.project.takes[id] = std::move (t);
            r->takes[(size_t) at] = id;
            st.history.name ("Import " + f.getFileName());
            st.changed (R_EDITOR | R_RIFFS);
            juce::String what = "Imported " + f.getFileName() + " into " + r->layerName (at);
            if (a->loopBpm > 0)
                what << juce::String (juce::CharPointer_UTF8 (" â ")) << "a REX loop at " << juce::String (a->loopBpm, 2)
                     << " BPM, playing at " << Project::bpmText (r->bpm) << " BPM";
            else if (a->audio.getNumSamples() < (int) (seconds * a->sampleRate) - 1)
                what << " (shorter than the riff)";
            st.sayWithUndo (what);
        });
    });
}

void LanesComponent::openComp (int layer)
{
    const int row = layer + virtualRows;   // (drums and bass when they're on, then the layers)
    if (layer < 0 || row >= rows.size() || st.riff().takes[(size_t) layer].isEmpty()) return;
    if (CompEditor::candidateCount (st, st.selRiff, layer) < 2)
    {
        st.toast (st.riff().layerName (layer) + " has one take: record more with TAKES: LOOP, then COMP picks the best bars", {}, {});
        return;
    }
    juce::CallOutBox::launchAsynchronously (std::make_unique<CompEditor> (st, st.selRiff, layer), rows[row]->getScreenBounds(), nullptr);
}

void LanesComponent::Overlay::paint (juce::Graphics& g)
{
    if (progress < 0) return;
    const auto body = owner.virtualBody (getLocalBounds().withTrimmedLeft (owner.headW));
    const float x = (float) body.getX() + (float) progress * (float) body.getWidth();
    if (x < (float) owner.headW - 1.0f || x > (float) getWidth() + 1.0f) return;   // (zoomed: off to one side)
    const auto c = rec ? Theme::rec : Theme::accent;
    if (Theme::soft())
    {
        g.setColour (c); g.fillRect (x - 1, 0.0f, 2.0f, (float) getHeight() - 46.0f);   // down to the last lane, not past the add button
        g.fillEllipse (x - 4.5f, 0.0f, 9.0f, 9.0f);
        return;
    }
    g.setColour (c.withAlpha (0.25f)); g.fillRect (x - 3, 0.0f, 6.0f, (float) getHeight());
    g.setColour (c); g.fillRect (x - 1, 0.0f, 2.0f, (float) getHeight());
}

LanesComponent::LanesComponent (AppState& s, bool ed) : editor (ed), headW (ed ? 236 : mainHeadW), st (s)
{
    addAndMakeVisible (addLayerBtn);
    addLayerBtn.setTooltip ("Add another layer (up to 16)");
    addLayerBtn.onClick = [this] { st.addLayer(); };
    riffFxBtn.setButtonText ("LAYER FX");
    riffFxBtn.onClick = [this] { FxStripEditor::open (st, FxStripEditor::Kind::riff, st.selRiff, -1, riffFxBtn); };
    riffFxBtn.getProperties().set ("onColour", (juce::int64) Theme::layerFx.getARGB());   // beta 3: its own colour (cyan)
    addAndMakeVisible (riffFxBtn);
    // The drum and bass lanes are there only while the Virtual Drummer or Bassist is on in the riff; these switch them on
    addDrumsBtn.setTooltip ("Switch the Virtual Drummer on in this riff: its lane comes back");
    addDrumsBtn.onClick = [this] { if (st.switchOn) st.switchOn ("drums"); };
    addBassBtn.setTooltip ("Switch the Virtual Bassist on in this riff: it writes a bass line to your layers and its lane comes back");
    addBassBtn.onClick = [this] { if (st.switchOn) st.switchOn ("bass"); };
    addChildComponent (addDrumsBtn);
    addChildComponent (addBassBtn);
    if (editor) { addLayerBtn.setVisible (false); riffFxBtn.setVisible (false); }   // (the editor has its own)
    overlay.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (overlay);
    overlay.setAlwaysOnTop (true);
}

const std::vector<std::pair<float, float>>& LanesComponent::peaksFor (const juce::String& takeId)
{
    auto it = peakCache.find (takeId);
    if (it != peakCache.end()) return it->second;
    auto& v = peakCache[takeId];
    auto t = st.project.takes.find (takeId);
    if (t == st.project.takes.end()) return v;
    const auto& b = *t->second.audio;
    const int n = b.getNumSamples();
    const float* L = b.getReadPointer (0);
    const float* R = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);
    v.reserve ((size_t) (n / kPeakBin + 1));
    for (int i = 0; i < n; i += kPeakBin)
    {
        float mn = 0, mx = 0;
        for (int k = i; k < juce::jmin (n, i + kPeakBin); ++k) { const float x = (L[k] + R[k]) * 0.5f; mn = juce::jmin (mn, x); mx = juce::jmax (mx, x); }
        v.push_back ({ mn, mx });
    }
    return v;
}

void LanesComponent::rebuild()
{
    // drop peaks for takes that no longer exist
    for (auto it = peakCache.begin(); it != peakCache.end();)
        it = st.project.takes.count (it->first) ? std::next (it) : peakCache.erase (it);
    rows.clear();
    const auto& r = st.riff();
    if (sel.riffId != st.selRiff || sel.layer >= r.numLayers()) sel = {};   // (another riff, or the layer's gone)
    if (r.drums.enabled && ! editor) addAndMakeVisible (rows.add (new DrumRow (st)));
    if (r.bass.enabled && ! editor) addAndMakeVisible (rows.add (new BassRow (st)));
    virtualRows = rows.size();
    addDrumsBtn.setVisible (! r.drums.enabled && ! editor);
    addBassBtn.setVisible (! r.bass.enabled && ! editor);
    for (int i = 0; i < r.numLayers(); ++i) addAndMakeVisible (rows.add (new TrackRow (st, *this, i)));
    for (auto* c : rows) if (auto* rb = dynamic_cast<RowBase*> (c)) rb->lanes = this;
    if (editor) viewFrom = juce::jlimit (0.0, juce::jmax (0.0, totalBeats() - (viewBeats > 0 ? viewBeats : totalBeats())), viewFrom);
    addLayerBtn.setEnabled (r.numLayers() < kMaxLayers);
    FxStripEditor::styleButton (riffFxBtn, st.riff().fx, "LAYER FX");
    riffFxBtn.repaint();
    overlay.toFront (false);
    resized();
}

void LanesComponent::setPlayhead (double progress, bool recording)
{
    if (std::abs (progress - overlay.progress) < 1e-4 && recording == overlay.rec) return;
    overlay.progress = progress; overlay.rec = recording;
    overlay.repaint();
}

void LanesComponent::paint (juce::Graphics& g)
{
    if (st.riff().numLayers() > 0) return;
    g.setColour (Theme::muted);
    g.setFont (Skin::font (13.0f));
    if (editor) { g.drawText ("No layers in this riff yet.", getLocalBounds().reduced (16), juce::Justification::centredLeft, true); return; }
    int x = riffFxBtn.getRight();   // (after the last button)
    for (auto* b : { &addDrumsBtn, &addBassBtn }) if (b->isVisible()) x = b->getRight();
    g.drawText ("No layers yet: press Record (R) and your first take makes one, or add a layer and name it first.",
                addLayerBtn.getBounds().withX (x + 14).withRight (getWidth() - 12), juce::Justification::centredLeft, true);
}

void LanesComponent::resized()
{
    int y = 0;
    for (auto* r : rows) { r->setBounds (0, y, getWidth(), laneH()); y += laneH(); }
    addLayerBtn.setBounds (12, y + 10, 140, 26);
    riffFxBtn.setBounds (addLayerBtn.getRight() + 10, y + 10, 104, 26);
    int x = riffFxBtn.getRight() + 10;
    for (auto* b : { &addDrumsBtn, &addBassBtn })
        if (b->isVisible()) { b->setBounds (x, y + 10, 118, 26); x = b->getRight() + 10; }
    overlay.setBounds (getLocalBounds());
}
