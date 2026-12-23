// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AmpForge.h"
#include "Widgets.h"
#include "ToneLibrary.h"

// ---------------------------------------------------------------- gear menus (beta 4)
// The built-in models and the user's own tones (TONE3000 downloads and files they added) for a pedal,
// an amp or a cab: used by + Add (a new block) and by right-click > Swap for (the block, in its place).
namespace
{
using Actions = std::vector<std::function<void()>>;
int addAction (Actions& a, std::function<void()> f) { a.push_back (std::move (f)); return (int) a.size(); }   // (menu ids start at 1)

void pedalGear (juce::PopupMenu& m, Actions& a, std::function<void (const std::function<void (PedalSettings&)>&)> use, const PedalSettings* now = nullptr)
{
    m.addSectionHeader ("Built-in pedals");
    for (auto& t : pedalTypes())
    {
        const juce::String type = t.id;
        m.addItem (addAction (a, [use, type] { use ([type] (PedalSettings& p) { p.source = "classic"; p.type = type; p.nam = {}; p.namName = {}; }); }),
                   t.label, true, now != nullptr && ! now->isNam() && now->type == type);
    }
    const auto caps = ToneLibrary::get().list ("nam");
    for (int pass = 0; pass < 2; ++pass)   // pedal captures first (TONE3000 says what gear a capture is), then the rest
    {
        bool heading = false;
        for (auto& t : caps)
        {
            if ((t.gear == "pedal") != (pass == 0)) continue;
            if (! heading) { m.addSectionHeader (pass == 0 ? "Your pedal captures" : "Your other captures"); heading = true; }
            const auto id = t.id, name = t.name;
            m.addItem (addAction (a, [use, id, name] { use ([id, name] (PedalSettings& p) { p.source = "nam"; p.nam = id; p.namName = name; p.on = true; }); }),
                       name + (t.arch == "A2" ? "  [NAM2]" : ""), true, now != nullptr && now->isNam() && now->nam == id);
        }
    }
}

void ampGear (juce::PopupMenu& m, Actions& a, std::function<void (const std::function<void (AmpBlock&)>&)> use, const AmpBlock* now = nullptr)
{
    m.addSectionHeader ("Built-in amps");
    for (auto& t : ampModels())
    {
        const juce::String model = t.id;
        m.addItem (addAction (a, [use, model] { use ([model] (AmpBlock& b) { b.source = "classic"; b.model = model; }); }),
                   t.label, true, now != nullptr && now->source == "classic" && now->model == model);
    }
    const auto caps = ToneLibrary::get().list ("nam");
    for (int pass = 0; pass < 2; ++pass)   // amp captures first, then pedal captures
    {
        bool heading = false;
        for (auto& t : caps)
        {
            if ((t.gear != "pedal") != (pass == 0)) continue;
            if (! heading) { m.addSectionHeader (pass == 0 ? "Your amp captures" : "Your pedal captures"); heading = true; }
            const auto id = t.id, name = t.name;
            m.addItem (addAction (a, [use, id, name] { use ([id, name] (AmpBlock& b) { b.source = "nam"; b.nam = id; b.namName = name; b.on = true; }); }),
                       name + (t.arch == "A2" ? "  [NAM2]" : ""), true, now != nullptr && now->source == "nam" && now->nam == id);
        }
    }
}

void cabGear (juce::PopupMenu& m, Actions& a, std::function<void (const std::function<void (CabBlock&)>&)> use, const CabBlock* now = nullptr)
{
    m.addSectionHeader ("Built-in cabs");
    for (auto& t : cabTypes())
    {
        const juce::String type = t.id;
        m.addItem (addAction (a, [use, type] { use ([type] (CabBlock& c) { c.source = "classic"; c.type = type; }); }),
                   t.label, true, now != nullptr && now->source == "classic" && now->type == type);
    }
    bool heading = false;
    for (auto& t : ToneLibrary::get().list ("ir"))
    {
        if (! heading) { m.addSectionHeader ("Your cabs (impulse responses)"); heading = true; }
        const auto id = t.id, name = t.name;
        m.addItem (addAction (a, [use, id, name] { use ([id, name] (CabBlock& c) { c.source = "ir"; c.ir = id; c.irName = name; c.on = true; }); }),
                   name, true, now != nullptr && now->source == "ir" && now->ir == id);
    }
}
}


namespace
{
constexpr float kCardMin = 64, kCardMax = 132, kGap = 10, kMeterW = 14;

juce::Colour pedalColour (const PedalSettings& p)
{
    if (p.isNam()) return juce::Colour (0xff2fb7a8);
    if (p.type == "boost") return juce::Colour (0xffc9ccd2);
    if (p.type == "distortion") return juce::Colour (0xffef7d22);
    if (p.type == "fuzz") return juce::Colour (0xff8e5cd9);
    return juce::Colour (0xff3fbf4f);   // overdrive
}

void knobDot (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour body)
{
    g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillEllipse (c.x - r, c.y - r + 1, r * 2, r * 2);
    g.setColour (body); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (Theme::textOn (body).withAlpha (0.8f));
    g.drawLine (c.x, c.y, c.x + r * 0.55f, c.y - r * 0.65f, juce::jmax (1.0f, r * 0.28f));
}

void screw (juce::Graphics& g, juce::Point<float> c, float r)
{
    g.setColour (juce::Colour (0xff9a9690)); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (juce::Colour (0xff4a4744)); g.drawLine (c.x - r * 0.6f, c.y, c.x + r * 0.6f, c.y, 1.0f);
}

// a grille: cloth with a fine weave
void grille (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour cloth)
{
    g.setColour (cloth); g.fillRoundedRectangle (r, 2);
    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (cloth.brighter (0.25f).withAlpha (0.35f));
    for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 3.5f)
        g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 0.7f);
    g.restoreState();
}
}

