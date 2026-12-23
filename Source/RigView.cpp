// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "RigView.h"
#include "Widgets.h"
#include "ToneBrowser.h"

namespace
{
constexpr int kStompW = 126, kStompH = 152, kAddW = 78, kBoardH = 172, kAmpH = 160, kFxH = 72, kLabelH = 18, kRowGap = 10;

void screwAt (juce::Graphics& g, float x, float y, float r = 2.2f)
{
    g.setColour (juce::Colour (0xff9a9690)); g.fillEllipse (x - r, y - r, r * 2, r * 2);
    g.setColour (juce::Colour (0xff4a4744)); g.drawLine (x - r * 0.6f, y, x + r * 0.6f, y, 1.0f);
}

void weave (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour cloth)
{
    g.setColour (cloth); g.fillRoundedRectangle (r, 4);
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (cloth.brighter (0.3f).withAlpha (0.3f));
    for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 4.0f) g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 0.8f);
}

void speaker (juce::Graphics& g, juce::Point<float> c, float rad)
{
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
    g.setColour (juce::Colour (0xff2c2a28)); g.fillEllipse (c.x - rad * 0.92f, c.y - rad * 0.92f, rad * 1.84f, rad * 1.84f);
    g.setColour (juce::Colour (0xff141312)); g.fillEllipse (c.x - rad * 0.36f, c.y - rad * 0.36f, rad * 0.72f, rad * 0.72f);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawEllipse (c.x - rad * 0.65f, c.y - rad * 0.65f, rad * 1.3f, rad * 1.3f, 1.0f);
}

// The flat themes (everything but the OG theme) draw the rig like AMP FORGE's cards: the theme's
// own panel colour, see-through so glass and frosted panels show through, with thin lines.
bool flat() { return Theme::modern(); }
juce::Colour card (float a = 0.75f) { return Theme::panel2.withAlpha (a); }

void flatWeave (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (Theme::bg.withAlpha (0.45f)); g.fillRoundedRectangle (r, corner);
    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (Theme::text.withAlpha (0.05f));
    for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 5.0f) g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 0.8f);
    g.setColour (Theme::line); g.drawRoundedRectangle (r.reduced (0.5f), corner, 1);
}

void flatSpeaker (juce::Graphics& g, juce::Point<float> c, float rad)
{
    g.setColour (Theme::panel2.withAlpha (0.55f)); g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
    g.setColour (Theme::muted.withAlpha (0.45f)); g.drawEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2, 1.2f);
    g.setColour (Theme::muted.withAlpha (0.25f)); g.drawEllipse (c.x - rad * 0.65f, c.y - rad * 0.65f, rad * 1.3f, rad * 1.3f, 1.0f);
    g.setColour (Theme::line2.withAlpha (0.8f)); g.fillEllipse (c.x - rad * 0.3f, c.y - rad * 0.3f, rad * 0.6f, rad * 0.6f);
}

void led (juce::Graphics& g, juce::Point<float> c, float r, bool on, juce::Colour lit)
{
    if (on) { g.setColour (lit.withAlpha (0.35f)); g.fillEllipse (c.x - r * 2, c.y - r * 2, r * 4, r * 4); }
    g.setColour (on ? lit : lit.darker (2.2f).withAlpha (0.9f)); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.5f : 0.1f)); g.fillEllipse (c.x - r * 0.45f, c.y - r * 0.6f, r * 0.6f, r * 0.5f);
}
}

int RigPart::preferredWidth() const
{
    switch (kind)
    {
        case Kind::stomp:   return kStompW;
        case Kind::addSlot: return kAddW;
        case Kind::cab:     return 250;
        case Kind::amp:     return 210 + (int) knobs.size() * 62 + 46;
        case Kind::fx:      break;
    }
    return 132 + (int) menus.size() * 4 + (int) knobs.size() * 50 + 30 + (menus.size() > 1 ? 96 : 0);
}

