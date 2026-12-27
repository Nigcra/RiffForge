// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

// 2.4.6's animated scenes, built and drawn like the sky scenes (AmbientSky.cpp):
//   ocean  - "Deep Blue": sunbeams down through the water, kelp swaying, fish, jellyfish and bubbles
//   desert - "Desert Highway": dusk over mesas, the sun going down, a road running out to the horizon
//            with its lines and telephone poles coming at you, and the odd car's lights
//   lava   - "Lava Flow": rivers of lava glowing and flowing through black rock below a volcano that
//            smokes and now and then throws up sparks; embers rise
//   street - "Rainy Street": a city street at night in the rain, street lamps and neon signs shining
//            in the wet road, ripples, and a car going by now and then
// A still foreground (the strip) is drawn once per window size; the soft layer carries the light.

#include "Ambient.h"

static constexpr float kTau = juce::MathConstants<float>::twoPi;
using C = juce::Colour;

namespace
{
    std::array<float, 3> rgbOf (C c, float a) { return { c.getFloatRed() * a, c.getFloatGreen() * a, c.getFloatBlue() * a }; }
    C mix3 (float t, C a, C b, C c, float mid)   // a at 0, b at mid, c at 1
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        return t < mid ? a.interpolatedWith (b, t / mid) : b.interpolatedWith (c, (t - mid) / (1.0f - mid));
    }
}