ForgeChain::ForgeChain (AppState& s) : st (s)
{
    setRepaintsOnMouseActivity (false);
    setWantsKeyboardFocus (true);
    startTimerHz (30);
}

ForgeChain::~ForgeChain() = default;

RackSettings& ForgeChain::rack() { return st.riff().rack; }

juce::String ForgeChain::kindLabel (const juce::String& k)
{
    static const std::map<juce::String, juce::String> n { { "pedal", "Pedal" }, { "gate", "Noise gate" }, { "comp", "Compressor" }, { "amp", "Amp" },
                                                          { "amp2", "Second amp" }, { "cab", "Cab" }, { "cab2", "Second cab" }, { "chorus", "Chorus" },
                                                          { "delay", "Delay" }, { "reverb", "Reverb" } };
    auto it = n.find (k);
    return it != n.end() ? it->second : k;
}

ForgeChain::Look ForgeChain::lookFor (const RackSettings& R, const juce::String& id)
{
    Look l;
    l.on = R.isOn (id);
    if (RackSettings::isPedal (id))
    {
        const int i = id.getTrailingIntValue();
        if (i < (int) R.pedals.size())
        {
            const auto& P = R.pedals[(size_t) i];
            l.kind = "pedal";
            l.capture = P.isNam();
            l.title = P.isNam() ? (P.namName.isNotEmpty() ? P.namName : juce::String ("Pedal capture")) : pedalLabel (P);
            l.sub = "Pedal " + juce::String (i + 1) + (P.isNam() ? juce::String ("  /  NAM") : juce::String());
            l.colour = pedalColour (P);
        }
        return l;
    }
    if (id == "amp" || id == "amp2")
    {
        const auto& A = id == "amp" ? R.amp : R.amp2;
        l.kind = "amp";
        l.capture = A.source == "nam";
        juce::String model = "Crunch";
        for (auto& m : ampModels()) if (A.model == m.id) model = m.label;
        l.title = l.capture ? (A.namName.isNotEmpty() ? A.namName : juce::String ("NAM capture")) : model;
        l.sub = id == "amp" ? juce::String ("Amp") : juce::String ("Second amp");
        l.colour = l.capture ? juce::Colour (0xff1f8f86) : juce::Colour (0xffb3261e);
        return l;
    }
    if (id == "cab" || id == "cab2")
    {
        const auto& C = id == "cab" ? R.cab : R.cab2;
        l.kind = "cab";
        l.capture = C.source == "ir";
        juce::String label = "4x12 Closed";
        for (auto& c : cabTypes()) if (C.type == c.id) label = c.label;
        l.title = l.capture ? (C.irName.isNotEmpty() ? C.irName : juce::String ("Impulse response")) : label;
        l.sub = id == "cab" ? juce::String ("Cab") : juce::String ("Second cab");
        l.speakers = l.capture ? 4 : C.type == "1x12" ? 1 : C.type == "2x12" ? 2 : 4;
        l.colour = juce::Colour (0xff2b2a2c);
        return l;
    }
    l.fx = id;
    auto typeName = [] (const std::vector<RackFx::Type>& types, const juce::String& t) -> juce::String
    {
        for (auto& x : types) if (t == x.id) return x.name;
        return "Classic";
    };
    if (id == "gate") { l.kind = "rack"; l.title = "Gate"; l.sub = typeName (RackFx::gateTypes(), R.gate.type); l.colour = juce::Colour (0xff3b3f4a); }
    else if (id == "comp") { l.kind = "rack"; l.title = "Compressor"; l.sub = "Squeeze " + juce::String (R.comp.amount, 1); l.colour = juce::Colour (0xff4a3f36); }
    else if (id == "chorus") { l.kind = "fx"; l.title = "Chorus"; l.sub = typeName (RackFx::chorusTypes(), R.chorus.type); l.colour = juce::Colour (0xff36a3d9); }
    else if (id == "delay") { l.kind = "fx"; l.title = "Delay"; l.sub = typeName (RackFx::delayTypes(), R.delay.type); l.colour = juce::Colour (0xffc98a2e); }
    else if (id == "reverb") { l.kind = "fx"; l.title = "Reverb"; l.sub = typeName (RackFx::reverbTypes(), R.reverb.type); l.colour = juce::Colour (0xff4b4fc9); }
    return l;
}