juce::Rectangle<float> RigPart::switchArea() const
{
    const auto b = getLocalBounds().toFloat();
    switch (kind)
    {
        case Kind::stomp: return juce::Rectangle<float> (30, 30).withCentre ({ b.getCentreX(), b.getBottom() - 20 });
        case Kind::amp:   return juce::Rectangle<float> (28, 28).withCentre ({ b.getRight() - 30, 34 });
        case Kind::cab:   return juce::Rectangle<float> (24, 24).withCentre ({ b.getRight() - 20, 20 });
        case Kind::fx:    return juce::Rectangle<float> (24, 24).withCentre ({ b.getRight() - 20, b.getCentreY() });
        case Kind::addSlot: break;
    }
    return {};
}

void RigPart::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown()) return;
    if (kind == Kind::addSlot) { if (onClick) onClick(); return; }
    if (hasSwitch && switchArea().contains (e.position))
    {
        on = ! on;
        if (onToggle) onToggle (on);
        repaint();
    }
}

void RigPart::resized()
{
    auto b = getLocalBounds();
    // small buttons along the top, right to left
    int bx = b.getRight() - 6;
    for (auto it = buttons.rbegin(); it != buttons.rend(); ++it) { (*it)->setBounds (bx - 20, 5, 20, 16); bx -= 22; }
    if (kind == Kind::stomp)
    {
        const int n = (int) knobs.size();
        const int kw = n == 1 ? 76 : 37, gap = 2;
        int x = (getWidth() - (n * kw + (n - 1) * gap)) / 2;
        for (auto* k : knobs) { k->setBounds (x, 26, kw, 60); x += kw + gap; }
        if (! menus.empty()) menus[0]->setBounds (10, 98, getWidth() - 20, 20);
    }
    else if (kind == Kind::amp)
    {
        auto panel = b.reduced (12, 10).withTrimmedBottom (30);
        auto left = panel.removeFromLeft (200).reduced (14, 0);
        if (! menus.empty()) menus[0]->setBounds (left.getX(), panel.getY() + 40, left.getWidth(), 24);
        int x = panel.getX() + 6;
        for (auto* k : knobs) { k->setBounds (x, panel.getY() + 8, 60, 92); x += 62; }
    }
    else if (kind == Kind::cab)
    {
        if (! menus.empty()) menus[0]->setBounds (12, getHeight() - 34, getWidth() - 24, 24);
    }
    else if (kind == Kind::fx)
    {
        int y = 32;
        for (size_t i = 0; i < menus.size(); ++i)
        {
            if (i == 0) menus[i]->setBounds (16, y, 108, 22);
            else menus[i]->setBounds (130, y, 92, 22);
        }
        int x = menus.size() > 1 ? 232 : 134;
        for (auto* k : knobs) { k->setBounds (x, 4, 48, getHeight() - 8); x += 50; }
    }
}