// ======================================================================== building
void Ambient::buildScene()
{
    if (isScene2()) { buildScene2(); return; }
    const float w = (float) width, h = (float) height;
    const int area = width * height;
    strands.clear(); rivers.clear(); sceneMask.clear(); maskW = maskH = 0;

    if (kind == Kind::ocean)
    {
        // the sea floor: a soft ridge of sand with dark rocks on it
        stripY = h * 0.8f;
        const int sh = juce::jmax (1, height - (int) stripY);
        strip = juce::Image (juce::Image::ARGB, width, sh, true);
        juce::Graphics g (strip);
        const float p1 = rng.nextFloat() * kTau, p2 = rng.nextFloat() * kTau;
        auto ridge = [&] (float x) { return (float) sh * (0.38f + 0.12f * std::sin (x / w * 4.3f + p1) + 0.06f * std::sin (x / w * 11.0f + p2)); };
        juce::Path floor; floor.startNewSubPath (0, (float) sh);
        for (float x = 0; x <= w + 6; x += 6) floor.lineTo (x, ridge (x));
        floor.lineTo (w + 6, (float) sh); floor.closeSubPath();
        g.setGradientFill (juce::ColourGradient (C (0xff0b3346), 0, (float) sh * 0.25f, C (0xff01070c), 0, (float) sh, false));
        g.fillPath (floor);
        juce::Path edge; edge.startNewSubPath (0, ridge (0));
        for (float x = 0; x <= w + 6; x += 6) edge.lineTo (x, ridge (x));
        g.setColour (C (0xff59c3de).withAlpha (0.22f));
        g.strokePath (edge, juce::PathStrokeType (1.2f));
        for (int i = 0; i < 14; ++i)
        {
            const float x = rng.nextFloat() * w, r = (float) sh * (0.08f + rng.nextFloat() * 0.16f);
            const float y = ridge (x) + r * 0.25f;
            g.setColour (C (0xff031219).withAlpha (0.92f));
            g.fillEllipse (x - r * 1.4f, y - r * 0.7f, r * 2.8f, r * 1.4f);
            g.setColour (C (0xff2a7f9a).withAlpha (0.18f));
            g.drawEllipse (x - r * 1.4f, y - r * 0.7f, r * 2.8f, r * 1.4f, 1.0f);
        }
        // kelp, rooted along the floor
        const int n = juce::jlimit (8, 26, width / 70);
        for (int i = 0; i < n; ++i)
        {
            Strand s;
            s.x = w * ((float) i + rng.nextFloat()) / (float) n;
            s.base = stripY + ridge (s.x) + 4.0f;
            s.len = h * (0.22f + std::pow (rng.nextFloat(), 0.7f) * 0.38f);
            s.phase = rng.nextFloat() * kTau;
            s.width = 3.0f + rng.nextFloat() * 5.0f;
            s.tint = rng.nextInt (3);
            strands.push_back (s);
        }
        // bubbles, fish, jellyfish, plankton
        parts.resize ((size_t) juce::jlimit (30, 120, area / 16000));
        for (auto& p : parts)
        {
            p = {};
            p.x = rng.nextFloat() * w; p.y = rng.nextFloat() * h;
            p.vy = -(22.0f + rng.nextFloat() * 50.0f); p.size = 1.4f + std::pow (rng.nextFloat(), 2.0f) * 4.5f;
            p.amp = 6.0f + rng.nextFloat() * 14.0f; p.freq = 0.4f + rng.nextFloat() * 0.8f; p.phase = rng.nextFloat() * kTau;
        }
        cars.resize ((size_t) juce::jlimit (5, 14, width / 140));
        for (auto& c : cars)
        {
            c.depth = rng.nextFloat();
            c.size = 4.0f + c.depth * 9.0f;
            c.vx = (rng.nextBool() ? 1.0f : -1.0f) * (12.0f + c.depth * 40.0f + rng.nextFloat() * 10.0f);
            c.y = h * (0.12f + rng.nextFloat() * 0.6f);
            c.x = rng.nextFloat() * w;
            c.tint = rng.nextInt (3);
        }
        for (int i = 0; i < 2; ++i)
        {
            Light l; l.r = { w * (0.2f + 0.55f * (float) i + rng.nextFloat() * 0.1f), h * (0.25f + rng.nextFloat() * 0.4f), 0, 0 };
            l.phase = rng.nextFloat() * kTau; l.freq = 0.35f + rng.nextFloat() * 0.2f; l.tint = i;
            lights.push_back (l);
        }
        bokeh.clear();
        for (int i = 0; i < juce::jlimit (60, 220, area / 7000); ++i)
        {
            P b; b.x = rng.nextFloat() * w; b.y = rng.nextFloat() * h; b.size = 0.6f + rng.nextFloat() * 1.1f;
            b.vx = (rng.nextFloat() - 0.5f) * 6.0f; b.vy = (rng.nextFloat() - 0.5f) * 3.0f; b.phase = rng.nextFloat() * kTau; b.amp = 0.2f + rng.nextFloat() * 0.5f;
            bokeh.push_back (b);
        }
    }
    else if (kind == Kind::desert)
    {
        horizonY = h * 0.62f;
        sunR = juce::jmin (w, h) * 0.13f;
        sunC = { w * 0.74f, horizonY - sunR * 0.3f };
        makeStars (juce::jlimit (50, 220, area / 6500), horizonY * 0.5f, 3.6f);
        for (auto& s : stars) s.bright *= 0.4f + 0.6f * (1.0f - s.y / (horizonY * 0.5f));   // (dusk: brightest at the top)
        const float mh = h * 0.13f;
        stripY = horizonY - mh;
        const int sh = juce::jmax (1, height - (int) stripY);
        strip = juce::Image (juce::Image::ARGB, width, sh, true);
        juce::Graphics g (strip);
        // mesas and buttes: flat tops, steep sides; far ones hazy
        for (int layer = 0; layer < 2; ++layer)
        {
            g.setColour (layer == 0 ? C (0xff4a2550) : C (0xff2a1230));
            for (float x = -w * 0.05f; x < w;)
            {
                const float bw = w * (layer == 0 ? 0.08f + rng.nextFloat() * 0.18f : 0.05f + rng.nextFloat() * 0.12f);
                const float bh = mh * (layer == 0 ? 0.25f + rng.nextFloat() * 0.45f : 0.45f + rng.nextFloat() * 0.55f);
                if (rng.nextFloat() < (layer == 0 ? 0.75f : 0.45f))
                {
                    juce::Path m;
                    const float slope = bw * (0.12f + rng.nextFloat() * 0.12f);
                    m.startNewSubPath (x, mh + 1);
                    m.lineTo (x + slope, mh - bh * 0.8f); m.lineTo (x + slope * 1.3f, mh - bh);
                    m.lineTo (x + bw - slope * 1.3f, mh - bh); m.lineTo (x + bw - slope, mh - bh * 0.8f);
                    m.lineTo (x + bw, mh + 1); m.closeSubPath();
                    g.fillPath (m);
                }
                x += bw * (0.7f + rng.nextFloat() * 0.8f);
            }
        }
        // the desert floor, warm near the horizon
        g.setGradientFill (juce::ColourGradient (C (0xff6a2c3c), 0, mh, C (0xff160810), 0, (float) sh, false));
        g.fillRect (0.0f, mh, w, (float) sh - mh);
        g.setColour (C (0xffffa25a).withAlpha (0.35f));
        g.fillRect (0.0f, mh - 0.5f, w, 1.2f);
        // the road, out to a point on the horizon
        const float vx = w * 0.42f, gh = h - horizonY;
        roadW = w * 0.46f;
        juce::Path road;
        road.startNewSubPath (vx - 1.5f, mh); road.lineTo (vx + 1.5f, mh);
        road.lineTo (vx + roadW, mh + gh + 2); road.lineTo (vx - roadW, mh + gh + 2); road.closeSubPath();
        g.setGradientFill (juce::ColourGradient (C (0xff2a1828), 0, mh, C (0xff0c070c), 0, (float) sh, false));
        g.fillPath (road);
        g.setColour (C (0xffffc08a).withAlpha (0.32f));
        g.drawLine (vx - 1.5f, mh, vx - roadW, mh + gh, 1.6f);
        g.drawLine (vx + 1.5f, mh, vx + roadW, mh + gh, 1.6f);
        // saguaros and scrub either side, bigger the nearer they are
        g.setColour (C (0xff120810));
        for (int i = 0; i < 22; ++i)
        {
            const float z = 0.15f + std::pow (rng.nextFloat(), 0.6f) * 0.85f;
            const float y = mh + gh * z * z;
            const float side = rng.nextBool() ? 1.0f : -1.0f;
            const float x = vx + side * roadW * z * z * (1.25f + rng.nextFloat() * 1.6f);
            if (x < -20 || x > w + 20) continue;
            const float th = h * 0.32f * z * z * (0.6f + rng.nextFloat() * 0.5f), tw = juce::jmax (1.5f, th * 0.12f);
            if (rng.nextFloat() < 0.4f) { g.fillEllipse (x - th * 0.3f, y - th * 0.18f, th * 0.6f, th * 0.2f); continue; }   // (scrub)
            g.fillRoundedRectangle (x - tw * 0.5f, y - th, tw, th, tw * 0.5f);
            for (int a = 0; a < 2; ++a)
            {
                const float dir = a == 0 ? -1.0f : 1.0f, ay = y - th * (0.45f + rng.nextFloat() * 0.25f), al = th * (0.25f + rng.nextFloat() * 0.2f);
                g.fillRoundedRectangle (dir < 0 ? x - tw * 1.6f : x + tw * 0.5f, ay - tw * 0.4f, tw * 1.1f, tw * 0.8f, tw * 0.4f);
                g.fillRoundedRectangle (dir < 0 ? x - tw * 1.6f : x + tw * 0.9f, ay - al, tw * 0.7f, al, tw * 0.35f);
            }
        }
        nextCar = 1.0f;
    }
    else if (kind == Kind::lava)
    {
        horizonY = h * 0.56f;
        sunC = { w * 0.66f, h * 0.24f };      // (the crater)
        sunR = w * 0.035f;
        makeStars (juce::jlimit (20, 90, area / 20000), h * 0.3f, 4.0f);
        for (auto& s : stars) { s.bright *= 0.5f; s.tint = 2; }
        stripY = sunC.y - 2.0f;
        const int sh = juce::jmax (1, height - (int) stripY);
        strip = juce::Image (juce::Image::ARGB, width, sh, true);
        {
            juce::Graphics g (strip);
            const float cy = sunC.y - stripY, hy = horizonY - stripY;
            // the volcano: a broad cone with a notch at the top, lava streaks down its sides
            juce::Path cone;
            cone.startNewSubPath (sunC.x - w * 0.42f, hy + 2);
            cone.quadraticTo (sunC.x - w * 0.12f, cy + (hy - cy) * 0.35f, sunC.x - sunR, cy);
            cone.lineTo (sunC.x - sunR * 0.4f, cy + 3.0f); cone.lineTo (sunC.x + sunR * 0.5f, cy + 2.0f);
            cone.lineTo (sunC.x + sunR, cy);
            cone.quadraticTo (sunC.x + w * 0.14f, cy + (hy - cy) * 0.4f, sunC.x + w * 0.45f, hy + 2);
            cone.closeSubPath();
            g.setColour (C (0xff120709)); g.fillPath (cone);
            for (int i = 0; i < 4; ++i)
            {
                juce::Path streak;
                float x = sunC.x + (rng.nextFloat() - 0.5f) * sunR * 1.4f, y = cy + 2.0f;
                streak.startNewSubPath (x, y);
                const float dir = x < sunC.x ? -1.0f : 1.0f;   // (down the side it starts on)
                for (int k = 0; k < 12; ++k) { y += (hy - cy) * 0.06f; x += dir * w * (0.004f + rng.nextFloat() * 0.01f); streak.lineTo (x, y); }
                g.setColour (C (0xffff5a14).withAlpha (0.35f)); g.strokePath (streak, juce::PathStrokeType (3.0f));
                g.setColour (C (0xffffb04a).withAlpha (0.55f)); g.strokePath (streak, juce::PathStrokeType (1.0f));
            }
            // far hills either side
            juce::Path hills; hills.startNewSubPath (0, hy + 2);
            for (float x = 0; x <= w + 8; x += 8) hills.lineTo (x, hy - (float) sh * 0.05f * (0.6f + 0.4f * std::sin (x / w * 9.0f + 1.3f)));
            hills.lineTo (w + 8, hy + 2); hills.closeSubPath();
            g.setColour (C (0xff0c0507)); g.fillPath (hills);
            // the black rock plain
            g.setGradientFill (juce::ColourGradient (C (0xff140a0b), 0, hy, C (0xff050203), 0, (float) sh, false));
            g.fillRect (0.0f, hy, w, (float) sh - hy);
        }
        // the lava's channels, narrow far away and wide near: rock is cut away there so the flow underneath shows
        const float gh = h - horizonY;
        for (int i = 0; i < 3; ++i)
        {
            const float startX = w * (0.25f + 0.25f * (float) i) + (rng.nextFloat() - 0.5f) * w * 0.1f;
            const float endX = w * (0.05f + 0.45f * (float) i) + (rng.nextFloat() - 0.5f) * w * 0.15f;
            const float wob = rng.nextFloat() * kTau, wide = 0.8f + rng.nextFloat() * 0.6f;
            std::vector<juce::Point<float>> left, right;
            for (int k = 0; k <= 40; ++k)
            {
                const float z = (float) k / 40.0f, zz = z * z;
                const float y = horizonY + 4.0f + gh * zz;
                const float x = startX + (endX - startX) * zz + std::sin (z * 7.0f + wob) * w * 0.05f * zz;
                const float half = (2.0f + w * 0.045f * zz) * wide * (0.75f + 0.25f * std::sin (z * 13.0f + wob));
                left.push_back ({ x - half, y }); right.push_back ({ x + half, y });
            }
            juce::Path river; river.startNewSubPath (left[0]);
            for (auto& q : left) river.lineTo (q);
            for (auto it = right.rbegin(); it != right.rend(); ++it) river.lineTo (*it);
            river.closeSubPath();
            rivers.push_back (river);
        }
        {   // cut them out of the rock, with a soft edge, then a glowing rim
            juce::Image mask (juce::Image::SingleChannel, strip.getWidth(), strip.getHeight(), true);
            {
                juce::Graphics mg (mask);
                mg.setColour (juce::Colours::white);
                for (auto& r : rivers) mg.fillPath (r, juce::AffineTransform::translation (0, -stripY));
            }
            juce::Image wide = mask.createCopy();   // (the rock beside the lava lets its glow through a little)
            boxBlur (wide, 10, 2);
            boxBlur (mask, 2, 1);
            const juce::Image::BitmapData mb (mask, juce::Image::BitmapData::readOnly), wb (wide, juce::Image::BitmapData::readOnly);
            juce::Image::BitmapData sb (strip, juce::Image::BitmapData::readWrite);
            for (int y = 0; y < sb.height; ++y)
                for (int x = 0; x < sb.width; ++x)
                {
                    const int m = juce::jmax ((int) *mb.getPixelPointer (x, y), (int) *wb.getPixelPointer (x, y) * 5 / 10);
                    if (m == 0) continue;
                    auto* px = sb.getPixelPointer (x, y);
                    for (int c = 0; c < 4; ++c) px[c] = (juce::uint8) (px[c] * (255 - m) / 255);
                }
            juce::Graphics g (strip);
            // cracks in the cooled rock, glowing faintly, smaller far away
            const float gh2 = h - horizonY;
            for (int i = 0; i < 70; ++i)
            {
                const float z = 0.1f + std::pow (rng.nextFloat(), 0.7f) * 0.9f, zz = z * z;
                float x = rng.nextFloat() * w, y = horizonY + gh2 * zz - stripY;
                juce::Path crack; crack.startNewSubPath (x, y);
                for (int k = 0; k < 5; ++k) { x += (rng.nextFloat() - 0.5f) * 60.0f * zz; y += (rng.nextFloat() - 0.3f) * 14.0f * zz; crack.lineTo (x, y); }
                g.setColour (C (0xffff4a10).withAlpha (0.08f + 0.22f * zz));
                g.strokePath (crack, juce::PathStrokeType (0.6f + 1.4f * zz));
            }
            for (auto& r : rivers)
            {
                g.setColour (C (0xffff6a1a).withAlpha (0.45f));
                g.strokePath (r, juce::PathStrokeType (1.4f), juce::AffineTransform::translation (0, -stripY));
            }
        }
        parts.resize ((size_t) juce::jlimit (40, 140, area / 12000));   // embers
        for (auto& p : parts) { p = {}; p.age = rng.nextFloat() * 4.0f; p.life = 0.0f; }
        haze.clear();
        for (int i = 0; i < 10; ++i) { P b; b.age = (float) i * 1.2f; b.life = 12.0f; haze.push_back (b); }   // smoke puffs
        nextBurst = 4.0f + rng.nextFloat() * 6.0f;
    }
    else if (kind == Kind::street)
    {
        horizonY = h * 0.5f;
        const float vx = w * 0.5f, gh = h - horizonY;
        makeStars (0, 0, 1);
        stripY = 0;
        strip = juce::Image (juce::Image::ARGB, width, height, true);
        juce::Graphics g (strip);
        // a street running away from you: building fronts on both sides, closing in on a point
        auto wall = [&] (float side, juce::uint32 body)
        {
            const float nearX = side < 0 ? 0.0f : w, farX = vx + side * w * 0.07f;
            const float nearTop = -h * 0.1f, nearBottom = horizonY + gh * 0.62f, farTop = horizonY - h * 0.2f, farBottom = horizonY + h * 0.012f;
            juce::Path p;
            p.startNewSubPath (nearX, nearTop); p.lineTo (farX, farTop); p.lineTo (farX, farBottom); p.lineTo (nearX, nearBottom); p.closeSubPath();
            g.setColour (C (body)); g.fillPath (p);
            // windows: rows and columns in perspective (u across the wall, v down it)
            auto at = [&] (float u, float v)
            {
                const float uu = 1.0f - std::pow (1.0f - u, 2.2f);      // (bunched up far away)
                const float x = nearX + (farX - nearX) * uu;
                const float top = nearTop + (farTop - nearTop) * uu, bottom = nearBottom + (farBottom - nearBottom) * uu;
                return juce::Point<float> (x, top + (bottom - top) * v);
            };
            for (int col = 0; col < 26; ++col)
                for (int row = 0; row < 9; ++row)
                {
                    if (rng.nextFloat() > 0.42f) continue;
                    const float u0 = (float) col / 26.0f + 0.008f, u1 = u0 + 0.02f, v0 = 0.08f + (float) row * 0.085f, v1 = v0 + 0.045f;
                    juce::Path win;
                    win.startNewSubPath (at (u0, v0)); win.lineTo (at (u1, v0)); win.lineTo (at (u1, v1)); win.lineTo (at (u0, v1)); win.closeSubPath();
                    const float r = rng.nextFloat();
                    g.setColour ((r < 0.6f ? C (0xffffc777) : r < 0.85f ? C (0xff9fd8ff) : C (0xffff9ad2)).withAlpha (0.25f + rng.nextFloat() * 0.45f));
                    g.fillPath (win);
                }
            // shop fronts along the bottom
            for (int col = 0; col < 7; ++col)
            {
                const float u0 = (float) col / 7.0f + 0.02f, u1 = u0 + 0.1f;
                juce::Path shop;
                shop.startNewSubPath (at (u0, 0.86f)); shop.lineTo (at (u1, 0.86f)); shop.lineTo (at (u1, 0.98f)); shop.lineTo (at (u0, 0.98f)); shop.closeSubPath();
                g.setColour ((col % 3 == 0 ? C (0xffffd59a) : col % 3 == 1 ? C (0xff8fe0ff) : C (0xffffa0c8)).withAlpha (0.14f + rng.nextFloat() * 0.14f));
                g.fillPath (shop);
                g.setColour (C (0xff05060a).withAlpha (0.8f));
                g.strokePath (shop, juce::PathStrokeType (1.0f));
                // a neon sign above some of them (drawn live: it buzzes)
                if (rng.nextFloat() < 0.6f)
                {
                    const auto a = at (u0 + 0.01f, 0.72f + rng.nextFloat() * 0.06f), b = at (u0 + 0.06f, 0.8f);
                    Light l; l.r = juce::Rectangle<float> (a, b);
                    l.tint = rng.nextInt (3); l.phase = rng.nextFloat() * kTau; l.freq = 0.1f + rng.nextFloat() * 0.25f; l.type = 2;
                    lights.push_back (l);
                }
            }
        };
        wall (-1.0f, 0xff0b0e17);
        wall (1.0f, 0xff0d1019);
        // far buildings at the end of the street
        for (int i = 0; i < 9; ++i)
        {
            const float bw = w * (0.012f + rng.nextFloat() * 0.02f), bh = h * (0.06f + rng.nextFloat() * 0.16f), x = vx - w * 0.07f + (float) i * w * 0.016f;
            g.setColour (C (0xff111523)); g.fillRect (x, horizonY - bh, bw, bh + 2);
            for (int k = 0; k < 6; ++k)
                if (rng.nextFloat() < 0.5f) { g.setColour (C (0xffffc777).withAlpha (0.4f)); g.fillRect (x + bw * 0.3f, horizonY - bh + (float) k * bh / 6.0f + 2.0f, 1.5f, 1.5f); }
        }
        // pavements, then the road: dark and partly see-through, so the lights' reflections show in it
        juce::Path road; road.startNewSubPath (vx - w * 0.03f, horizonY + 2); road.lineTo (vx + w * 0.03f, horizonY + 2);
        road.lineTo (w * 0.95f, h + 2); road.lineTo (w * 0.05f, h + 2); road.closeSubPath();
        juce::Path paveL; paveL.startNewSubPath (vx - w * 0.07f, horizonY + h * 0.012f); paveL.lineTo (vx - w * 0.03f, horizonY + 2);
        paveL.lineTo (w * 0.05f, h + 2); paveL.lineTo (0, h + 2); paveL.lineTo (0, horizonY + gh * 0.62f); paveL.closeSubPath();
        juce::Path paveR = paveL; paveR.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f, vx, 0));
        g.setColour (C (0xff151822)); g.fillPath (paveL); g.fillPath (paveR);
        g.setColour (C (0xff090b12).withAlpha (0.55f)); g.fillPath (road);
        // lane dashes
        for (int k = 1; k < 12; ++k)
        {
            const float z0 = (float) k / 12.0f, z1 = z0 + 0.035f;
            const float y0 = horizonY + gh * z0 * z0, y1 = horizonY + gh * z1 * z1, wd = 0.6f + 4.0f * z0 * z0;
            g.setColour (C (0xffd8d2c0).withAlpha (0.22f)); g.fillRect (vx - wd * 0.5f, y0, wd, y1 - y0);
        }
        // street lamps along both pavements
        roadW = w * 0.45f;
        for (int k = 0; k < 4; ++k)
            for (float side : { -1.0f, 1.0f })
            {
                const float z = 0.35f + (float) k * 0.22f, zz = z * z;
                const float baseX = vx + side * (w * 0.03f + (w * 0.5f) * zz) * 1.02f, baseY = horizonY + gh * zz;
                const float ph = h * 0.55f * zz + 6.0f;
                g.setColour (C (0xff05060a));
                g.drawLine (baseX, baseY, baseX, baseY - ph, 1.0f + 3.5f * zz);
                const float armX = baseX - side * ph * 0.18f;
                g.drawLine (baseX, baseY - ph, armX, baseY - ph, 1.0f + 2.5f * zz);
                Light l; l.r = { armX - 3.0f - 6.0f * zz, baseY - ph, 6.0f + 12.0f * zz, 2.0f + 4.0f * zz }; l.type = 0; l.tint = 0;
                l.freq = zz;   // (how near)
                lights.push_back (l);
            }
        parts.resize ((size_t) juce::jlimit (90, 360, area / 4500));
        for (auto& p : parts) spawnDrop (p, true);
        nextCar = 3.0f;
    }
}