// Our own drawings of each kind of block (no real gear's looks)
void ForgeChain::drawBlock (juce::Graphics& g, juce::Rectangle<float> a, const Look& l)
{
    if (l.kind == "pedal" || l.kind == "fx")
    {
        auto body = a.withSizeKeepingCentre (juce::jmin (a.getWidth() * 0.66f, a.getHeight() * 0.62f), a.getHeight() * 0.96f);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (body.translated (0, 3), 7);
        g.setGradientFill (juce::ColourGradient (l.colour.brighter (0.18f), body.getX(), body.getY(), l.colour.darker (0.35f), body.getRight(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 7);
        g.setColour (juce::Colours::white.withAlpha (0.18f)); g.drawRoundedRectangle (body.reduced (0.5f), 7, 1);
        // three knobs, an LED, a plate with the effect's mark, a footswitch
        const float kr = body.getWidth() * 0.1f;
        for (int k = 0; k < 3; ++k)
            knobDot (g, { body.getX() + body.getWidth() * (0.22f + 0.28f * (float) k), body.getY() + body.getHeight() * (k == 1 ? 0.2f : 0.15f) }, kr, juce::Colour (0xff1c1c1e));
        g.setColour (l.on ? juce::Colour (0xffff3b30) : juce::Colour (0xff4a1512));
        g.fillEllipse (body.getCentreX() - 2.5f, body.getY() + body.getHeight() * 0.32f, 5, 5);
        auto plate = juce::Rectangle<float> (body.getX() + body.getWidth() * 0.14f, body.getY() + body.getHeight() * 0.42f, body.getWidth() * 0.72f, body.getHeight() * 0.22f);
        g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillRoundedRectangle (plate, 3);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        juce::Path mark;
        const float y0 = plate.getCentreY(), x0 = plate.getX() + 5, w = plate.getWidth() - 10, h = plate.getHeight() * 0.32f;
        if (l.capture)   // a capture: a little network of dots
        {
            for (int k = 0; k < 3; ++k) for (int j = 0; j < 2 + (k == 1); ++j)
                g.fillEllipse (x0 + w * (0.15f + 0.35f * (float) k) - 2, y0 - h + (float) j * h * (k == 1 ? 1.0f : 2.0f) - 2, 4, 4);
        }
        else if (l.fx == "delay")   // echoes, smaller each time
            for (int k = 0; k < 4; ++k) { const float rr = h * (1.0f - 0.2f * (float) k); g.fillEllipse (x0 + w * (0.1f + 0.27f * (float) k) - rr / 2, y0 - rr / 2, rr, rr); }
        else if (l.fx == "reverb")  // a wash of arcs
            for (int k = 0; k < 3; ++k) { juce::Path p; p.addCentredArc (x0 + w * 0.15f, y0 + h, h * (1.0f + (float) k * 0.9f), h * (1.0f + (float) k * 0.9f), 0, 0.2f, 1.4f, true); g.strokePath (p, juce::PathStrokeType (1.3f)); }
        else   // a wave: smooth for chorus and boost, squared off the more it drives
        {
            const float sq = l.title == "Fuzz" ? 6.0f : l.title == "Distortion" ? 4.0f : l.title == "Overdrive" ? 2.2f : 1.0f;
            for (int k = 0; k <= 30; ++k)
            {
                const float t = (float) k / 30.0f;
                const float v = std::tanh (sq * std::sin (t * juce::MathConstants<float>::twoPi * (l.fx == "chorus" ? 2.0f : 1.5f))) / std::tanh (sq);
                if (k == 0) mark.startNewSubPath (x0 + w * t, y0 - v * h); else mark.lineTo (x0 + w * t, y0 - v * h);
            }
            g.strokePath (mark, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const float fs = body.getWidth() * 0.26f;
        g.setColour (juce::Colour (0xffb8b6b2)); g.fillEllipse (body.getCentreX() - fs / 2, body.getBottom() - fs - body.getHeight() * 0.08f, fs, fs);
        g.setColour (juce::Colour (0xff6e6b67)); g.drawEllipse (body.getCentreX() - fs / 2, body.getBottom() - fs - body.getHeight() * 0.08f, fs, fs, 1.2f);
        return;
    }
    if (l.kind == "amp")
    {
        auto box = a.withSizeKeepingCentre (a.getWidth() * 0.94f, a.getHeight() * 0.84f);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (box.translated (0, 3), 5);
        g.setColour (juce::Colour (0xff1d1b1b)); g.fillRoundedRectangle (box, 5);   // tolex
        auto panel = box.removeFromTop (box.getHeight() * 0.38f).reduced (5, 5);
        g.setGradientFill (juce::ColourGradient (l.colour.brighter (0.25f), panel.getX(), panel.getY(), l.colour.darker (0.3f), panel.getX(), panel.getBottom(), false));
        g.fillRoundedRectangle (panel, 3);
        for (int k = 0; k < 4; ++k)   // (right of the plate)
            knobDot (g, { panel.getX() + panel.getWidth() * (0.42f + 0.155f * (float) k), panel.getCentreY() + 1 }, juce::jmin (panel.getHeight() * 0.2f, panel.getWidth() * 0.06f), juce::Colour (0xfff1ece0));
        // a plate: RF for the classic models, NAM for a capture
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        auto badge = juce::Rectangle<float> (panel.getX() + 4, panel.getCentreY() - 5, juce::jmin (26.0f, panel.getWidth() * 0.3f), 10);
        g.fillRoundedRectangle (badge, 2);
        g.setColour (juce::Colour (0xfff4efe2));
        g.setFont (Skin::font (8.0f, true));
        g.drawText (l.capture ? "NAM" : "RF", badge, juce::Justification::centred);
        grille (g, box.reduced (6, 5), juce::Colour (0xff3a332b));
        screw (g, { box.getX() + 4, box.getBottom() - 4 }, 1.6f);
        screw (g, { box.getRight() - 4, box.getBottom() - 4 }, 1.6f);
        return;
    }
    if (l.kind == "cab")
    {
        auto box = a.withSizeKeepingCentre (juce::jmin (a.getWidth() * 0.86f, a.getHeight() * 1.0f), a.getHeight() * 0.9f);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (box.translated (0, 3), 5);
        g.setColour (juce::Colour (0xff1d1b1b)); g.fillRoundedRectangle (box, 5);
        auto front = box.reduced (5);
        grille (g, front, juce::Colour (0xff2d2b2a));
        const int cols = l.speakers >= 2 ? 2 : 1, rows = l.speakers >= 4 ? 2 : 1;
        const float cw = front.getWidth() / (float) cols, ch = front.getHeight() / (float) rows;
        const float rad = juce::jmin (cw, ch) * 0.38f;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
            {
                const auto ctr = juce::Point<float> (front.getX() + cw * ((float) c + 0.5f), front.getY() + ch * ((float) r + 0.5f));
                g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (ctr.x - rad, ctr.y - rad, rad * 2, rad * 2);
                g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawEllipse (ctr.x - rad, ctr.y - rad, rad * 2, rad * 2, 1.0f);
                g.drawEllipse (ctr.x - rad * 0.35f, ctr.y - rad * 0.35f, rad * 0.7f, rad * 0.7f, 1.0f);
            }
        if (l.capture)   // an IR: its impulse, on a tag
        {
            auto tag = juce::Rectangle<float> (box.getRight() - 30, box.getY() - 4, 30, 14);
            g.setColour (juce::Colour (0xff1f8f86)); g.fillRoundedRectangle (tag, 3);
            juce::Path p; p.startNewSubPath (tag.getX() + 3, tag.getCentreY());
            for (int k = 0; k <= 12; ++k) p.lineTo (tag.getX() + 3 + (float) k * 2, tag.getCentreY() - std::sin ((float) k * 1.7f) * 5.0f * std::exp (-(float) k * 0.25f));
            g.setColour (juce::Colours::white); g.strokePath (p, juce::PathStrokeType (1.1f));
        }
        return;
    }
    // gate / compressor: a rack unit
    auto unit = a.withSizeKeepingCentre (a.getWidth() * 0.96f, a.getHeight() * 0.42f);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (unit.translated (0, 3), 3);
    g.setGradientFill (juce::ColourGradient (l.colour.brighter (0.2f), unit.getX(), unit.getY(), l.colour.darker (0.3f), unit.getX(), unit.getBottom(), false));
    g.fillRoundedRectangle (unit, 3);
    screw (g, { unit.getX() + 5, unit.getY() + 5 }, 1.8f); screw (g, { unit.getX() + 5, unit.getBottom() - 5 }, 1.8f);
    screw (g, { unit.getRight() - 5, unit.getY() + 5 }, 1.8f); screw (g, { unit.getRight() - 5, unit.getBottom() - 5 }, 1.8f);
    auto face = unit.reduced (14, 6);
    if (l.fx == "comp")   // a gain-reduction meter
    {
        auto meter = face.removeFromLeft (face.getWidth() * 0.5f).reduced (2);
        g.setColour (juce::Colour (0xfff1e7b8)); g.fillRoundedRectangle (meter, 2);
        g.setColour (juce::Colour (0xff222222));
        g.drawLine (meter.getCentreX(), meter.getBottom() - 2, meter.getX() + meter.getWidth() * 0.3f, meter.getY() + 3, 1.2f);
    }
    else   // threshold LEDs
        for (int k = 0; k < 5; ++k)
        {
            g.setColour (l.on && k < 3 ? juce::Colour (0xff57e36c) : juce::Colour (0xff1c3320));
            g.fillEllipse (face.getX() + (float) k * 7, face.getCentreY() - 2.5f, 5, 5);
        }
    knobDot (g, { face.getRight() - face.getHeight() * 0.5f, face.getCentreY() }, face.getHeight() * 0.38f, juce::Colour (0xffd9d4c8));
}

void ForgeChain::layoutCards()
{
    ids = rack().chain();
    auto r = getLocalBounds().toFloat().reduced (8, 6);
    inMeter = r.removeFromLeft (kMeterW + 20);
    outMeter = r.removeFromRight (kMeterW + 20);
    lane = r.reduced (6, 0);
    const int n = ids.size();
    const float plusW = 54;   // (the add card: just its +)
    // cards grow with the room (a full screen gets big cards), keeping their shape
    const float cardMax = juce::jmax (kCardMax, (lane.getHeight() - 14) * 0.62f);
    const float w = juce::jlimit (kCardMin, cardMax, (lane.getWidth() - plusW - kGap * (float) n) / (float) juce::jmax (1, n));
    contentWidth = w * (float) n + kGap * (float) n + plusW;
    scroll = juce::jlimit (0.0f, juce::jmax (0.0f, contentWidth - lane.getWidth()), scroll);
    const float x0 = lane.getX() + juce::jmax (0.0f, (lane.getWidth() - contentWidth) / 2) - scroll;
    cards.clear();
    for (int i = 0; i < ids.size(); ++i) cards.push_back ({ x0 + (w + kGap) * (float) i, lane.getY() + 14, w, lane.getHeight() - 14 });
    plus = { x0 + (w + kGap) * (float) ids.size(), lane.getY() + 14, plusW, lane.getHeight() - 14 };
}

void ForgeChain::resized() { layoutCards(); }

juce::Rectangle<float> ForgeChain::powerButton (int i) const { return { cards[(size_t) i].getX() + 6, cards[(size_t) i].getY() + 6, 16, 16 }; }
juce::Rectangle<float> ForgeChain::removeButton (int i) const { return { cards[(size_t) i].getRight() - 22, cards[(size_t) i].getY() + 6, 16, 16 }; }

int ForgeChain::cardAt (juce::Point<float> p) const
{
    for (int i = 0; i < (int) cards.size(); ++i) if (cards[(size_t) i].contains (p)) return i;
    return -1;
}

void ForgeChain::paint (juce::Graphics& g)
{
    layoutCards();
    const auto& R = rack();
    // the meters
    auto meter = [&] (juce::Rectangle<float> area, float level, const char* label)
    {
        auto bar = area.withSizeKeepingCentre (kMeterW, area.getHeight() - 30).withY (area.getY() + 14);
        g.setColour (Theme::modern() ? Theme::meterBg : juce::Colour (0xff0a0b0d)); g.fillRoundedRectangle (bar, 3);
        const int segs = 18;
        const float sh = (bar.getHeight() - 4) / (float) segs;
        for (int s = 0; s < segs; ++s)
        {
            const float frac = (float) (s + 1) / (float) segs;
            const auto c = frac > 0.9f ? juce::Colour (0xffff3b30) : frac > 0.72f ? juce::Colour (0xfff5c518) : juce::Colour (0xff57e36c);
            auto seg = juce::Rectangle<float> (bar.getX() + 2, bar.getBottom() - 2 - sh * (float) (s + 1), bar.getWidth() - 4, sh - 1.5f);
            g.setColour (level >= frac - 0.5f / (float) segs ? c : c.withAlpha (0.12f));
            g.fillRoundedRectangle (seg, 1);
        }
        g.setColour (Theme::muted);
        g.setFont (Skin::caption (10.0f, 0.1f));
        g.drawText (label, area.withY (area.getBottom() - 14).withHeight (14), juce::Justification::centred);
    };
    meter (inMeter, inLevel, "IN");
    meter (outMeter, outLevel, "OUT");

    g.saveState();
    g.reduceClipRegion (lane.toNearestInt().expanded (0, 4));
    // the cable through the chain, from the input to the output
    const float cy = cards.empty() ? plus.getCentreY() : cards.front().getY() + (cards.front().getHeight() - 34) * 0.5f;
    g.setColour (Theme::muted.withAlpha (0.55f));
    g.fillRect (juce::Rectangle<float> (lane.getX(), cy - 1.5f, lane.getWidth(), 3.0f));
    // where the guitar turns stereo
    for (int i = 0; i < ids.size(); ++i)
        if (RackSettings::isStereo (ids[i]))
        {
            const float x = cards[(size_t) i].getX() - kGap / 2;
            g.setColour (Theme::accent.withAlpha (0.5f));
            for (float y = lane.getY() + 12; y < lane.getBottom(); y += 6) g.fillRect (x - 0.5f, y, 1.0f, 3.0f);
            g.setFont (Skin::caption (9.5f, 0.14f));
            g.drawText (Theme::label ("STEREO"), juce::Rectangle<float> (x + 4, lane.getY(), 60, 12), juce::Justification::centredLeft);
            g.setColour (Theme::muted.withAlpha (0.55f));
            g.fillRect (juce::Rectangle<float> (x, cy - 4.5f, juce::jmax (0.0f, lane.getRight() - x), 2.0f));   // two cables from here
            break;
        }

    // the cards
    for (int i = 0; i < ids.size(); ++i)
    {
        auto c = cards[(size_t) i];
        if (dragging && i == pressed) continue;   // drawn last, following the mouse
        const auto look = lookFor (R, ids[i]);
        const bool sel = ids[i] == selected;
        g.setColour (Theme::panel2.withAlpha (i == hover ? 0.95f : 0.75f)); g.fillRoundedRectangle (c, 10);
        g.setColour (sel ? Theme::accent : Theme::line2); g.drawRoundedRectangle (c.reduced (0.5f), 10, sel ? 2.0f : 1.0f);
        auto art = c.reduced (12, 26).withTrimmedBottom (8);
        {
            juce::Graphics::ScopedSaveState ss (g);
            if (! look.on) g.setOpacity (0.35f);
            drawBlock (g, art, look);
        }
        g.setColour (look.on ? Theme::text : Theme::muted);
        g.setFont (Skin::font (12.0f, true));
        g.drawText (look.title, c.withTrimmedTop (c.getHeight() - 34).withHeight (16).reduced (6, 0), juce::Justification::centred, true);
        g.setColour (Theme::muted);
        g.setFont (Skin::font (10.5f));
        g.drawText (look.on ? look.sub : look.sub + "  /  off", c.withTrimmedTop (c.getHeight() - 18).withHeight (14).reduced (6, 0), juce::Justification::centred, true);
        // power and remove
        auto pw = powerButton (i);
        g.setColour (look.on ? Theme::ok : Theme::muted.withAlpha (0.5f));
        juce::Path pwr; pwr.addCentredArc (pw.getCentreX(), pw.getCentreY() + 1, 5.5f, 5.5f, 0, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
        g.strokePath (pwr, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (pw.getCentreX(), pw.getY() + 1, pw.getCentreX(), pw.getCentreY() + 1, 1.8f);
        if (i == hover || sel)
        {
            auto rm = removeButton (i);
            g.setColour (Theme::muted);
            g.drawLine (rm.getX() + 4, rm.getY() + 4, rm.getRight() - 4, rm.getBottom() - 4, 1.6f);
            g.drawLine (rm.getRight() - 4, rm.getY() + 4, rm.getX() + 4, rm.getBottom() - 4, 1.6f);
        }
    }
    // + : add a block
    {
        const bool full = R.addable().isEmpty();
        g.setColour (Theme::panel2.withAlpha (hover == 1000 ? 0.7f : 0.35f)); g.fillRoundedRectangle (plus, 10);
        juce::Path dash; dash.addRoundedRectangle (plus.reduced (1), 10);
        juce::PathStrokeType stroke (1.3f); const float lens[] = { 6, 5 };
        stroke.createDashedStroke (dash, dash, lens, 2);
        g.setColour (Theme::line2.withAlpha (full ? 0.4f : 1.0f)); g.fillPath (dash);
        const auto c = juce::Point<float> (plus.getCentreX(), cy);
        g.setColour (Theme::modern() ? Theme::bg : juce::Colour (0xff23252e)); g.fillEllipse (c.x - 16, c.y - 16, 32, 32);
        g.setColour (full ? Theme::muted.withAlpha (0.4f) : Theme::text);
        g.drawEllipse (c.x - 16, c.y - 16, 32, 32, 1.6f);
        g.drawLine (c.x - 8, c.y, c.x + 8, c.y, 1.8f); g.drawLine (c.x, c.y - 8, c.x, c.y + 8, 1.8f);
        g.setColour (Theme::muted);
        g.setFont (Skin::font (11.0f));
        g.drawText (full ? "Full" : "Add", plus.withTrimmedTop (plus.getHeight() - 34).withHeight (16), juce::Justification::centred);
    }
    // the card being dragged, and where it would go
    if (dragging && pressed >= 0 && pressed < ids.size())
    {
        int to = 0;
        for (int i = 0; i < ids.size(); ++i) if (cards[(size_t) i].getCentreX() < dragAt.x) to = i + 1;
        if (! dropToRemove)
        {
            const float x = to < (int) cards.size() ? cards[(size_t) to].getX() - kGap / 2 : cards.back().getRight() + kGap / 2;
            g.setColour (Theme::accent); g.fillRoundedRectangle (x - 2, lane.getY() + 14, 4, lane.getHeight() - 14, 2);
        }
        auto c = cards[(size_t) pressed].withCentre (dragAt);
        const auto look = lookFor (R, ids[pressed]);
        g.setColour (Theme::panel2.withAlpha (0.9f)); g.fillRoundedRectangle (c, 10);
        g.setColour (dropToRemove ? Theme::rec : Theme::accent); g.drawRoundedRectangle (c, 10, 2);
        drawBlock (g, c.reduced (12, 26).withTrimmedBottom (8), look);
        g.setColour (dropToRemove ? Theme::rec : Theme::text);
        g.setFont (Skin::font (11.5f, true));
        g.drawText (dropToRemove ? "Let go to take it out" : look.title, c.withTrimmedTop (c.getHeight() - 30), juce::Justification::centred, true);
    }
    g.restoreState();
    // more to the left or right
    g.setColour (Theme::muted);
    if (scroll > 0.5f) g.drawText ("<", lane.withWidth (12), juce::Justification::centred);
    if (scroll < contentWidth - lane.getWidth() - 0.5f) g.drawText (">", lane.withX (lane.getRight() - 12).withWidth (12), juce::Justification::centred);
}

void ForgeChain::timerCallback()
{
    auto toLevel = [] (float peak) { return juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (juce::jmax (peak, 1.0e-5f)) + 60.0f) / 60.0f); };
    const float i = toLevel (st.meterIn), o = toLevel (st.meterOut);
    const float ni = juce::jmax (i, inLevel - 0.03f), no = juce::jmax (o, outLevel - 0.03f);
    if (std::abs (ni - inLevel) > 0.002f || std::abs (no - outLevel) > 0.002f)
    {
        inLevel = ni; outLevel = no;
        repaint (inMeter.toNearestInt().expanded (2));
        repaint (outMeter.toNearestInt().expanded (2));
    }
}

void ForgeChain::mouseMove (const juce::MouseEvent& e)
{
    const int h = plus.contains (e.position) ? 1000 : cardAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 && h < 1000 ? juce::MouseCursor::DraggingHandCursor : h == 1000 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (h >= 0 && h < ids.size())
    {
        const auto look = lookFor (rack(), ids[h]);
        setTooltip (kindLabel (RackSettings::isPedal (ids[h]) ? juce::String ("pedal") : ids[h]) + ": " + look.title
                    + "\nClick for its knobs, drag to move it, drag it down (or ×) to take it out. Right-click to add a block next to it.");
    }
    else setTooltip (h == 1000 ? "Add a block to the chain" : juce::String());
}

void ForgeChain::mouseExit (const juce::MouseEvent&) { if (hover != -1) { hover = -1; repaint(); } }

void ForgeChain::mouseDown (const juce::MouseEvent& e)
{
    layoutCards();
    pressed = -1; dragging = false; dropToRemove = false;
    if (plus.contains (e.position)) { showAddMenu (ids.size(), e.getScreenPosition()); return; }
    const int i = cardAt (e.position);
    if (i < 0) return;
    const auto id = ids[i];
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        auto acts = std::make_shared<Actions>();
        auto sp = juce::Component::SafePointer<ForgeChain> (this);
        const auto where = e.getScreenPosition();
        addSwapMenu (m, id, acts);   // beta 4: pedals, amps and cabs, built-in or your own
        if (m.getNumItems() > 0) m.addSeparator();
        const bool on = rack().isOn (id);
        m.addItem (addAction (*acts, [sp, id] { if (sp) sp->toggle (id); }), on ? "Switch off" : "Switch on");
        m.addItem (addAction (*acts, [sp, id] { if (sp == nullptr) return; const auto n = sp->nameOf (id); sp->rack().removeBlock (id); sp->edited ({}, "Took out " + n); }), "Take it out");
        m.addItem (addAction (*acts, [sp, id] { if (sp) sp->duplicate (id); }), "Duplicate", rack().canDuplicate (id));
        m.addSeparator();
        m.addItem (addAction (*acts, [sp, i, where] { if (sp) sp->showAddMenu (i, where); }), "Add a block before it...");
        m.addItem (addAction (*acts, [sp, i, where] { if (sp) sp->showAddMenu (i + 1, where); }), "Add a block after it...");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                         [acts] (int r) { if (r >= 1 && r <= (int) acts->size()) (*acts)[(size_t) r - 1](); });
        return;
    }
    grabKeyboardFocus();
    if (powerButton (i).contains (e.position)) { toggle (id); return; }
    if ((i == hover || id == selected) && removeButton (i).contains (e.position)) { const auto n = nameOf (id); rack().removeBlock (id); edited ({}, "Took out " + n); return; }
    pressed = i;
    dragFrom = dragAt = e.position;
    selected = id;
    if (onSelect) onSelect (id);
    repaint();
}

void ForgeChain::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed < 0) return;
    if (! dragging && e.position.getDistanceFrom (dragFrom) < 6) return;
    dragging = true;
    dragAt = e.position;
    dropToRemove = e.position.y > (float) getHeight() + 30 || e.position.y < -40;
    // scroll when dragging past the ends
    if (e.position.x < lane.getX() + 20) scroll -= 8;
    if (e.position.x > lane.getRight() - 20) scroll += 8;
    repaint();
}