void RigPart::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const bool over = isMouseOver (true);
    if (kind == Kind::addSlot)
    {
        juce::Path p; p.addRoundedRectangle (b.reduced (1.5f), 10);
        juce::PathStrokeType st (1.6f); const float dash[] = { 6, 5 };
        st.createDashedStroke (p, p, dash, 2);
        if (flat())
        {
            g.setColour (card (over ? 0.6f : 0.3f)); g.fillRoundedRectangle (b.reduced (1.5f), 10);
            g.setColour (over ? Theme::text : Theme::line2); g.fillPath (p);
            g.setColour (over ? Theme::text : Theme::muted);
        }
        else
        {
            g.setColour (juce::Colours::black.withAlpha (over ? 0.35f : 0.22f)); g.fillRoundedRectangle (b.reduced (1.5f), 10);
            g.setColour (juce::Colour (over ? 0xffe4dccd : 0xffb3a993)); g.fillPath (p);
        }
        g.setFont (Skin::font (22.0f, true));
        g.drawText ("+", b.withHeight (b.getHeight() * 0.6f), juce::Justification::centredBottom);
        g.setFont (Skin::caption (11.0f, 0.1f));
        g.drawText (Theme::label ("PEDAL"), b.withTrimmedTop (b.getHeight() * 0.6f).withHeight (18), juce::Justification::centred);
        return;
    }
    if (kind == Kind::stomp)
    {
        g.setColour (juce::Colours::black.withAlpha (flat() ? 0.22f : 0.5f)); g.fillRoundedRectangle (b.translated (0, 4).reduced (2, 0), 10);
        g.setGradientFill (juce::ColourGradient (colour.brighter (0.2f), 0, 0, colour.darker (0.45f), b.getRight(), b.getBottom(), false));
        g.fillRoundedRectangle (b.reduced (2, 0).withTrimmedBottom (4), 10);
        g.setColour (juce::Colours::white.withAlpha (0.2f)); g.drawRoundedRectangle (b.reduced (2.5f, 0.5f).withTrimmedBottom (4), 10, 1);
        // the controls' plate (so the knob labels read on any colour)
        g.setColour (juce::Colours::black.withAlpha (0.42f)); g.fillRoundedRectangle (b.getX() + 8, 24, b.getWidth() - 16, 66, 6);
        led (g, { b.getCentreX(), 93 }, 3.0f, on, juce::Colour (0xffff3b30));
        if (menus.empty())
        {
            auto plate = juce::Rectangle<float> (14, 98, b.getWidth() - 28, 20);
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (plate, 4);
            g.setColour (juce::Colours::white);
            g.setFont (Skin::caption (12.0f, 0.06f));
            g.drawText (title.toUpperCase(), plate, juce::Justification::centred);
        }
        if (mark.isValid()) T3kBrand::draw (g, mark, juce::Rectangle<float> (8, 6, 30, 12));
        // the footswitch
        auto fs = switchArea();
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillEllipse (fs.translated (0, 2));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeeece6), fs.getX(), fs.getY(), juce::Colour (0xff86827b), fs.getRight(), fs.getBottom(), false));
        g.fillEllipse (fs);
        g.setColour (juce::Colour (over ? 0xfff5c518 : 0xff5d5a55)); g.drawEllipse (fs, over ? 2.0f : 1.4f);
        if (! on) { g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (b.reduced (2, 0).withTrimmedBottom (40), 10); }
        return;
    }
    if (kind == Kind::amp && flat())
    {
        g.setColour (card()); g.fillRoundedRectangle (b, 12);
        g.setColour (Theme::line2); g.drawRoundedRectangle (b.reduced (0.5f), 12, 1);
        auto panel = b.reduced (12, 10).withTrimmedBottom (30);
        // the amp's colour as a tint of the theme's panel, with a stripe of it down the left
        const auto tint = colour.interpolatedWith (Theme::panel2, 0.8f);
        g.setGradientFill (juce::ColourGradient (tint.withAlpha (0.8f), 0, panel.getY(), tint.withAlpha (0.55f), 0, panel.getBottom(), false));
        g.fillRoundedRectangle (panel, 8);
        g.setColour (colour.withAlpha (0.9f)); g.fillRoundedRectangle (panel.withWidth (4).reduced (0, 6), 2);
        g.setColour (Theme::line2.withAlpha (0.8f)); g.drawRoundedRectangle (panel.reduced (0.5f), 8, 1);
        auto left = panel.withWidth (200).reduced (14, 0);
        g.setColour (Theme::text);
        g.setFont (Skin::caption (18.0f, 0.12f));
        g.drawText (Theme::label (title.toUpperCase()), left.withY (panel.getY() + 10).withHeight (24), juce::Justification::centredLeft, true);
        g.setColour (Theme::muted);
        g.setFont (Skin::font (10.5f, true));
        g.drawFittedText (sub, left.withY (panel.getY() + 70).withHeight (30).toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
        if (mark.isValid()) T3kBrand::draw (g, mark, juce::Rectangle<float> (left.getRight() - 36, panel.getY() + 14, 34, 14));
        if (! on) { g.setColour (Theme::bg.withAlpha (0.45f)); g.fillRoundedRectangle (panel, 8); }
        led (g, switchArea().getCentre(), 6.0f, on, Theme::ok);
        flatWeave (g, juce::Rectangle<float> (b.getX() + 12, b.getBottom() - 34, b.getWidth() - 24, 24), 4);
        return;
    }
    if (kind == Kind::amp)
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (b.translated (0, 4), 12);
        g.setColour (juce::Colour (0xff1c1a1a)); g.fillRoundedRectangle (b, 12);
        g.setColour (juce::Colour (0xff3a3030)); g.drawRoundedRectangle (b.reduced (0.5f), 12, 1);
        auto panel = b.reduced (12, 10).withTrimmedBottom (30);
        g.setGradientFill (juce::ColourGradient (colour.brighter (0.15f), 0, panel.getY(), colour.darker (0.55f), 0, panel.getBottom(), false));
        g.fillRoundedRectangle (panel, 8);
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (panel.reduced (0.5f), 8, 1);
        auto left = panel.withWidth (200).reduced (14, 0);
        g.setColour (juce::Colour (0xfffff4e8));
        g.setFont (Skin::caption (18.0f, 0.12f));
        g.drawText (Theme::label (title.toUpperCase()), left.withY (panel.getY() + 10).withHeight (24), juce::Justification::centredLeft, true);
        g.setColour (juce::Colour (0xffffd9cf));
        g.setFont (Skin::font (10.5f, true));
        g.drawFittedText (sub, left.withY (panel.getY() + 70).withHeight (30).toNearestInt(), juce::Justification::topLeft, 2, 1.0f);
        if (mark.isValid()) T3kBrand::draw (g, mark, juce::Rectangle<float> (left.getRight() - 36, panel.getY() + 14, 34, 14));
        if (! on) { g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (panel, 8); }
        led (g, switchArea().getCentre(), 7.0f, on, juce::Colour (0xffff5a3c));
        weave (g, juce::Rectangle<float> (b.getX() + 12, b.getBottom() - 34, b.getWidth() - 24, 24), juce::Colour (0xff3a332b));
        screwAt (g, b.getX() + 6, b.getBottom() - 6); screwAt (g, b.getRight() - 6, b.getBottom() - 6);
        return;
    }
    if (kind == Kind::cab)
    {
        if (flat())
        {
            g.setColour (card()); g.fillRoundedRectangle (b, 12);
            g.setColour (Theme::line2); g.drawRoundedRectangle (b.reduced (0.5f), 12, 1);
        }
        else
        {
            g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (b.translated (0, 4), 12);
            g.setColour (juce::Colour (0xff1d1b1b)); g.fillRoundedRectangle (b, 12);
            g.setColour (juce::Colour (0xff3a3030)); g.drawRoundedRectangle (b.reduced (0.5f), 12, 1);
        }
        g.setColour (Theme::text);
        g.setFont (Skin::caption (13.0f, 0.12f));
        g.drawText (Theme::label (title.toUpperCase()), juce::Rectangle<float> (14, 8, b.getWidth() - 60, 22), juce::Justification::centredLeft, true);
        led (g, switchArea().getCentre(), 5.0f, on, Theme::ok);
        auto front = juce::Rectangle<float> (12, 34, b.getWidth() - 24, b.getHeight() - 76);
        if (flat()) flatWeave (g, front, 6); else weave (g, front, juce::Colour (0xff2e2b29));
        const int cols = speakers >= 2 ? 2 : 1, rows = speakers >= 4 ? 2 : 1;
        const float cw = front.getWidth() / (float) cols, ch = front.getHeight() / (float) rows;
        for (int r = 0; r < rows; ++r)
            for (int c = 0; c < cols; ++c)
                (flat() ? flatSpeaker : speaker) (g, { front.getX() + cw * ((float) c + 0.5f), front.getY() + ch * ((float) r + 0.5f) }, juce::jmin (cw, ch) * 0.42f);
        if (mark.isValid()) T3kBrand::draw (g, mark, juce::Rectangle<float> (b.getWidth() - 84, 12, 34, 14));
        if (! on) { g.setColour ((flat() ? Theme::bg : juce::Colours::black).withAlpha (0.45f)); g.fillRoundedRectangle (front, 4); }
        return;
    }
    // a rack unit
    if (flat())
    {
        g.setColour (card()); g.fillRoundedRectangle (b, 8);
        g.setColour (Theme::line2); g.drawRoundedRectangle (b.reduced (0.5f), 8, 1);
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (b.translated (0, 3), 6);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2f3340), 0, 0, juce::Colour (0xff1d2029), 0, b.getBottom(), false));
        g.fillRoundedRectangle (b, 6);
        g.setColour (Theme::line2); g.drawRoundedRectangle (b.reduced (0.5f), 6, 1);
        screwAt (g, 6, 7); screwAt (g, 6, b.getBottom() - 7);
    }
    g.setColour (Theme::text);
    g.setFont (Skin::caption (13.0f, 0.12f));
    g.drawText (Theme::label (title.toUpperCase()), juce::Rectangle<float> (16, 8, 200, 20), juce::Justification::centredLeft);
    if (! on) { g.setColour ((flat() ? Theme::bg : juce::Colours::black).withAlpha (0.4f)); g.fillRoundedRectangle (b, flat() ? 8.0f : 6.0f); }
    led (g, switchArea().getCentre(), 5.0f, on, Theme::ok);
}