juce::Colour Ambient::sceneSky (float y) const
{
    if (isScene2()) return sceneSky2 (y);
    const float h = (float) juce::jmax (1, height);
    switch (kind)
    {
        case Kind::ocean:  return mix3 (y / h, C (0xff0b5f8a), C (0xff053252), C (0xff01070f), 0.35f);
        case Kind::desert: return y < horizonY ? mix3 (y / horizonY, C (0xff100b30), C (0xff5a2264), C (0xffffa04a), 0.55f).interpolatedWith (C (0xffd8506a), (y / horizonY > 0.75f && y / horizonY < 0.92f) ? 0.25f : 0.0f)
                                               : C (0xff5a2a3a);
        case Kind::lava:   return mix3 (y / juce::jmax (1.0f, horizonY), C (0xff060203), C (0xff1c0706), C (0xff521408), 0.6f);
        case Kind::street: return mix3 (y / juce::jmax (1.0f, horizonY), C (0xff03050b), C (0xff0b1020), C (0xff26304a), 0.7f);
        default: return C (0xff000000);
    }
}

// ======================================================================== light that stays put
void Ambient::addSceneBase (bool frosted)
{
    if (isScene2()) { addSceneBase2 (frosted); return; }
    const float s = loScale, w = (float) width, h = (float) height;
    auto glow = [&] (float x, float y, float r, C c, float a) { const auto k = rgbOf (c, a); splat (x * s, y * s, r * s, k[0], k[1], k[2]); };
    if (kind == Kind::ocean)
    {
        glow (w * 0.5f, -h * 0.15f, w * 0.75f, C (0xff3fd0ff), 0.28f);    // daylight at the surface
        glow (w * 0.2f, h * 0.55f, w * 0.35f, C (0xff0e6f8f), 0.10f);
        glow (w * 0.8f, h * 0.45f, w * 0.3f, C (0xff127a8c), 0.08f);
    }
    else if (kind == Kind::desert)
    {
        glow (sunC.x, sunC.y, sunR * 3.2f, C (0xffff7a3a), 0.30f);
        glow (w * 0.5f, horizonY, w * 0.6f, C (0xffff9a5a), 0.14f);
        if (frosted) glow (sunC.x, sunC.y, sunR, C (0xffffc070), 0.9f);
    }
    else if (kind == Kind::lava)
    {
        glow (sunC.x, horizonY, w * 0.6f, C (0xffff4a10), 0.12f);    // the land lit from the lava
    }
    else if (kind == Kind::street)
    {
        glow (w * 0.5f, horizonY, w * 0.35f, C (0xff5a6c9a), 0.22f);     // the city's glow at the end of the street
        // (the lamps' and signs' own light is drawn over the buildings: drawSceneFront)
        for (auto& l : lights)
            if (l.type == 0 && frosted)
            {   // street lamps: a halo in the rain, and a long smear down the wet road
                const float zz = l.freq;
                const auto c = l.r.getCentre();
                glow (c.x, c.y, 10.0f + 70.0f * zz, C (0xffffc777), 0.30f + 0.2f * zz);
                const float bottom = juce::jmin (h, c.y + (h - horizonY) * (0.25f + 0.9f * zz) + h * 0.35f * zz);
                const auto k = rgbOf (C (0xffffb35a), 0.10f + 0.08f * zz);
                const float roadX = w * 0.5f + (c.x - w * 0.5f) * 0.75f;   // (seen in the road a little nearer the middle)
                lineSplat ({ roadX * s, (horizonY + (h - horizonY) * 0.2f + c.y * 0.2f) * s }, { roadX * s, bottom * s }, (3.0f + 12.0f * zz) * s, k[0], k[1], k[2]);
            }
        if (frosted)
            for (auto& l : lights) if (l.type == 2) glow (l.r.getCentreX(), l.r.getCentreY(), 8.0f + l.r.getWidth(), C (0xffff6bc8), 0.3f);
    }
}

