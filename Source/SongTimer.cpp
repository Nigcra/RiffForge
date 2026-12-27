// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "SongTimer.h"
#include "Widgets.h"

juce::StringArray SongTimer::styleNames() { return { TRANS ("LCD"), TRANS ("Red LED"), TRANS ("Blue VFD"), TRANS ("Nixie tubes"), TRANS ("Bars and beats"), TRANS ("Big time (count down)"), TRANS ("Flip clock"), TRANS ("Tape counter"), TRANS ("Song map") }; }

SongTimer::SongTimer (AppState& s) : st (s)
{
    addAndMakeVisible (hideBtn);
    hideBtn.onClick = [this] { if (onHideToggle) onHideToggle(); };
    hideBtn.setTooltip (TRANS ("Hide the Song lane to give its room to the riff you're working on (just jamming), or show it again"));
    setTooltip ("Where the song is. Right-click for the timer's look (also in LOOK > SONG BOX)");
}

void SongTimer::setTime (double s)
{
    if (std::abs (s - sec) < 0.05 && (s < 0) == (sec < 0)) return;
    sec = s; repaint();
}

void SongTimer::setStyle (int s) { look = juce::jlimit (0, numStyles - 1, s); repaint(); }

void SongTimer::resized()
{
    auto r = getLocalBounds().reduced (8, 6);
    const int dispW = juce::jmin (juce::roundToInt (r.getWidth() * 0.46f), 260);
    displayArea = r.removeFromLeft (dispW).toFloat();
    hideBtn.setBounds (r.withTrimmedLeft (14).removeFromBottom (22).removeFromLeft (juce::jmin (150, r.getWidth() - 14)));
}

void SongTimer::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addSectionHeader (TRANS ("TIMER LOOK"));
        const auto names = styleNames();
        for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i], true, i == look);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this] (int r)
        {
            if (r > 0) { setStyle (r - 1); if (onStyleChosen) onStyleChosen (r - 1); }
        });
        return;
    }
    if (look == countdown && displayArea.contains (e.position)) { showLeft = ! showLeft; repaint(); }
}

namespace
{
    juce::String clock (double s, bool tenths = true)
    {
        s = juce::jmax (0.0, s);
        const int m = (int) (s / 60);
        const double r = s - m * 60;
        return juce::String (m).paddedLeft ('0', 2) + ":" + (tenths ? juce::String (r, 1).paddedLeft ('0', 4) : juce::String ((int) r).paddedLeft ('0', 2));
    }
}