int RigView::layout (int width, int height)
{
    scale = 1.0f;
    auto fits = [&] (float t, Arrangement a)
    {
        const int need = place ((int) std::floor ((float) width / t), a);
        return need > 0 && (float) need * t <= (float) height;
    };
    // The arrangement that can be drawn biggest, from kMinScale up to kMaxScale (in steps of 2%).
    // beta 3: it may also be drawn bigger than full size, so the rig fills the tab instead of leaving a
    // wide gap under it; and the biggest wins, not the first that fits.
    auto biggest = [&] (float from, float to, float& s, Arrangement& best)
    {
        bool found = false;
        for (auto a : { Arrangement::rows, Arrangement::fxBeside, Arrangement::inLine })
            for (float t = from; t > to - 0.001f; t -= 0.02f)
                if (fits (t, a))
                {
                    if (! found || t > s + 0.001f) { s = t; best = a; found = true; }
                    break;
                }
        return found;
    };
    int h = place (width, Arrangement::rows);
    float s = 1.0f;
    Arrangement best = Arrangement::rows;
    if (height > 0 && h > height)
    {
        // too tall: a more compact arrangement, drawn smaller if need be. Below kMinScale it stays at that and scrolls.
        s = kMinScale;
        if (! biggest (1.0f, kMinScale, s, best))   // nothing fits: the smallest size, in the most compact arrangement there's room for
            for (auto a : { Arrangement::inLine, Arrangement::fxBeside, Arrangement::rows })
                if (place ((int) std::floor ((float) width / kMinScale), a) > 0) { best = a; break; }
    }
    if (height > 0 && s >= 1.0f)
        biggest (kMaxScale, 1.0f, s, best);   // room to spare: as big as fits
    scale = s;
    h = place ((int) std::floor ((float) width / s), best);
    for (auto* p : parts) p->setTransform (scale != 1.0f ? juce::AffineTransform::scale (scale) : juce::AffineTransform());
    repaint();
    return (int) std::ceil ((float) h * scale);
}