// ======================================================================== light that moves
void Ambient::addSceneSoft (bool frosted)
{
    if (isScene2()) { addSceneSoft2 (frosted); return; }
    const float s = loScale, w = (float) width, h = (float) height;
    const float bright = frosted ? 1.3f : 1.0f;
    if (kind == Kind::ocean)
    {
        // sunbeams slanting down through the water, swaying and breathing
        for (int i = 0; i < 5; ++i)
        {
            const float f = 0.6f + 0.13f * (float) i, ph = (float) i * 1.7f;
            const float x0 = w * (0.04f + 0.2f * (float) i) + std::sin (time * 0.11f * f + ph) * w * 0.05f;
            const float x1 = x0 + h * (0.28f + 0.05f * std::sin (time * 0.07f + ph));
            const float a = 0.28f * (0.55f + 0.45f * std::sin (time * 0.45f * f + ph)) * bright;
            const auto k = rgbOf (C (0xff9be8ff), a);
            lineSplat ({ x0 * s, -4.0f }, { x1 * s, h * 0.7f * s }, (w * (0.014f + 0.008f * (float) (i % 3))) * s, k[0], k[1], k[2]);
        }
        // the surface shimmering above
        for (int i = 0; i < 16; ++i)
        {
            const float x = std::fmod (w * (float) i / 16.0f + time * 14.0f * (i % 2 == 0 ? 1.0f : -0.7f) + w * 2.0f, w);
            const float a = 0.05f * (0.5f + 0.5f * std::sin (time * 1.3f + (float) i * 2.1f));
            const auto k = rgbOf (C (0xffc8f4ff), a * bright);
            splat (x * s, h * 0.015f * s, w * 0.05f * s, k[0], k[1], k[2]);
        }
        for (auto& l : lights)
        {   // the jellyfish glow
            const float pulse = 0.6f + 0.4f * std::sin (time * l.freq * kTau + l.phase);
            const auto k = rgbOf (l.tint == 0 ? C (0xffc49bff) : C (0xff7ef0ff), 0.16f * pulse * bright);
            splat (l.r.getX() * s, l.r.getY() * s, 46.0f * s, k[0], k[1], k[2]);
        }
        if (frosted)
            for (auto& p : parts) splat (p.x * s, p.y * s, (p.size + 2.0f) * s, 0.18f, 0.25f, 0.28f);
    }
    else if (kind == Kind::desert)
    {
        for (auto& c : cars)
        {   // headlights and tail lights, softly
            const float zz = c.x * c.x;
            const float y = horizonY + (h - horizonY) * zz, x = w * 0.42f + (c.tint == 0 ? 0.22f : -0.22f) * roadW * zz;
            const auto k = rgbOf (c.tint == 0 ? C (0xffff3030) : C (0xfffff0c8), (c.tint == 0 ? 0.25f : 0.4f) * bright);
            splat (x * s, y * s, (4.0f + 60.0f * zz) * s, k[0], k[1], k[2]);
        }
    }
    else if (kind == Kind::lava)
    {
        if (sceneMask.size() != (size_t) (loW * loH)) buildLavaMask();
        // the flow: bright veins moving down the channels toward you, the glow spilling onto the rock
        const int y0 = (int) (horizonY * s);
        for (int y = y0; y < loH; ++y)
        {
            const float Y = (float) y / s, z = std::sqrt (juce::jmax (0.0f, (Y - horizonY) / juce::jmax (1.0f, h - horizonY)));
            float* row = acc.data() + (size_t) (y * loW) * 3;
            const float* m = sceneMask.data() + (size_t) (y * loW);
            for (int x = 0; x < loW; ++x)
            {
                if (m[x] <= 0.001f) continue;
                const float X = (float) x / s;
                const float flow = 0.5f + 0.5f * std::sin (X * 0.035f / (0.25f + z) + std::sin (z * 18.0f - time * 1.1f + X * 0.01f) * 1.7f)
                                 * std::sin (z * 25.0f - time * 1.6f + std::sin (X * 0.02f + time * 0.3f) * 2.0f);
                const float heat = juce::jlimit (0.0f, 1.0f, (0.35f + 0.65f * flow * flow) * m[x]);
                const C c = C (0xff7a1004).interpolatedWith (C (0xffff5a10), juce::jmin (1.0f, heat * 1.4f)).interpolatedWith (C (0xffffd07a), juce::jmax (0.0f, heat - 0.6f) * 2.2f);
                const float a = (frosted ? 0.9f : 1.0f) * m[x];
                row[x * 3] = row[x * 3] * (1.0f - a) + c.getFloatRed() * a;
                row[x * 3 + 1] = row[x * 3 + 1] * (1.0f - a) + c.getFloatGreen() * a;
                row[x * 3 + 2] = row[x * 3 + 2] * (1.0f - a) + c.getFloatBlue() * a;
            }
        }
        // the crater breathing, and its smoke lit from below
        const float pulse = 0.75f + 0.15f * std::sin (time * 1.7f) + 0.1f * std::sin (time * 4.3f + 1.0f);
        auto k = rgbOf (C (0xffff6a1a), 0.5f * pulse);
        splat (sunC.x * s, sunC.y * s, sunR * 4.0f * s, k[0], k[1], k[2]);
        for (auto& p : haze)
        {
            const float t = p.age / p.life;
            if (t <= 0 || t >= 1) continue;
            const auto c = rgbOf (C (0xff8a3020).interpolatedWith (C (0xff3a2a30), t), 0.16f * (1.0f - t) * juce::jmin (1.0f, t * 6.0f));
            splat (p.x * s, p.y * s, (sunR * 1.2f + p.size * t) * s, c[0], c[1], c[2]);
        }
        for (auto& m : meteors)
        {   // sparks thrown up
            const auto c = rgbOf (C (0xffffa040), 0.25f * (1.0f - m.age / m.life));
            splat (m.x * s, m.y * s, 6.0f * s + 1.0f, c[0], c[1], c[2]);
        }
    }
    else if (kind == Kind::street)
    {
        for (auto& l : lights)
            if (l.type == 2)
            {   // neon signs buzzing, and their colour in the wet road
                const float cyc = std::fmod (time * l.freq + l.phase, 1.0f);
                const float on = (cyc > 0.94f && std::sin (time * 55.0f + l.phase) > 0.0f) ? 0.3f : 1.0f;
                const C c = l.tint == 0 ? C (0xffff4fb0) : l.tint == 1 ? C (0xff4ff0ff) : C (0xffffb347);
                const auto k = rgbOf (c, 0.22f * on * bright);
                splat (l.r.getCentreX() * s, l.r.getCentreY() * s, (l.r.getWidth() + 14.0f) * s, k[0], k[1], k[2]);
                const float rx = w * 0.5f + (l.r.getCentreX() - w * 0.5f) * 0.7f;
                const auto r2 = rgbOf (c, 0.08f * on * bright);
                lineSplat ({ rx * s, (horizonY + (h - horizonY) * 0.3f) * s }, { rx * s, juce::jmin (h, l.r.getCentreY() + h * 0.45f) * s }, (4.0f + l.r.getWidth() * 0.4f) * s, r2[0], r2[1], r2[2]);
            }
        // the road glistening: the reflections ripple as rain hits
        for (auto& r : ripples)
        {
            const float t = r.age / r.life;
            const auto k = rgbOf (C (0xffbfd4ff), 0.12f * (1.0f - t));
            ringSplat (r.x * s, r.y * s, (2.0f + r.maxR * t) * s, 1.0f, k[0], k[1], k[2]);
        }
        for (auto& c : cars)
        {
            const float zz = c.x * c.x;
            const float y = horizonY + (h - horizonY) * zz, x = w * 0.5f + (c.tint == 0 ? 0.18f : -0.18f) * w * 0.9f * zz;
            const auto k = rgbOf (c.tint == 0 ? C (0xffff2a2a) : C (0xfffff2d0), (c.tint == 0 ? 0.25f : 0.45f) * bright);
            splat (x * s, y * s, (4.0f + 70.0f * zz) * s, k[0], k[1], k[2]);
            lineSplat ({ x * s, y * s }, { x * s, juce::jmin (h, y + h * 0.4f * zz + 10.0f) * s }, (2.0f + 10.0f * zz) * s, k[0] * 0.35f, k[1] * 0.35f, k[2] * 0.35f);
        }
    }
}