void SongTimer::drawSegments (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, juce::Colour on, juce::Colour off, float glow)
{
    // a digit is 0.55 of the height wide; ':' and '.' are narrow
    float units = 0;
    for (auto c : text) units += (c == ':' || c == '.') ? 0.22f : 0.62f;
    const float h = juce::jmin (area.getHeight(), area.getWidth() / juce::jmax (0.1f, units));
    const float w = h * 0.55f, t = h * 0.11f, gap = t * 0.25f;
    float x = area.getX() + (area.getWidth() - units * h) * 0.5f;
    const float y = area.getCentreY() - h * 0.5f;
    // segments a..g of each digit
    static const uint8_t mask[] { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    auto seg = [&] (juce::Path& p, float x0, float y0, bool horizontal, float len)
    {
        const float k = t * 0.5f;
        if (horizontal)
            p.addQuadrilateral (x0 + gap, y0, x0 + k + gap, y0 - k, x0 + len - k - gap, y0 - k, x0 + len - gap, y0), p.addQuadrilateral (x0 + gap, y0, x0 + len - gap, y0, x0 + len - k - gap, y0 + k, x0 + k + gap, y0 + k);
        else
            p.addQuadrilateral (x0, y0 + gap, x0 + k, y0 + k + gap, x0 + k, y0 + len - k - gap, x0, y0 + len - gap), p.addQuadrilateral (x0, y0 + gap, x0, y0 + len - gap, x0 - k, y0 + len - k - gap, x0 - k, y0 + k + gap);
    };
    juce::Path lit, unlit;
    for (auto c : text)
    {
        if (c == ':' || c == '.')
        {
            const float d = t * 1.1f, cx = x + h * 0.11f;
            if (c == ':') { lit.addEllipse (cx - d / 2, y + h * 0.3f, d, d); lit.addEllipse (cx - d / 2, y + h * 0.66f, d, d); }
            else lit.addEllipse (cx - d / 2, y + h - d, d, d);
            x += h * 0.22f;
            continue;
        }
        uint8_t m = 0;
        if (c >= '0' && c <= '9') m = mask[c - '0'];
        else if (c == '-') m = 0x40;
        const float l = x + t * 0.5f, r = x + w - t * 0.5f, top = y + t * 0.5f, mid = y + h * 0.5f, bot = y + h - t * 0.5f;
        const float hl = r - l, vl = mid - top;
        for (int s = 0; s < 7; ++s)
        {
            auto& p = (m >> s) & 1 ? lit : unlit;
            switch (s)
            {
                case 0: seg (p, l, top, true, hl); break;
                case 1: seg (p, r, top, false, vl); break;
                case 2: seg (p, r, mid, false, vl); break;
                case 3: seg (p, l, bot, true, hl); break;
                case 4: seg (p, l, mid, false, vl); break;
                case 5: seg (p, l, top, false, vl); break;
                case 6: seg (p, l, mid, true, hl); break;
            }
        }
        x += h * 0.62f;
    }
    // (the vertical segments' slant, like real displays)
    const auto slant = juce::AffineTransform::shear (-0.08f, 0).translated (area.getCentreY() * 0.08f, 0);
    lit.applyTransform (slant); unlit.applyTransform (slant);
    if (! off.isTransparent()) { g.setColour (off); g.fillPath (unlit); }
    if (glow > 0)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (on.withAlpha (glow * 0.12f));
            g.strokePath (lit, juce::PathStrokeType (t * 0.45f * (float) i, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    g.setColour (on); g.fillPath (lit);
}

void SongTimer::drawDisplay (juce::Graphics& g, juce::Rectangle<float> d, const SongPosition& pos)
{
    const auto time = clock (pos.seconds);
    const juce::String barBeat = juce::String (pos.songBar + 1).paddedLeft ('0', 3) + "." + juce::String (pos.beat + 1);
    switch (look)
    {
        case lcd:
        {
            g.setColour (juce::Colour (0xffe8d62a)); g.fillRoundedRectangle (d, 3);
            auto in = d.reduced (8, 5);
            const auto ink = juce::Colour (0xff15160f);
            drawSegments (g, time, in.removeFromTop (in.getHeight() * 0.66f), ink, ink.withAlpha (0.07f), 0);
            g.setColour (ink.withAlpha (0.8f)); g.setFont (Skin::mono (juce::jmin (13.0f, in.getHeight() * 0.8f)));
            g.drawText ("BAR " + juce::String (pos.songBar + 1) + " . " + juce::String (pos.beat + 1), in, juce::Justification::centredLeft);
            break;
        }
        case led:
        {
            g.setColour (juce::Colour (0xff120404)); g.fillRoundedRectangle (d, 3);
            g.setColour (juce::Colour (0xff4a1010)); g.drawRoundedRectangle (d.reduced (2), 3, 1.0f);
            drawSegments (g, time, d.reduced (10, 8), juce::Colour (0xffff3b2a), juce::Colour (0xff2a0a08), 1.0f);
            break;
        }
        case vfd:
        {
            g.setColour (juce::Colour (0xff04161a)); g.fillRoundedRectangle (d, 3);
            g.setColour (juce::Colour (0xff0f3a40)); g.drawRoundedRectangle (d.reduced (2), 3, 1.0f);
            auto in = d.reduced (8, 5);
            const auto cyan = juce::Colour (0xff62f2ea);
            drawSegments (g, time, in.removeFromTop (in.getHeight() * 0.68f), cyan, cyan.withAlpha (0.06f), 0.9f);
            drawSegments (g, barBeat + "." + juce::String (pos.sixteenth + 1), in.removeFromLeft (in.getWidth() * 0.6f).reduced (0, 2), cyan.withAlpha (0.85f), {}, 0.6f);
            // the mesh in front of the glass
            g.setColour (juce::Colours::black.withAlpha (0.18f));
            for (float y = d.getY() + 2; y < d.getBottom(); y += 3) g.fillRect (d.getX(), y, d.getWidth(), 1.0f);
            break;
        }
        case nixie:
        {
            g.setColour (juce::Colour (0xff0e0a06)); g.fillRoundedRectangle (d, 3);
            const juce::String digits = time.removeCharacters (":.");
            const float gapW = d.getWidth() * 0.06f, tubeW = (d.getWidth() - 8 - gapW * 2) / (float) juce::jmax (1, digits.length());
            float x = d.getX() + 4;
            for (int i = 0; i < digits.length(); ++i)
            {
                if (i == 2 || i == 4)
                {   // : between minutes and seconds, . before the tenths
                    g.setColour (juce::Colour (0xffff8a2a));
                    const float cx = x + gapW / 2, s = gapW * 0.35f;
                    if (i == 2) { g.fillEllipse (cx - s / 2, d.getCentreY() - s * 1.6f, s, s); g.fillEllipse (cx - s / 2, d.getCentreY() + s * 0.6f, s, s); }
                    else g.fillEllipse (cx - s / 2, d.getBottom() - 10 - s, s, s);
                    x += gapW;
                }
                auto tube = juce::Rectangle<float> (x + 1, d.getY() + 4, tubeW - 2, d.getHeight() - 8);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2614), tube.getCentreX(), tube.getY(), juce::Colour (0xff140c06), tube.getCentreX(), tube.getBottom(), false));
                g.fillRoundedRectangle (tube, tube.getWidth() * 0.35f);
                g.setColour (juce::Colour (0xff6a4a2a).withAlpha (0.7f)); g.drawRoundedRectangle (tube, tube.getWidth() * 0.35f, 1.0f);
                g.setColour (juce::Colours::black.withAlpha (0.25f));   // the honeycomb anode
                for (float yy = tube.getY() + 4; yy < tube.getBottom() - 2; yy += 4) g.drawHorizontalLine ((int) yy, tube.getX() + 3, tube.getRight() - 3);
                const juce::String c = digits.substring (i, i + 1);
                g.setFont (Skin::font (tube.getHeight() * 0.78f, false));
                for (int k = 3; k >= 1; --k)
                {
                    g.setColour (juce::Colour (0xffff7a1a).withAlpha (0.12f));
                    g.drawText (c, tube.translated (0, (float) -k * 0.5f).expanded ((float) k), juce::Justification::centred);
                }
                g.setColour (juce::Colour (0xffffa040)); g.drawText (c, tube, juce::Justification::centred);
                x += tubeW;
            }
            break;
        }
        case barsBeats:
        {
            g.setColour (juce::Colour (0xff0c0d12)); g.fillRoundedRectangle (d, 3);
            auto in = d.reduced (8, 4);
            auto labels = in.removeFromBottom (14);
            const float big = juce::jmin (in.getHeight(), in.getWidth() / 4.2f);
            g.setFont (Skin::mono (big * 1.05f).boldened());
            juce::AttributedString a;
            a.append (juce::String (pos.songBar + 1).paddedLeft ('0', 3), g.getCurrentFont(), juce::Colours::white);
            a.append (".", g.getCurrentFont(), Theme::accent);
            a.append (juce::String (pos.beat + 1), g.getCurrentFont(), juce::Colours::white);
            a.append (".", g.getCurrentFont(), Theme::accent);
            a.append (juce::String (pos.sixteenth + 1), g.getCurrentFont(), juce::Colours::white);
            a.setJustification (juce::Justification::centredLeft);
            a.draw (g, in);
            g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (Skin::ui (9.5f));
            g.drawText (TRANS ("BAR      BEAT   16TH"), labels, juce::Justification::centredLeft);
            break;
        }
        case countdown:
        {
            g.setColour (juce::Colour (0xff0c0d12)); g.fillRoundedRectangle (d, 3);
            auto in = d.reduced (8, 4);
            auto foot = in.removeFromBottom (13);
            const double s = showLeft ? pos.total - pos.seconds : pos.seconds;
            const auto yellow = juce::Colour (0xffeadb2c);
            drawSegments (g, (showLeft ? "-" : "") + clock (s, false).trimCharactersAtStart ("0"), in, yellow, {}, 0.25f);
            g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (Skin::ui (9.5f));
            g.drawText ((showLeft ? "LEFT OF " : "PLAYED OF ") + clock (pos.total, false) + "  (click to switch)", foot, juce::Justification::centredLeft);
            break;
        }
        case flip:
        {   // split-flap cards: MM:SS on theme-coloured cards, the hinge cut across each one, bar.beat under them
            auto in = d.reduced (4, 3);
            auto foot = in.removeFromBottom (15);
            const juce::String mmss = clock (pos.seconds, false);
            const float colonW = in.getHeight() * 0.22f, cardW = (in.getWidth() - colonW) / 4.0f;
            float x = in.getX();
            const auto card = Theme::panel2, digit = Theme::text;
            for (int i = 0; i < mmss.length(); ++i)
            {
                const auto c = mmss.substring (i, i + 1);
                if (c == ":")
                {
                    g.setColour (Theme::accent);
                    const float s = colonW * 0.32f, cx = x + colonW / 2;
                    g.fillEllipse (cx - s / 2, in.getCentreY() - s * 1.8f, s, s); g.fillEllipse (cx - s / 2, in.getCentreY() + s * 0.8f, s, s);
                    x += colonW; continue;
                }
                auto r = juce::Rectangle<float> (x + 2, in.getY(), cardW - 4, in.getHeight());
                g.setColour (Theme::bg.withAlpha (0.8f)); g.fillRoundedRectangle (r.translated (0, 2), 5);
                g.setGradientFill (juce::ColourGradient (card.brighter (0.18f), r.getCentreX(), r.getY(), card.darker (0.25f), r.getCentreX(), r.getBottom(), false));
                g.fillRoundedRectangle (r, 5);
                g.setColour (digit);
                g.setFont (juce::Font (juce::FontOptions (r.getHeight() * 0.86f, juce::Font::bold)));
                g.drawText (c, r.translated (0, r.getHeight() * 0.03f), juce::Justification::centred);
                // the hinge: a dark cut across the middle, a light edge under it, and the two pins
                g.setColour (Theme::bg); g.fillRect (r.getX(), r.getCentreY() - 1.0f, r.getWidth(), 2.0f);
                g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRect (r.getX(), r.getCentreY() + 1.0f, r.getWidth(), 1.0f);
                g.setColour (Theme::line2);
                g.fillRect (r.getX() - 1, r.getCentreY() - 3, 3.0f, 6.0f); g.fillRect (r.getRight() - 2, r.getCentreY() - 3, 3.0f, 6.0f);
                x += cardW;
            }
            g.setColour (Theme::muted); g.setFont (Skin::caption (10.0f, 0.15f));
            g.drawText (Theme::label (TRANS ("BAR") + " " + juce::String (pos.songBar + 1) + "   " + TRANS ("BEAT") + " " + juce::String (pos.beat + 1)), foot, juce::Justification::centred);
            break;
        }
        case tape:
        {   // a tape deck's counter: rolling number wheels in a window, the last one caught mid-roll, and two turning reels
            g.setColour (Theme::panel); g.fillRoundedRectangle (d, 6);
            g.setColour (Theme::line2); g.drawRoundedRectangle (d.reduced (0.5f), 6, 1.0f);
            auto in = d.reduced (8, 6);
            auto reels = in.removeFromLeft (in.getHeight() * 1.05f);
            in.removeFromLeft (8);
            auto foot = in.removeFromBottom (14);
            const double turn = pos.seconds * 1.7;
            for (int k = 0; k < 2; ++k)
            {   // two reels, stacked; spokes turn with the song
                const float s = reels.getHeight() * 0.48f;
                auto c = juce::Rectangle<float> (s, s).withCentre ({ reels.getCentreX() + (k == 0 ? -s * 0.28f : s * 0.28f), reels.getY() + s * 0.5f + k * s * 1.04f });
                g.setColour (Theme::bg); g.fillEllipse (c);
                g.setColour (Theme::line2); g.drawEllipse (c.reduced (0.5f), 1.0f);
                g.setColour (Theme::accent.withAlpha (0.85f));
                for (int sp = 0; sp < 3; ++sp)
                {
                    const float a = (float) (turn * (k == 0 ? 1.0 : 1.3)) + sp * juce::MathConstants<float>::twoPi / 3;
                    g.drawLine (c.getCentreX(), c.getCentreY(), c.getCentreX() + std::cos (a) * s * 0.4f, c.getCentreY() + std::sin (a) * s * 0.4f, 2.0f);
                }
                g.setColour (Theme::panel2); g.fillEllipse (juce::Rectangle<float> (s * 0.22f, s * 0.22f).withCentre (c.getCentre()));
            }
            // the window with the wheels: M M : S S . tenths
            auto win = in;
            g.setColour (Theme::bg.darker (0.3f)); g.fillRoundedRectangle (win, 3);
            const juce::String digits = clock (pos.seconds).removeCharacters (":.");
            const float wheelW = win.getWidth() / (float) digits.length();
            const double tenthFrac = std::fmod (pos.seconds * 10.0, 1.0);
            for (int i = 0; i < digits.length(); ++i)
            {
                auto w = juce::Rectangle<float> (win.getX() + i * wheelW, win.getY(), wheelW, win.getHeight()).reduced (1.5f, 2);
                const bool last = i == digits.length() - 1;
                g.setColour (last ? Theme::panel2.interpolatedWith (Theme::accent, 0.12f) : Theme::panel2);
                g.fillRect (w);
                g.saveState(); g.reduceClipRegion (w.toNearestInt());
                g.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), juce::jmin (w.getHeight() * 0.7f, w.getWidth() * 1.45f), juce::Font::bold)));
                g.setColour (last ? Theme::accent : Theme::text);
                const int dgt = digits.substring (i, i + 1).getIntValue();
                // the tenths wheel turns over in the last third of each tenth, like a counter's wheel clicking on
                const float t3 = juce::jlimit (0.0f, 1.0f, ((float) tenthFrac - 0.67f) / 0.33f);
                const float roll = last ? t3 * t3 * (3.0f - 2.0f * t3) * w.getHeight() : 0.0f;
                g.drawText (juce::String (dgt), w.translated (0, -roll), juce::Justification::centred, false);
                if (last) g.drawText (juce::String ((dgt + 1) % 10), w.translated (0, w.getHeight() - roll), juce::Justification::centred, false);
                g.restoreState();
                // shading: the wheel curves away at the top and bottom
                g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), w.getCentreX(), w.getY(), juce::Colours::transparentBlack, w.getCentreX(), w.getY() + w.getHeight() * 0.35f, false));
                g.fillRect (w);
                g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, w.getCentreX(), w.getBottom() - w.getHeight() * 0.35f, juce::Colours::black.withAlpha (0.55f), w.getCentreX(), w.getBottom(), false));
                g.fillRect (w);
                if (i == 1 || i == 3) { g.setColour (Theme::muted); g.fillRect (w.getRight() + 0.5f, w.getY() + 4, 1.0f, w.getHeight() - 8); }
            }
            g.setColour (Theme::muted); g.setFont (Skin::caption (9.5f, 0.15f));
            g.drawText (Theme::label (TRANS ("MIN   SEC   1/10")), foot, juce::Justification::centredLeft);
            g.drawText (Theme::label (TRANS ("BAR") + " " + juce::String (pos.songBar + 1)), foot, juce::Justification::centredRight);
            break;
        }
        case songMap:
        {   // a flat, modern readout: time and bar.beat on top, the whole song as coloured parts underneath with a playhead
            g.setColour (Theme::panel); g.fillRoundedRectangle (d, 6);
            g.setColour (Theme::line); g.drawRoundedRectangle (d.reduced (0.5f), 6, 1.0f);
            auto in = d.reduced (10, 7);
            auto top = in.removeFromTop (in.getHeight() * 0.52f);
            g.setColour (Theme::text);
            g.setFont (juce::Font (juce::FontOptions (top.getHeight() * 0.95f, juce::Font::plain)).withExtraKerningFactor (0.02f));
            g.drawText (clock (pos.seconds), top, juce::Justification::centredLeft);
            g.setColour (Theme::accent); g.setFont (Skin::mono (top.getHeight() * 0.42f));
            g.drawText (juce::String (pos.songBar + 1) + "." + juce::String (pos.beat + 1) + "." + juce::String (pos.sixteenth + 1), top, juce::Justification::topRight);
            g.setColour (Theme::muted); g.setFont (Skin::caption (9.0f, 0.12f));
            g.drawText (Theme::label ("-" + clock (pos.total - pos.seconds, false).trimCharactersAtStart ("0")), top, juce::Justification::bottomRight);
            in.removeFromTop (5);
            auto names = in.removeFromBottom (12);
            auto bar = in;
            // the parts, as runs of blocks
            auto& p = st.project;
            const double total = juce::jmax (0.001, pos.total);
            double t = 0;
            g.setColour (Theme::bg); g.fillRoundedRectangle (bar, 3);
            for (size_t i = 0; i < p.song.size(); ++i)
            {
                const auto* r = p.findRiff (p.song[i].riffId);
                if (r == nullptr) continue;
                const double len = p.riffSeconds (*r) * p.song[i].repeats;
                const auto* part = p.findPart (p.song[i].part);
                const auto col = part != nullptr ? SongPart::colours()[(size_t) part->colour % SongPart::colours().size()] : Theme::line2;
                const float x0 = bar.getX() + bar.getWidth() * (float) (t / total), x1 = bar.getX() + bar.getWidth() * (float) ((t + len) / total);
                const bool played = t + len <= pos.seconds;
                g.setColour (col.interpolatedWith (Theme::panel, played ? 0.15f : 0.45f));
                g.fillRect (juce::Rectangle<float> (x0 + 0.5f, bar.getY() + 1, x1 - x0 - 1.0f, bar.getHeight() - 2));
                const bool startsPart = part != nullptr && (i == 0 || p.song[i - 1].part != p.song[i].part);
                if (startsPart)
                {
                    g.setColour (Theme::muted); g.setFont (Skin::font (9.5f));
                    g.drawText (part->name, juce::Rectangle<float> (x0 + 1, names.getY(), 90, names.getHeight()), juce::Justification::centredLeft, false);
                }
                t += len;
            }
            const float px = bar.getX() + bar.getWidth() * (float) (pos.seconds / total);
            g.setColour (Theme::accent.withAlpha (0.3f)); g.fillRect (px - 3, bar.getY() - 2, 6.0f, bar.getHeight() + 4);
            g.setColour (Theme::accent); g.fillRect (px - 1, bar.getY() - 3, 2.0f, bar.getHeight() + 6);
            break;
        }
        default: break;
    }
}