int RigView::place (int width, Arrangement arrangement)
{
    const bool fxBeside = arrangement == Arrangement::fxBeside, inLine = arrangement == Arrangement::inLine;
    labels.clear();
    std::vector<RigPart*> stomps, fx;
    RigPart* amp = nullptr; RigPart* cab = nullptr;
    for (auto* p : parts)
    {
        if (p->kind == RigPart::Kind::stomp || p->kind == RigPart::Kind::addSlot) stomps.push_back (p);
        else if (p->kind == RigPart::Kind::amp) amp = p;
        else if (p->kind == RigPart::Kind::cab) cab = p;
        else fx.push_back (p);
    }
    int y = 0;
    // the effects beside the board: two rows of units, as wide as the widest needs
    int fxColW = 0;
    if (fxBeside && ! fx.empty())
    {
        int widest = 0;
        for (auto* p : fx) widest = juce::jmax (widest, p->preferredWidth());
        const int cols = ((int) fx.size() + 1) / 2;
        int stompsW = 22;
        for (auto* p : stomps) stompsW += p->preferredWidth() + 18;
        fxColW = cols * widest + (cols - 1) * 12;
        if (stompsW + 16 + fxColW > width) return 0;   // no room
    }
    // in line: the board just as wide as its pedals, then the amp and the cab
    const int cabW = cab != nullptr ? cab->preferredWidth() : 0;
    int lineBoardW = 0;
    if (inLine)
    {
        lineBoardW = 22;
        for (auto* p : stomps) lineBoardW += p->preferredWidth() + 18;
        lineBoardW += 4;
        const int ampW = width - lineBoardW - 16 - cabW - 16;
        if (amp == nullptr || ampW < amp->preferredWidth()) return 0;   // no room
    }
    const int boardW = inLine ? lineBoardW : fxColW > 0 ? width - fxColW - 16 : width;
    // PEDALBOARD: one row of stompboxes (a second if they don't fit)
    labels.push_back ({ { 0, y, boardW, kLabelH - 4 }, "PEDALBOARD" });
    if (fxColW > 0) labels.push_back ({ { width - fxColW, y, fxColW, kLabelH - 4 }, "EFFECTS RACK" });
    y += kLabelH;
    const int perRow = inLine ? juce::jmax (1, (int) stomps.size()) : juce::jmax (1, (boardW - 30) / (kStompW + 18));
    const int boardRows = juce::jmax (1, ((int) stomps.size() + perRow - 1) / perRow);
    board = { 0, y, boardW, kBoardH * boardRows - 10 * (boardRows - 1) };
    // the tag on to the amp, at the end of the board when there's room after the last stompbox
    {
        const int inLastRow = stomps.empty() ? 0 : ((int) stomps.size() - 1) % perRow + 1;
        int w = 22;
        for (int i = (int) stomps.size() - inLastRow; i < (int) stomps.size(); ++i) w += stomps[(size_t) i]->preferredWidth() + 18;
        showTag = ! inLine && boardRows == 1 && w + 140 <= boardW;
    }
    int x = 22, row = 0;
    for (size_t i = 0; i < stomps.size(); ++i)
    {
        if ((int) i > 0 && (int) i % perRow == 0) { ++row; x = 22; }
        auto* p = stomps[i];
        p->setBounds (x, y + 10 + row * (kBoardH - 10), p->preferredWidth(), kStompH);
        for (auto* c : p->getChildren())   // (their knobs sit on a dark plate in every theme)
            if (auto* k = dynamic_cast<Knob*> (c)) k->setOnDark (true);
        x += p->preferredWidth() + 18;
    }
    if (fxColW > 0)
    {
        // two rows of units, top and bottom of the board's height, filling the column
        const int cols = ((int) fx.size() + 1) / 2, cw = (fxColW - (cols - 1) * 12) / cols;
        const int rowGap = juce::jmax (8, board.getHeight() - 2 * kFxH);
        for (size_t i = 0; i < fx.size(); ++i)
        {
            const int c = (int) i / 2, r = (int) i % 2;
            fx[i]->setBounds (width - fxColW + c * (cw + 12), y + r * (kFxH + rowGap), cw, kFxH);
        }
        fxRow = { width - fxColW, y, fxColW, board.getHeight() };
    }
    if (inLine)
    {
        // AMP & CAB on the board's row, after it
        const int ax = boardW + 16;
        labels.push_back ({ { ax, 0, width - ax, kLabelH - 4 }, "AMP & CAB" });
        ampRow = { ax, y, width - ax, kAmpH };
        if (amp != nullptr) amp->setBounds (ax, y, width - ax - cabW - 16, kAmpH);
        if (cab != nullptr) cab->setBounds (width - cabW, y, cabW, kAmpH);
        y = juce::jmax (board.getBottom(), y + kAmpH) + kRowGap;
    }
    else
    {
        y = board.getBottom() + kRowGap;
        // AMP & CAB
        labels.push_back ({ { 0, y, width, kLabelH - 4 }, "AMP & CAB" });
        y += kLabelH;
        ampRow = { 0, y, width, kAmpH };
        if (amp != nullptr) amp->setBounds (0, y, juce::jmax (amp->preferredWidth(), width - cabW - 16), kAmpH);
        if (cab != nullptr) cab->setBounds (width - cabW, y, cabW, kAmpH);
        y += kAmpH + kRowGap;
    }
    if (fxColW > 0) return y - kRowGap + 4;
    // EFFECTS RACK: the units side by side, each as wide as it needs plus a share of the rest
    labels.push_back ({ { 0, y, width, kLabelH - 4 }, "EFFECTS RACK" });
    y += kLabelH;
    fxRow = { 0, y, width, kFxH };
    int need = 0;
    for (auto* p : fx) need += p->preferredWidth();
    const int gaps = juce::jmax (0, (int) fx.size() - 1) * 12;
    const int extra = juce::jmax (0, width - need - gaps);
    x = 0;
    for (auto* p : fx)
    {
        const int w = p->preferredWidth() + (fx.empty() ? 0 : extra / (int) fx.size());
        p->setBounds (x, y, w, kFxH);
        x += w + 12;
    }
    y += kFxH;
    return y + 4;
}