void Ambient::buildLavaMask()
{
    // the channels at the soft layer's size, blurred so the glow spills a little onto the rock
    maskW = loW; maskH = loH;
    sceneMask.assign ((size_t) (loW * loH), 0.0f);
    juce::Image m (juce::Image::SingleChannel, loW, loH, true);
    {
        juce::Graphics g (m);
        g.setColour (juce::Colours::white);
        for (auto& r : rivers) g.fillPath (r, juce::AffineTransform::scale (loScale));
    }
    juce::Image spill = m.createCopy();
    boxBlur (spill, 6, 2);
    const juce::Image::BitmapData a (m, juce::Image::BitmapData::readOnly), b (spill, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < loH; ++y)
        for (int x = 0; x < loW; ++x)
            sceneMask[(size_t) (y * loW + x)] = juce::jmax (*a.getPixelPointer (x, y) / 255.0f, 0.6f * *b.getPixelPointer (x, y) / 255.0f);
}

// ======================================================================== moving things
void Ambient::stepScene (float dt)
{
    if (isScene2()) { stepScene2 (dt); return; }
    const float w = (float) width, h = (float) height;
    if (kind == Kind::ocean)
    {
        for (auto& p : parts)
        {
            p.y += p.vy * dt;
            p.x += std::sin (time * p.freq * kTau + p.phase) * p.amp * dt;
            if (p.y < -10.0f) { p.y = stripY + rng.nextFloat() * (h - stripY); p.x = rng.nextFloat() * w; }
        }
        for (auto& c : cars)
        {
            c.x += c.vx * dt;
            const float len = c.size * 4.0f;
            if ((c.vx > 0 && c.x > w + len) || (c.vx < 0 && c.x < -len))
            {
                c.vx = -c.vx * (0.8f + rng.nextFloat() * 0.4f);
                c.y = h * (0.12f + rng.nextFloat() * 0.6f);
            }
        }
        for (auto& l : lights)
        {
            const float push = juce::jmax (0.0f, std::sin (time * l.freq * kTau + l.phase));
            l.r.setY (l.r.getY() - (3.0f + 14.0f * push) * dt);
            l.r.setX (l.r.getX() + std::sin (time * 0.1f + l.phase) * 4.0f * dt);
            if (l.r.getY() < -60.0f) l.r.setPosition (rng.nextFloat() * w, h + 40.0f);
        }
        for (auto& b : bokeh)
        {
            b.x += (b.vx + std::sin (time * 0.3f + b.phase) * 2.0f) * dt; b.y += b.vy * dt;
            if (b.x < -4) b.x = w + 4; else if (b.x > w + 4) b.x = -4;
            if (b.y < -4) b.y = h + 4; else if (b.y > h + 4) b.y = -4;
        }
    }
    else if (kind == Kind::desert || kind == Kind::street)
    {
        // a car now and then: oncoming headlights growing, or tail lights going away
        nextCar -= dt;
        if (nextCar <= 0.0f && cars.size() < 4)
        {
            Car c; c.tint = rng.nextBool() ? 0 : 1;
            c.x = c.tint == 0 ? 0.75f + rng.nextFloat() * 0.25f : 0.02f;   // (z: 0 at the horizon, 1 at the bottom)
            c.vx = c.tint == 0 ? -(0.05f + rng.nextFloat() * 0.05f) : 0.07f + rng.nextFloat() * 0.06f;
            cars.push_back (c);
            nextCar = (kind == Kind::desert ? 4.0f : 6.0f) + rng.nextFloat() * 8.0f;
        }
        for (auto& c : cars) c.x += c.vx * dt * (0.4f + c.x * 1.6f);   // (faster as they come near)
        cars.erase (std::remove_if (cars.begin(), cars.end(), [] (const Car& c) { return c.x > 1.15f || c.x < 0.01f; }), cars.end());
        if (kind == Kind::street)
        {
            for (auto& p : parts)
            {
                p.y += p.vy * dt; p.x += p.vx * dt * 0.3f;
                if (p.y > p.life)
                {
                    if (p.life > horizonY + 10.0f && ripples.size() < 50 && rng.nextFloat() < 0.5f)
                    {
                        const float z = std::sqrt ((p.life - horizonY) / (h - horizonY));
                        ripples.push_back ({ p.x, p.life, 0.0f, 0.5f + rng.nextFloat() * 0.4f, 4.0f + 26.0f * z * z });
                    }
                    spawnDrop (p, false);
                }
            }
        }
    }
    else if (kind == Kind::lava)
    {
        const float gh = h - horizonY;
        for (auto& p : parts)
        {   // embers, rising off the lava
            p.age += dt;
            if (p.age >= p.life)
            {
                p = {};
                const auto& r = rivers[(size_t) rng.nextInt ((int) rivers.size())];
                const auto b = r.getBounds();
                p.x = b.getX() + rng.nextFloat() * b.getWidth();
                p.y = horizonY + gh * std::pow (rng.nextFloat(), 0.7f);
                p.vy = -(20.0f + rng.nextFloat() * 60.0f); p.amp = 8.0f + rng.nextFloat() * 20.0f;
                p.freq = 0.4f + rng.nextFloat(); p.phase = rng.nextFloat() * kTau; p.life = 2.0f + rng.nextFloat() * 3.5f;
                p.size = 1.0f + rng.nextFloat() * 1.8f;
            }
            p.y += p.vy * dt;
            p.x += std::sin (time * p.freq * kTau + p.phase) * p.amp * dt;
        }
        for (auto& b : haze)
        {   // smoke from the crater, drifting up and to the right
            b.age += dt;
            if (b.age >= b.life) { b.age = 0.0f; b.size = 30.0f + rng.nextFloat() * 90.0f; b.phase = rng.nextFloat() * kTau; }
            const float t = b.age / b.life;
            b.x = sunC.x + t * w * 0.22f + std::sin (t * 4.0f + b.phase) * 20.0f;
            b.y = sunC.y - t * h * 0.28f;
        }
        nextBurst -= dt;
        if (nextBurst <= 0.0f)
        {   // the volcano throws up sparks
            for (int i = 0; i < 18; ++i)
            {
                Meteor m; m.x = sunC.x + (rng.nextFloat() - 0.5f) * sunR; m.y = sunC.y;
                m.vx = (rng.nextFloat() - 0.5f) * 140.0f; m.vy = -(90.0f + rng.nextFloat() * 160.0f);
                m.life = 1.6f + rng.nextFloat() * 1.4f; m.bright = 0.6f + rng.nextFloat() * 0.4f;
                meteors.push_back (m);
            }
            nextBurst = 7.0f + rng.nextFloat() * 10.0f;
        }
        for (auto& m : meteors) { m.age += dt; m.vy += 140.0f * dt; m.x += m.vx * dt; m.y += m.vy * dt; }
        meteors.erase (std::remove_if (meteors.begin(), meteors.end(), [this] (const Meteor& m) { return m.age > m.life || m.y > horizonY + 30.0f; }), meteors.end());
    }
}