void ForgeChain::mouseUp (const juce::MouseEvent& e)
{
    if (! dragging || pressed < 0 || pressed >= ids.size()) { pressed = -1; dragging = false; return; }
    const auto id = ids[pressed];
    dragging = false;
    pressed = -1;
    if (dropToRemove) { const auto n = nameOf (id); rack().removeBlock (id); edited ({}, "Took out " + n); return; }
    int to = 0;
    for (int i = 0; i < ids.size(); ++i) if (cards[(size_t) i].getCentreX() < e.position.x) to = i + 1;
    const int from = ids.indexOf (id);
    if (! rack().moveBlock (id, to))
    {
        st.say (RackSettings::isStereo (id) ? "Chorus, delay and reverb stay at the end of the chain: they make the guitar stereo"
                                            : "Chorus, delay and reverb stay at the end of the chain, so " + lookFor (rack(), id).title + " goes before them");
        repaint();
        return;
    }
    edited (rack().chain()[to - (from < to ? 1 : 0)], "Moved " + nameOf (rack().chain()[to - (from < to ? 1 : 0)]));   // (pedals are renumbered as they move)
}

void ForgeChain::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    scroll -= (std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 240.0f;
    repaint();
}

void ForgeChain::showAddMenu (int atIndex, juce::Point<int> where)
{
    // beta 4: pedals, amps and cabs list the user's TONE3000 downloads and own tones too, not only the built-in ones
    const auto can = rack().addable();
    auto acts = std::make_shared<Actions>();
    auto sp = juce::Component::SafePointer<ForgeChain> (this);
    juce::PopupMenu m;
    m.addSectionHeader ("Add to the chain");
    {
        juce::PopupMenu sub;
        pedalGear (sub, *acts, [sp, atIndex] (const std::function<void (PedalSettings&)>& set)
        {
            if (sp == nullptr) return;
            PedalSettings p; set (p);
            const auto id = sp->rack().addBlock ("pedal", atIndex, p);
            if (id.isNotEmpty()) sp->edited (id, "Added " + sp->nameOf (id));
        });
        m.addSubMenu ("Pedal", sub, can.contains ("pedal"));
    }
    m.addSeparator();
    const juce::StringArray kinds { "gate", "comp", "amp", "amp2", "cab", "cab2", "chorus", "delay", "reverb" };
    for (auto& kind : kinds)
    {
        const bool amp = kind == "amp" || kind == "amp2", cab = kind == "cab" || kind == "cab2";
        if (amp || cab)
        {
            juce::PopupMenu sub;
            auto add = [sp, atIndex, kind] (auto set)
            {
                if (sp == nullptr) return;
                auto& R = sp->rack();
                if (kind == "amp2") { R.amp2 = AmpBlock(); R.amp2.model = "clean"; }   // (a fresh amp; its knobs show below)
                if (kind == "cab2") R.cab2 = CabBlock();
                const auto id = R.addBlock (kind, atIndex);
                if (id.isEmpty()) return;
                set (id);
                sp->edited (id, "Added " + sp->nameOf (id));
            };
            if (amp)
                ampGear (sub, *acts, [add, sp] (const std::function<void (AmpBlock&)>& set)
                         { add ([sp, set] (const juce::String& id) { if (sp) set (id == "amp2" ? sp->rack().amp2 : sp->rack().amp); }); });
            else
                cabGear (sub, *acts, [add, sp] (const std::function<void (CabBlock&)>& set)
                         { add ([sp, set] (const juce::String& id) { if (sp) set (id == "cab2" ? sp->rack().cab2 : sp->rack().cab); }); });
            m.addSubMenu (kindLabel (kind), sub, can.contains (kind));
            continue;
        }
        m.addItem (addAction (*acts, [sp, atIndex, kind]
                   {
                       if (sp == nullptr) return;
                       const auto id = sp->rack().addBlock (kind, atIndex);
                       if (id.isNotEmpty()) sp->edited (id, "Added " + sp->nameOf (id));
                   }), kindLabel (kind), can.contains (kind));
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ where.x, where.y, 1, 1 }),
                     [acts] (int r) { if (r >= 1 && r <= (int) acts->size()) (*acts)[(size_t) r - 1](); });
}