void RigView::paint (juce::Graphics& g)
{
    if (scale != 1.0f) g.addTransform (juce::AffineTransform::scale (scale));   // (layout() is in full-size coordinates)
    for (auto& [r, t] : labels)
    {
        g.setColour (Theme::accent);
        g.setFont (Skin::caption (11.0f, 0.18f));
        g.drawText (Theme::label (t), r, juce::Justification::centredLeft);
        const int tw = juce::GlyphArrangement::getStringWidthInt (Skin::caption (11.0f, 0.18f), Theme::label (t)) + 12;
        g.setColour (Theme::text.withAlpha (0.12f));
        g.fillRect (r.getX() + tw, r.getCentreY(), juce::jmax (0, r.getWidth() - tw), 1);
    }
    if (board.isEmpty()) return;
    // the board: wooden slats under the pedals, a cable along it, and a tag on to the amp
    auto bf = board.toFloat();
    if (flat())
    {
        // the theme's panel, with faint rails across it (where the pedals sit)
        g.setColour (card (0.45f)); g.fillRoundedRectangle (bf, 12);
        g.setColour (Theme::text.withAlpha (0.04f));
        for (float y = bf.getY() + 16; y < bf.getBottom() - 8; y += 22.0f) g.fillRect (bf.getX() + 10, y, bf.getWidth() - 20, 1.0f);
        g.setColour (Theme::line2); g.drawRoundedRectangle (bf.reduced (0.5f), 12, 1);
        g.setColour (Theme::muted.withAlpha (0.55f));
    }
    else
    {
        g.setColour (juce::Colour (0xff26221d)); g.fillRoundedRectangle (bf, 12);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (board);
            g.setColour (juce::Colour (0xff2e2821));
            for (float x = bf.getX(); x < bf.getRight(); x += 6.0f) g.fillRect (x + 2.0f, bf.getY(), 4.0f, bf.getHeight());
        }
        g.setColour (juce::Colour (0xff3a342b)); g.drawRoundedRectangle (bf.reduced (0.5f), 12, 1);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
    }
    g.fillRect (juce::Rectangle<float> (bf.getX(), bf.getY() + 10 + kStompH * 0.42f, bf.getWidth(), 3.0f));
    if (! showTag) return;
    auto tag = juce::Rectangle<float> (bf.getRight() - 128, bf.getY() + 10 + kStompH * 0.42f - 14, 112, 28);
    g.setColour (Theme::modern() ? Theme::bg : juce::Colour (0xff15171f)); g.fillRoundedRectangle (tag, 6);
    g.setColour (Theme::line2); g.drawRoundedRectangle (tag, 6, 1);
    g.setColour (Theme::text);
    g.setFont (Skin::caption (11.0f, 0.1f));
    g.drawText (Theme::label (juce::String (juce::CharPointer_UTF8 ("TO THE AMP \xe2\x96\xb8"))), tag, juce::Justification::centred);
}