// ======================================================================== drawing
void Ambient::drawSceneBack (juce::Graphics& g)
{
    if (isScene2()) { drawSceneBack2 (g); return; }
    const float w = (float) width, h = (float) height;
    if (kind == Kind::ocean)
    {
        for (auto& b : bokeh)
        {   // plankton glinting
            const float a = b.amp * (0.5f + 0.5f * std::sin (time * 0.9f + b.phase));
            g.setColour (C (0xffbff4ff).withAlpha (a * 0.6f));
            g.fillRect (b.x, b.y, b.size, b.size);
        }
        // fish, dark against the light; nearer ones bigger and darker
        std::vector<const Car*> order;
        for (auto& c : cars) order.push_back (&c);
        std::sort (order.begin(), order.end(), [] (const Car* a, const Car* b) { return a->depth < b->depth; });
        for (auto* c : order)
        {
            const float dir = c->vx > 0 ? 1.0f : -1.0f, len = c->size * 3.6f, ht = c->size * 1.3f;
            const float wag = std::sin (time * (3.0f + std::abs (c->vx) * 0.05f) + c->y) * 0.25f;
            const C body = C (0xff05202e).interpolatedWith (C (0xff010608), c->depth).withAlpha (0.45f + 0.5f * c->depth);
            g.setColour (body);
            g.fillEllipse (c->x - len * 0.5f, c->y - ht * 0.5f, len, ht);
            juce::Path tail;
            const float tx = c->x - dir * len * 0.45f;
            tail.addTriangle (tx, c->y, tx - dir * len * 0.35f, c->y - ht * (0.55f + wag), tx - dir * len * 0.35f, c->y + ht * (0.55f - wag));
            g.fillPath (tail);
            g.setColour (C (0xff7fd8f0).withAlpha (0.12f + 0.1f * (1.0f - c->depth)));
            g.drawLine (c->x - len * 0.35f, c->y - ht * 0.32f, c->x + len * 0.3f, c->y - ht * 0.32f, 0.8f);
        }
        for (auto& l : lights)
        {   // jellyfish: a bell that pulses, trailing tentacles
            const float pulse = std::sin (time * l.freq * kTau + l.phase);
            const float bw = 34.0f * (1.0f + 0.12f * pulse), bh = 22.0f * (1.0f - 0.1f * pulse);
            const auto c = l.r.getPosition();
            const C tint = l.tint == 0 ? C (0xffd2b0ff) : C (0xff9ff4ff);
            for (int k = 0; k < 5; ++k)
            {
                juce::Path t; t.startNewSubPath (c.x - bw * 0.35f + (float) k * bw * 0.175f, c.y + bh * 0.3f);
                for (int j = 1; j <= 8; ++j)
                    t.lineTo (c.x - bw * 0.35f + (float) k * bw * 0.175f + std::sin (time * 1.4f + (float) j * 0.7f + (float) k) * 4.0f, c.y + bh * 0.3f + (float) j * 9.0f);
                g.setColour (tint.withAlpha (0.25f));
                g.strokePath (t, juce::PathStrokeType (1.0f));
            }
            juce::Path bell;
            bell.addPieSegment (c.x - bw * 0.5f, c.y - bh * 0.5f, bw, bh * 1.6f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, 0.0f);
            g.setColour (tint.withAlpha (0.35f)); g.fillPath (bell);
            g.setColour (tint.withAlpha (0.7f)); g.strokePath (bell, juce::PathStrokeType (1.0f));
        }
    }
    else if (kind == Kind::desert)
    {   // the sun, low and sinking into the mesas (the strip covers its lower part)
        juce::ColourGradient sun (C (0xffffe9a0), 0.0f, sunC.y - sunR, C (0xffff5a3a), 0.0f, sunC.y + sunR, false);
        sun.addColour (0.5, C (0xffffa24a));
        g.setGradientFill (sun);
        g.fillEllipse (sunC.x - sunR, sunC.y - sunR, sunR * 2.0f, sunR * 2.0f);
        juce::ignoreUnused (w, h);
    }
}

