// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "SongTimer.h"
#include "Widgets.h"

juce::StringArray SongTimer::styleNames() { return { TRANS ("LCD"), TRANS ("Red LED"), TRANS ("Blue VFD"), TRANS ("Nixie tubes"), TRANS ("Bars and beats"), TRANS ("Big time (count down)") }; }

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
    const auto hot = look == led ? juce::Colour (0xffff8a80) : look == vfd ? juce::Colour (0xff62f2ea) : look == nixie ? juce::Colour (0xffffa040) : juce::Colour (0xffeadb2c);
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
        a.append (TRANS ("NOW:") + " ", f, juce::Colours::white.withAlpha (0.85f));
        a.append (now->name, f, hot);
        a.append ("   " + TRANS ("bar BAR of BARS").replace ("BARS", juce::String (pos.barsInBlock)).replace ("BAR", juce::String (pos.barInBlock + 1)), f, juce::Colours::white.withAlpha (0.85f));
        a.setJustification (juce::Justification::centredLeft); a.setWordWrap (juce::AttributedString::none);
        a.draw (g, row (0));
    }
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.drawText (TRANS ("NEXT:") + " " + (next != nullptr ? next->name : TRANS ("(the end)")), row (1), juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (Skin::ui (juce::jmin (12.5f, line * 0.72f)));
    const auto* part = p.findPart (p.song[(size_t) pos.block].part);
    g.drawText ((part != nullptr ? part->name.toUpperCase() + "  " : juce::String()) + TRANS (p.song.size() == 1 ? "1 riff" : "N riffs").replace ("N", juce::String ((int) p.song.size())) + ", "
                    + TRANS ("N bars").replace ("N", juce::String (pos.songBars)) + ", " + clock (pos.total, false).trimCharactersAtStart ("0"),
                row (2), juce::Justification::centredLeft);
}