// beta 4: right-click > Swap for: another pedal, amp or cab in the block's place (its knobs and switch are kept)
void ForgeChain::addSwapMenu (juce::PopupMenu& m, const juce::String& id, std::shared_ptr<std::vector<std::function<void()>>> acts)
{
    auto sp = juce::Component::SafePointer<ForgeChain> (this);
    juce::PopupMenu sub;
    auto done = [sp] (const juce::String& blockId)
    {
        if (sp == nullptr) return;
        sp->edited (blockId, "Swapped in " + sp->nameOf (blockId));
        if (sp->onSound) sp->onSound();
    };
    auto& R = rack();
    if (RackSettings::isPedal (id))
    {
        const int pi = id.substring (1).getIntValue();
        if (pi < 0 || pi >= (int) R.pedals.size()) return;
        pedalGear (sub, *acts, [sp, pi, id, done] (const std::function<void (PedalSettings&)>& set)
        {
            if (sp == nullptr || pi >= (int) sp->rack().pedals.size()) return;
            set (sp->rack().pedals[(size_t) pi]); done (id);
        }, &R.pedals[(size_t) pi]);
    }
    else if (id == "amp" || id == "amp2")
        ampGear (sub, *acts, [sp, id, done] (const std::function<void (AmpBlock&)>& set)
        {
            if (sp == nullptr) return;
            set (id == "amp2" ? sp->rack().amp2 : sp->rack().amp); done (id);
        }, id == "amp2" ? &R.amp2 : &R.amp);
    else if (id == "cab" || id == "cab2")
        cabGear (sub, *acts, [sp, id, done] (const std::function<void (CabBlock&)>& set)
        {
            if (sp == nullptr) return;
            set (id == "cab2" ? sp->rack().cab2 : sp->rack().cab); done (id);
        }, id == "cab2" ? &R.cab2 : &R.cab);
    else return;
    m.addSubMenu ("Swap for", sub);
}