void Ambient::drawSceneFront (juce::Graphics& g)
{
    if (isScene2()) { drawSceneFront2 (g); return; }
    const float w = (float) width, h = (float) height;
    if (kind == Kind::ocean)
    {
        static const juce::uint32 kelp[] = { 0xff0c3a2c, 0xff10483a, 0xff0a3040 };
        for (auto& s : strands)
        {   // kelp, swaying with the swell: thick at the root, thin at the tip (one shape, with its leaves)
            juce::Path shape;
            std::array<juce::Point<float>, 15> mid;
            for (int k = 0; k <= 14; ++k)
            {
                const float t = (float) k / 14.0f;
                const float sway = std::sin (time * 0.55f + s.phase + t * 2.4f) * s.len * 0.09f * t + std::sin (time * 1.3f + s.phase * 2.0f + t * 5.0f) * 3.0f * t;
                mid[(size_t) k] = { s.x + sway, s.base - s.len * t };
            }
            for (int k = 0; k <= 14; ++k)
            {
                const float half = s.width * 0.5f * (1.0f - 0.75f * (float) k / 14.0f);
                if (k == 0) shape.startNewSubPath (mid[0].x - half, mid[0].y); else shape.lineTo (mid[(size_t) k].x - half, mid[(size_t) k].y);
            }
            for (int k = 14; k >= 0; --k) shape.lineTo (mid[(size_t) k].x + s.width * 0.5f * (1.0f - 0.75f * (float) k / 14.0f), mid[(size_t) k].y);
            shape.closeSubPath();
            for (int k = 3; k <= 12; k += 3)
            {   // leaves
                const float side = (k % 2 == 0) ? 1.0f : -1.0f;
                const auto p = mid[(size_t) k];
                shape.addTriangle (p.x, p.y, p.x + side * s.width * 2.6f, p.y - 5.0f - s.width, p.x + side * s.width * 0.6f, p.y - 7.0f - s.width);
            }
            g.setColour (C (kelp[s.tint % 3]).withAlpha (0.92f));
            g.fillPath (shape);
        }
        for (auto& p : parts)
        {   // bubbles: see-through, with a glint
            g.setColour (C (0xffcff6ff).withAlpha (0.22f));
            g.fillEllipse (p.x - p.size, p.y - p.size, p.size * 2.0f, p.size * 2.0f);
            g.setColour (C (0xffffffff).withAlpha (0.6f));
            g.fillEllipse (p.x - p.size * 0.5f, p.y - p.size * 0.6f, p.size * 0.5f, p.size * 0.5f);
        }
    }
    else if (kind == Kind::desert)
    {
        const float vx = w * 0.42f, gh = h - horizonY;
        const float phase = std::fmod (time * 0.35f, 1.0f);
        // the centre line: dashes coming at you
        for (int k = 0; k < 16; ++k)
        {
            const float z0 = ((float) k + phase) / 16.0f, z1 = z0 + 0.022f;
            const float y0 = horizonY + gh * z0 * z0, y1 = juce::jmin (h, horizonY + gh * z1 * z1);
            const float wd = 0.6f + roadW * z0 * z0 * 0.025f;
            juce::Path d;
            d.startNewSubPath (vx - wd * 0.5f, y0); d.lineTo (vx + wd * 0.5f, y0); d.lineTo (vx + wd * 0.6f, y1); d.lineTo (vx - wd * 0.6f, y1); d.closeSubPath();
            g.setColour (C (0xffffd890).withAlpha (0.25f + 0.55f * z0));
            g.fillPath (d);
        }
        // telephone poles on the right, and the wire sagging between them
        const float pp = std::fmod (time * 0.12f, 1.0f);
        std::vector<juce::Point<float>> tops;
        for (int k = 0; k < 7; ++k)
        {
            const float z = ((float) k + pp) / 7.0f, zz = z * z;
            const float x = vx + roadW * zz * 1.45f, y = horizonY + gh * zz;
            const float ph = h * 0.55f * zz + 3.0f;
            g.setColour (C (0xff0e070c));
            g.drawLine (x, y, x, y - ph, 0.8f + 4.0f * zz);
            g.drawLine (x - ph * 0.1f, y - ph * 0.92f, x + ph * 0.1f, y - ph * 0.92f, 0.6f + 2.5f * zz);
            tops.push_back ({ x, y - ph * 0.92f });
        }
        std::sort (tops.begin(), tops.end(), [] (auto a, auto b) { return a.x < b.x; });
        tops.insert (tops.begin(), juce::Point<float> (vx, horizonY - 1.0f));
        g.setColour (C (0xff0e070c).withAlpha (0.85f));
        for (size_t i = 1; i < tops.size(); ++i)
        {
            juce::Path wire; wire.startNewSubPath (tops[i - 1]);
            const auto mid = (tops[i - 1] + tops[i]) * 0.5f + juce::Point<float> (0, (tops[i].x - tops[i - 1].x) * 0.06f);
            wire.quadraticTo (mid, tops[i]);
            g.strokePath (wire, juce::PathStrokeType (0.9f));
        }
        for (auto& c : cars)
        {   // two lights, spreading apart as they near
            const float zz = c.x * c.x;
            const float y = horizonY + gh * zz, x = vx + (c.tint == 0 ? 0.22f : -0.22f) * roadW * zz;
            const float apart = roadW * zz * 0.06f + 0.8f, d = 1.0f + 5.0f * zz;
            g.setColour (c.tint == 0 ? C (0xffff3a3a) : C (0xfffff6dc));
            g.fillEllipse (x - apart - d * 0.5f, y - d * 0.5f, d, d);
            g.fillEllipse (x + apart - d * 0.5f, y - d * 0.5f, d, d);
        }
    }
    else if (kind == Kind::lava)
    {
        for (auto& p : parts)
        {
            if (p.life <= 0) continue;
            const float t = p.age / p.life;
            g.setColour (C (0xffffd27a).interpolatedWith (C (0xffff4a10), t).withAlpha (juce::jlimit (0.0f, 1.0f, (1.0f - t) * juce::jmin (1.0f, t * 8.0f))));
            g.fillEllipse (p.x - p.size * 0.5f, p.y - p.size * 0.5f, p.size, p.size);
        }
        for (auto& m : meteors)
        {
            const float a = m.bright * (1.0f - m.age / m.life);
            g.setColour (C (0xffffc060).withAlpha (a));
            g.fillEllipse (m.x - 1.6f, m.y - 1.6f, 3.2f, 3.2f);
            g.setColour (C (0xffff6a1a).withAlpha (a * 0.5f));
            g.drawLine (m.x, m.y, m.x - m.vx * 0.05f, m.y - m.vy * 0.05f, 1.2f);
        }
    }
    else if (kind == Kind::street)
    {
        auto halo = [&g] (juce::Point<float> c, float r, C col, float a)
        {
            g.setGradientFill (juce::ColourGradient (col.withAlpha (a), c.x, c.y, col.withAlpha (0.0f), c.x + r, c.y, true));
            g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        };
        auto shine = [&g, this, h] (float x, float y0, float y1, float wd, C col, float a)
        {   // a light's long smear down the wet road, wavering as the rain hits it
            for (int k = 0; k < 3; ++k)
            {
                const float wob = std::sin (time * 2.3f + x * 0.05f + (float) k * 2.0f) * wd * 0.35f;
                g.setGradientFill (juce::ColourGradient (col.withAlpha (a), 0.0f, y0, col.withAlpha (0.0f), 0.0f, juce::jmin (h, y1), false));
                g.fillRect (x - wd * (0.5f - 0.15f * (float) k) + wob, y0, wd * (1.0f - 0.3f * (float) k), juce::jmin (h, y1) - y0);
            }
        };
        const float gh = h - horizonY;
        for (auto& l : lights)
        {
            const auto c = l.r.getCentre();
            if (l.type == 0)
            {
                const float zz = l.freq;
                halo (c, 14.0f + 90.0f * zz, C (0xffffc777), 0.32f);
                const float roadX = w * 0.5f + (c.x - w * 0.5f) * 0.72f, top = horizonY + gh * zz * 0.9f;
                shine (roadX, top, top + gh * 0.9f, 3.0f + 22.0f * zz, C (0xffffb35a), 0.16f + 0.1f * zz);
            }
            else
            {
                const float cyc = std::fmod (time * l.freq + l.phase, 1.0f);
                const float on = (cyc > 0.94f && std::sin (time * 55.0f + l.phase) > 0.0f) ? 0.3f : 1.0f;
                const C col = l.tint == 0 ? C (0xffff4fb0) : l.tint == 1 ? C (0xff4ff0ff) : C (0xffffb347);
                halo (c, 10.0f + l.r.getWidth() * 1.3f, col, 0.3f * on);
                const float roadX = w * 0.5f + (c.x - w * 0.5f) * 0.68f, top = juce::jmax (horizonY + 8.0f, c.y + (h - c.y) * 0.3f);
                shine (roadX, top, top + gh * 0.7f, 2.0f + l.r.getWidth() * 0.35f, col, 0.14f * on);
            }
        }
        for (auto& l : lights)
        {
            if (l.type == 0)
            {   // the lamp's head, lit
                g.setColour (C (0xfffff0c0).withAlpha (0.95f));
                g.fillRoundedRectangle (l.r, l.r.getHeight() * 0.5f);
                continue;
            }
            const float cyc = std::fmod (time * l.freq + l.phase, 1.0f);
            const float on = (cyc > 0.94f && std::sin (time * 55.0f + l.phase) > 0.0f) ? 0.3f : 0.95f;
            const C c = l.tint == 0 ? C (0xffff4fb0) : l.tint == 1 ? C (0xff4ff0ff) : C (0xffffb347);
            g.setColour (c.withAlpha (on * 0.25f)); g.fillRoundedRectangle (l.r.expanded (2.0f), 3.0f);
            g.setColour (c.withAlpha (on)); g.drawRoundedRectangle (l.r, 2.0f, 1.3f);
            g.setColour (c.withAlpha (on * 0.6f));
            g.fillRect (l.r.reduced (l.r.getWidth() * 0.2f, l.r.getHeight() * 0.38f));
        }
        for (auto& c : cars)
        {
            const float zz = c.x * c.x;
            const float y = horizonY + (h - horizonY) * zz, x = w * 0.5f + (c.tint == 0 ? 0.18f : -0.18f) * w * 0.9f * zz;
            const float apart = w * 0.05f * zz + 0.8f, d = 1.0f + 6.0f * zz;
            g.setColour (C (0xff07080d).withAlpha (0.85f));
            g.fillRoundedRectangle (x - apart * 1.5f, y - d * 2.2f, apart * 3.0f, d * 2.6f, d);
            g.setColour (c.tint == 0 ? C (0xffff3030) : C (0xfffff4d8));
            g.fillEllipse (x - apart - d * 0.5f, y - d * 0.5f, d, d);
            g.fillEllipse (x + apart - d * 0.5f, y - d * 0.5f, d, d);
        }
        for (auto& p : parts)
        {   // rain, catching the light
            g.setColour (C (0xffc8d8ff).withAlpha (0.12f + 0.25f * p.depth));
            const float k = p.size / p.vy;
            g.drawLine (p.x, p.y, p.x - p.vx * 0.3f * k, p.y - p.size, 0.6f + p.depth * 0.7f);
        }
        for (auto& r : ripples)
        {
            const float t = r.age / r.life, rr = 1.0f + r.maxR * t;
            g.setColour (C (0xffdde8ff).withAlpha (0.35f * (1.0f - t)));
            g.drawEllipse (r.x - rr, r.y - rr * 0.3f, rr * 2.0f, rr * 0.6f, 0.7f);
        }
    }
}