void SongTimer::paint (juce::Graphics& g)
{
    auto& p = st.project;
    const auto pos = SongPosition::at (p, juce::jmax (0.0, sec));
    drawDisplay (g, displayArea, pos);

    auto info = getLocalBounds().toFloat().reduced (8, 6).withTrimmedLeft (displayArea.getWidth() + 14).withTrimmedBottom (26);
    const float line = juce::jmin (18.0f, info.getHeight() / 3.0f);
    const auto* now = pos.block >= 0 ? p.findRiff (p.song[(size_t) pos.block].riffId) : nullptr;
    const auto* next = pos.block >= 0 && pos.block + 1 < (int) p.song.size() ? p.findRiff (p.song[(size_t) pos.block + 1].riffId) : nullptr;
    const auto ink = look >= flip ? Theme::text : juce::Colours::white;
    const auto hot = look >= flip ? Theme::accent : look == led ? juce::Colour (0xffff8a80) : look == vfd ? juce::Colour (0xff62f2ea) : look == nixie ? juce::Colour (0xffffa040) : juce::Colour (0xffeadb2c);
    auto row = [&] (int i) { return info.withHeight (line).translated (0, line * (float) i); };
    g.setFont (Skin::font (juce::jmin (14.0f, line * 0.8f), true));
    if (now == nullptr)
    {
        g.setColour (Theme::lcd.withAlpha (0.8f));
        g.drawText (TRANS ("Drag riffs onto the Song lane"), row (0), juce::Justification::centredLeft);
        return;
    }
    {
        juce::AttributedString a;
        const auto f = g.getCurrentFont();
        a.append (TRANS ("NOW:") + " ", f, ink.withAlpha (0.85f));
        a.append (now->name, f, hot);
        a.append ("   " + TRANS ("bar BAR of BARS").replace ("BARS", juce::String (pos.barsInBlock)).replace ("BAR", juce::String (pos.barInBlock + 1)), f, ink.withAlpha (0.85f));
        a.setJustification (juce::Justification::centredLeft); a.setWordWrap (juce::AttributedString::none);
        a.draw (g, row (0));
    }
    g.setColour (ink.withAlpha (0.85f));
    g.drawText (TRANS ("NEXT:") + " " + (next != nullptr ? next->name : TRANS ("(the end)")), row (1), juce::Justification::centredLeft);
    g.setColour (ink.withAlpha (0.5f)); g.setFont (Skin::ui (juce::jmin (12.5f, line * 0.72f)));
    const auto* part = p.findPart (p.song[(size_t) pos.block].part);
    g.drawText ((part != nullptr ? part->name.toUpperCase() + "  " : juce::String()) + TRANS (p.song.size() == 1 ? "1 riff" : "N riffs").replace ("N", juce::String ((int) p.song.size())) + ", "
                    + TRANS ("N bars").replace ("N", juce::String (pos.songBars)) + ", " + clock (pos.total, false).trimCharactersAtStart ("0"),
                row (2), juce::Justification::centredLeft);
}