juce::String ForgeChain::nameOf (const juce::String& id)
{
    if (RackSettings::isPedal (id)) return lookFor (rack(), id).title;
    return kindLabel (id);
}

void ForgeChain::toggle (const juce::String& id)
{
    auto* f = rack().onFlag (id);
    if (f == nullptr) return;
    *f = ! *f;
    st.history.name (nameOf (id) + (*f ? " on" : " off"));
    if (onSound) onSound();
    repaint();
}

void ForgeChain::duplicate (const juce::String& id)
{
    const auto n = nameOf (id);
    const auto copy = rack().duplicateBlock (id);
    if (copy.isEmpty())
    {
        st.say (RackSettings::isPedal (id) ? juce::String ("The chain has eight pedals already") : "There's a second " + kindLabel (id).toLowerCase() + " already");
        return;
    }
    edited (copy, "Duplicated " + n);
}

void ForgeChain::moveBy (const juce::String& id, int step)
{
    const auto c = rack().chain();
    const int from = c.indexOf (id);
    if (from < 0) return;
    const int to = step > 0 ? from + 2 : from - 1;   // (moveBlock: before the block at that place)
    if (to < 0 || to > c.size()) return;
    if (! rack().moveBlock (id, to))
    {
        st.say ("Chorus, delay and reverb stay at the end of the chain");
        return;
    }
    edited (rack().chain()[from + (step > 0 ? 1 : -1)], "Moved " + nameOf (rack().chain()[from + (step > 0 ? 1 : -1)]));
}

bool ForgeChain::keyPressed (const juce::KeyPress& k)
{
    if (selected.isEmpty() || ! rack().chain().contains (selected)) return false;
    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) { const auto n = nameOf (selected); rack().removeBlock (selected); edited ({}, "Took out " + n); return true; }
    if (k == juce::KeyPress::leftKey && ! k.getModifiers().isAnyModifierKeyDown()) { moveBy (selected, -1); return true; }
    if (k == juce::KeyPress::rightKey && ! k.getModifiers().isAnyModifierKeyDown()) { moveBy (selected, 1); return true; }
    if (k == juce::KeyPress::spaceKey) { toggle (selected); return true; }
    if (k.getModifiers().isCommandDown() && juce::CharacterFunctions::toLowerCase (k.getKeyCode()) == 'd') { duplicate (selected); return true; }
    return false;
}

void ForgeChain::edited (const juce::String& select, const juce::String& what)
{
    st.history.name (what);
    const auto chainNow = rack().chain();
    if (select.isNotEmpty()) selected = select;
    if (! chainNow.contains (selected)) selected = chainNow.isEmpty() ? juce::String() : chainNow[0];
    layoutCards();
    repaint();
    if (onEdited) onEdited (what);
    if (onSelect) onSelect (selected);
}
