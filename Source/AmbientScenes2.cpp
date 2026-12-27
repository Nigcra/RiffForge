// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

// Two more of 2.4.6's animated scenes, built and drawn like the others (AmbientScenes.cpp):
//   doom  - "doom is many things...": an iron castle on a crag under a green storm. A ring of runes
//           turns in the sky, green lightning breaks from it now and then, bolts of magic streak across
//           the sky and burst, leaving trails that fade; the windows flicker, ash falls and embers rise.
//   kaiju - "Minus Zero": a night sea in the rain. Something huge floats just under the surface: only
//           the jagged plates along its back show, rising and sinking, lit from inside by a blue light
//           that builds, flares and fades. On the far shore a city burns under a storm of gold lightning
//           that forks three ways; a small fishing boat rocks in front, its lantern swinging.
// The scenes only hint at where they come from: no characters, no logos.

#include "Ambient.h"

static constexpr float kTau2 = juce::MathConstants<float>::twoPi;
using C = juce::Colour;

namespace
{
    std::array<float, 3> rgbOf2 (C c, float a) { return { c.getFloatRed() * a, c.getFloatGreen() * a, c.getFloatBlue() * a }; }
    C mixOf3 (float t, C a, C b, C c, float mid)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        return t < mid ? a.interpolatedWith (b, t / mid) : b.interpolatedWith (c, (t - mid) / (1.0f - mid));
    }

    // Rune-like marks for the ring, drawn as strokes in a unit box (no font needed).
    struct Seg { float x0, y0, x1, y1; };
    const std::vector<std::vector<Seg>>& runeMarks()
    {
        static const std::vector<std::vector<Seg>> m {
            { { 0, -0.5f, 0, 0.5f }, { 0, -0.2f, 0.35f, -0.5f }, { 0, 0.05f, 0.35f, -0.25f } },
            { { 0, -0.5f, 0, 0.5f }, { 0, -0.4f, 0.32f, -0.12f }, { 0.32f, -0.12f, 0, 0.16f } },
            { { -0.3f, -0.5f, -0.3f, 0.5f }, { -0.3f, -0.5f, 0.3f, 0.5f }, { 0.3f, -0.5f, 0.3f, 0.5f } },
            { { -0.3f, 0.5f, 0, -0.5f }, { 0, -0.5f, 0.3f, 0.5f } },
            { { 0, -0.5f, 0, 0.5f }, { -0.3f, -0.2f, 0.3f, 0.2f } },
            { { 0.3f, -0.5f, -0.3f, 0 }, { -0.3f, 0, 0.3f, 0.5f } },
            { { 0, -0.5f, 0, 0.5f }, { -0.3f, -0.5f, 0, -0.18f }, { 0.3f, -0.5f, 0, -0.18f } },
            { { -0.3f, -0.3f, 0.3f, 0.3f }, { 0.3f, -0.3f, -0.3f, 0.3f }, { 0, -0.5f, 0, 0.5f } },
            { { -0.25f, -0.5f, -0.25f, 0.5f }, { -0.25f, -0.5f, 0.25f, -0.25f }, { 0.25f, -0.25f, -0.25f, 0 } },
        };
        return m;
    }

    // The plates along the back (Minus Zero): leaf-shaped with jagged lobes, base at v = 0, tip at v = 1.
    const std::vector<juce::Point<float>>& plateOutline()
    {
        static const std::vector<juce::Point<float>> pts = []
        {
            const std::vector<juce::Point<float>> left { { -0.26f, 0 }, { -0.36f, 0.16f }, { -0.27f, 0.2f }, { -0.5f, 0.4f }, { -0.34f, 0.45f },
                                                         { -0.45f, 0.64f }, { -0.26f, 0.66f }, { -0.24f, 0.84f }, { -0.09f, 0.85f }, { 0.02f, 1.0f } };
            std::vector<juce::Point<float>> all = left;
            for (int i = (int) left.size() - 2; i >= 0; --i) all.push_back ({ -left[(size_t) i].x * 0.92f + 0.03f, left[(size_t) i].y * 0.97f });
            return all;
        }();
        return pts;
    }
    // the plates' places along the back (x as a share of the width, height and width at 1000 px tall)
    struct PlateSpec { float x, h, w; };
    constexpr PlateSpec kPlates[] { { 0.5625f, 40, 40 }, { 0.597f, 75, 52 }, { 0.634f, 115, 64 }, { 0.675f, 150, 74 },
                                    { 0.7175f, 135, 70 }, { 0.756f, 100, 60 }, { 0.79f, 65, 48 }, { 0.82f, 38, 36 } };
}

juce::Point<float> Ambient::blastAt (const Blast& b, float age) const
{
    const float a = b.angle + b.curve * age;
    return { b.x + std::cos (a) * b.speed * age, b.y + std::sin (a) * b.speed * age * 0.7f };
}

float Ambient::glowCycle() const
{   // 0.35 at rest, building up over most of the cycle, a flare, then fading back
    const float p = std::fmod (time, 8.0f) / 8.0f;
    if (p < 0.7f) return 0.35f + 0.45f * (p / 0.7f) * (p / 0.7f);
    if (p < 0.8f) return 0.8f + 0.6f * std::sin ((p - 0.7f) / 0.1f * juce::MathConstants<float>::pi);
    return 0.8f - 0.45f * (p - 0.8f) / 0.2f;
}

// ======================================================================== building
void Ambient::buildScene2()
{
    const float w = (float) width, h = (float) height, sc = h / 1000.0f;
    const int area = width * height;
    blasts.clear(); bokeh.clear();

    if (kind == Kind::doom)
    {
        sunC = { w * 0.656f, h * 0.30f };     // (the ring)
        sunR = h * 0.23f;
        makeStars (juce::jlimit (20, 80, area / 22000), h * 0.6f, 4.0f);
        for (auto& s : stars) { s.bright *= 0.35f; s.tint = 1; }
        // the castle on its crag, then the hill running off both ways
        const float cx0 = w * 0.18f;
        auto X = [&] (float mx) { return cx0 + (mx - 300.0f) * sc; };
        stripY = h * 0.15f;
        const int sh = juce::jmax (1, height - (int) stripY);
        strip = juce::Image (juce::Image::ARGB, width, sh, true);
        juce::Graphics g (strip);
        g.addTransform (juce::AffineTransform::translation (0, -stripY));
        juce::Path hill;
        hill.startNewSubPath (0, h + 2); hill.lineTo (0, h * 0.76f);
        hill.quadraticTo (w * 0.08f, h * 0.73f, X (330), h * 0.61f);
        hill.lineTo (X (470), h * 0.60f);
        hill.quadraticTo (X (560), h * 0.63f, X (640), h * 0.66f);
        hill.quadraticTo (w * 0.55f, h * 0.76f, w * 0.68f, h * 0.80f);
        hill.quadraticTo (w * 0.84f, h * 0.83f, w, h * 0.80f);
        hill.lineTo (w, h + 2); hill.closeSubPath();
        const C body (0xff030504);
        g.setColour (body); g.fillPath (hill);
        struct Tower { float x, top, wd; };
        const Tower towers[] { { 300, 330, 70 }, { 372, 250, 46 }, { 430, 360, 90 }, { 515, 290, 52 }, { 575, 400, 60 } };
        const float foot = h * 0.70f;     // (well down into the hill: no gap under any tower)
        g.fillRect (X (290), 450 * sc, 350 * sc, foot - 450 * sc);   // the wall
        for (float mx = 290; mx < 640; mx += 22) g.fillRect (X (mx), 438 * sc, 12 * sc, 14 * sc);
        for (auto& t : towers)
        {
            g.fillRect (X (t.x), t.top * sc, t.wd * sc, foot - t.top * sc);
            juce::Path roof;
            roof.addTriangle (X (t.x - 8), t.top * sc, X (t.x + t.wd * 0.5f), (t.top - 90) * sc, X (t.x + t.wd + 8), t.top * sc);
            g.fillPath (roof);
            // windows: lit live, so they can flicker
            for (float y = t.top + 30; y < 600; y += 55)
                if (rng.nextFloat() < 0.7f)
                {
                    Light l; l.r = { X (t.x + t.wd * 0.5f - 4), y * sc, 8 * sc, 16 * sc };
                    l.phase = rng.nextFloat() * kTau2; l.freq = 0.3f + rng.nextFloat() * 1.2f;
                    lights.push_back (l);
                }
        }
        // drifting cloud, falling ash and rising embers
        haze.clear();
        for (int i = 0; i < 16; ++i)
        {
            P b; b.x = rng.nextFloat() * w; b.y = rng.nextFloat() * h * 0.55f; b.size = (80.0f + rng.nextFloat() * 160.0f) * sc;
            b.amp = 0.10f + rng.nextFloat() * 0.12f; b.vx = 6.0f + rng.nextFloat() * 10.0f;
            haze.push_back (b);
        }
        for (int i = 0; i < 10; ++i)
        {   // fog along the hill
            P b; b.x = rng.nextFloat() * w; b.y = h * (0.8f + rng.nextFloat() * 0.16f); b.size = (120.0f + rng.nextFloat() * 200.0f) * sc;
            b.phase = rng.nextFloat() * kTau2; b.vx = rng.nextBool() ? 1.0f : -1.0f; b.ember = true;
            haze.push_back (b);
        }
        parts.resize ((size_t) juce::jlimit (80, 320, area / 5000));
        for (auto& p : parts)
        {
            p = {};
            p.x = rng.nextFloat() * w; p.y = rng.nextFloat() * h;
            p.ember = rng.nextFloat() < 0.25f;
            p.vy = (p.ember ? -1.0f : 1.0f) * (14.0f + rng.nextFloat() * 40.0f) * sc;
            p.size = 1.0f + rng.nextFloat() * 2.2f; p.amp = 0.2f + rng.nextFloat() * 0.5f; p.phase = rng.nextFloat() * kTau2;
        }
        nextStrike = 3.0f + rng.nextFloat() * 3.0f;
        nextBlast = 0.4f;
    }
    else if (kind == Kind::kaiju)
    {
        horizonY = h * 0.56f;
        sunC = { w * 0.675f, horizonY };      // (the light under the sea)
        makeStars (0, 0, 1);
        // the city on the far shore, broken and burning
        stripY = horizonY - h * 0.13f;
        // (the strip runs to the bottom, as frosted panels expect; only its top holds the city)
        const int sh = juce::jmax (1, (int) (horizonY - stripY) + 2);
        strip = juce::Image (juce::Image::ARGB, width, juce::jmax (1, height - (int) stripY), true);
        {
            juce::Graphics g (strip);
            juce::Path city; city.startNewSubPath (0, (float) sh);
            for (float x = 0; x < w * 0.39f;)
            {
                const float bw = (20.0f + rng.nextFloat() * 45.0f) * sc, bh = (20.0f + rng.nextFloat() * 90.0f) * sc;
                const float base = (float) sh - 2.0f;
                city.lineTo (x, base - bh);
                city.lineTo (x + bw * 0.3f, base - bh + (rng.nextFloat() < 0.5f ? 12.0f * sc : 0.0f));   // (broken tops)
                city.lineTo (x + bw * 0.6f, base - bh - (rng.nextFloat() < 0.4f ? 18.0f * sc : 0.0f));
                city.lineTo (x + bw, base - bh * 0.8f);
                // fires behind it, live
                if (rng.nextFloat() < 0.8f)
                    for (int k = 0; k < 2; ++k)
                    {
                        Light l; l.r = { x + rng.nextFloat() * bw, stripY + base - bh * (0.85f + rng.nextFloat() * 0.25f), (14.0f + rng.nextFloat() * 24.0f) * sc, 0 };
                        l.phase = rng.nextFloat() * kTau2; l.freq = 5.0f + rng.nextFloat() * 6.0f;
                        lights.push_back (l);
                    }
                x += bw;
            }
            city.lineTo (w * 0.39f + 20 * sc, (float) sh - 4.0f); city.lineTo (w * 0.39f + 20 * sc, (float) sh); city.closeSubPath();
            g.setColour (C (0xff0b0d11)); g.fillPath (city);
        }
        // smoke rising from it
        haze.clear();
        for (int i = 0; i < 18; ++i) { P b; b.age = (float) i * 0.6f; b.life = 11.0f; b.x = w * (0.04f + rng.nextFloat() * 0.33f); haze.push_back (b); }
        // the plates: three rows (two smaller behind and either side), each with its own phase along the back
        strands.clear();
        for (int row = 0; row < 3; ++row)
            for (int i = 0; i < (int) std::size (kPlates); ++i)
            {
                const auto& k = kPlates[i];
                const float scale = row == 2 ? 1.0f : 0.62f;
                Strand st; st.x = w * k.x + (row == 0 ? -22.0f : row == 1 ? 22.0f : 0.0f) * sc;
                st.len = k.h * sc * scale * 1.15f; st.width = k.w * sc * scale * 1.44f;
                st.phase = (float) i * 0.35f; st.tint = row;
                strands.push_back (st);
            }
        // waves: short streaks, wider and slower near you
        for (int i = 0; i < juce::jlimit (300, 900, area / 1800); ++i)
        {
            P b; b.y = horizonY + std::pow (rng.nextFloat(), 1.6f) * (h - horizonY);
            b.depth = (b.y - horizonY) / (h - horizonY); b.x = rng.nextFloat() * w; b.phase = rng.nextFloat() * kTau2; b.vy = (rng.nextFloat() - 0.5f) * 2.0f;
            bokeh.push_back (b);
        }
        parts.resize ((size_t) juce::jlimit (90, 360, area / 4500));
        for (auto& p : parts) spawnDrop (p, true);
        nextStrike = 1.0f + rng.nextFloat() * 1.5f;
    }
}

juce::Colour Ambient::sceneSky2 (float y) const
{
    const float h = (float) juce::jmax (1, height);
    if (kind == Kind::doom) return mixOf3 (y / h, C (0xff05110b), C (0xff102a1d), C (0xff050806), 0.55f);
    if (y < horizonY) return mixOf3 (y / juce::jmax (1.0f, horizonY), C (0xff07090d), C (0xff1a2029), C (0xff2a323c), 0.6f);
    return C (0xff1b2633).interpolatedWith (C (0xff030507), (y - horizonY) / juce::jmax (1.0f, h - horizonY));
}

// ======================================================================== light that stays put
void Ambient::addSceneBase2 (bool frosted)
{
    const float s = loScale, w = (float) width, h = (float) height;
    auto glow = [&] (float x, float y, float r, C c, float a) { const auto k = rgbOf2 (c, a); splat (x * s, y * s, r * s, k[0], k[1], k[2]); };
    if (kind == Kind::doom)
    {
        glow (w * 0.5f, h * 0.85f, w * 0.5f, C (0xff1f5a3a), 0.18f);       // green haze over the land
        if (frosted) glow (sunC.x, sunC.y, sunR, C (0xff3dff8a), 0.35f);
    }
    else
    {
        juce::Random r (77);
        for (int i = 0; i < 60; ++i)
        {   // heavy cloud
            const float x = r.nextFloat() * w, y = r.nextFloat() * horizonY * 0.9f, rad = (70.0f + r.nextFloat() * 200.0f) * h / 1000.0f;
            glow (x, y, rad, C (0xff464e5a), 0.06f + r.nextFloat() * 0.08f);
        }
    }
}

// ======================================================================== light that moves
void Ambient::addSceneSoft2 (bool frosted)
{
    const float s = loScale, w = (float) width, h = (float) height;
    const float bright = frosted ? 1.3f : 1.0f;
    auto glow = [&] (float x, float y, float r, C c, float a) { const auto k = rgbOf2 (c, a); splat (x * s, y * s, r * s, k[0], k[1], k[2]); };
    if (kind == Kind::doom)
    {
        const float flash = boltActive ? boltBrightness() : 0.0f;
        for (auto& b : haze)
        {
            if (b.ember)
            {   // fog, drifting to and fro along the hill
                const float x = b.x + b.vx * std::sin (time * 0.25f + b.phase) * 60.0f;
                glow (x, b.y, b.size, C (0xff3c8c5a), 0.08f * bright);
                continue;
            }
            const C c = C (0xff28382f).interpolatedWith (C (0xff6fd89a), flash * 0.6f);
            glow (b.x, b.y, b.size, c, b.amp * bright * (1.0f + flash));
        }
        // the ring's light, breathing
        const float pulse = 0.75f + 0.25f * std::sin (time * 1.5f) + flash * 0.4f;
        glow (sunC.x, sunC.y, sunR * 1.65f, C (0xff50ff8c), 0.20f * pulse * bright);
        // magic thrown across the sky: a bright head, a trail fading behind it, a burst where it ends
        for (auto& b : blasts)
        {
            const float fly = juce::jmin (b.age, b.life);
            const float fade = b.age > b.life ? 1.0f - (b.age - b.life) / 0.8f : 1.0f;
            for (int k = 0; k < 10; ++k)
            {
                const float u = fly - (float) k * 0.07f;
                if (u < 0) break;
                const auto p = blastAt (b, u);
                const float t = 1.0f - (float) k / 10.0f;
                glow (p.x, p.y, (8.0f + 20.0f * t) * h / 1000.0f, C (0xff50ff8c), 0.30f * t * fade * (b.age > b.life ? 0.5f : 1.0f) * bright);
            }
            if (b.age > b.life)
            {
                const float e = (b.age - b.life) / 0.8f;
                const auto p = blastAt (b, b.life);
                glow (p.x, p.y, (30.0f + 90.0f * e) * h / 1000.0f, C (0xff6cff9c), 0.45f * (1.0f - e) * bright);
            }
        }
        if (flash > 0) glow (sunC.x, h * 0.4f, w * 0.6f, C (0xff8cffb4), 0.12f * flash);
        if (frosted)
            for (auto& l : lights) glow (l.r.getCentreX(), l.r.getCentreY(), 10.0f, C (0xff5aff8c), 0.5f);
    }
    else
    {
        const float a = glowCycle(), flare = juce::jmax (0.0f, a - 0.8f) / 0.6f;
        const float sc = h / 1000.0f;
        // the city burning: firelight on the smoke and the sky, gold flashes from the storm
        const float flick = 0.42f + 0.06f * std::sin (time * 7.0f) + 0.04f * std::sin (time * 17.0f);
        glow (w * 0.19f, horizonY, w * 0.27f, C (0xffff7820), flick * bright);
        const float flash = boltActive ? boltBrightness() : 0.0f;
        if (flash > 0) glow (w * 0.2f, h * 0.15f, w * 0.33f, C (0xffffc83c), 0.45f * flash);
        for (auto& b : haze)
        {
            const float t = b.age / b.life;
            if (t <= 0 || t >= 1) continue;
            const C c = C (0xff8a4a22).interpolatedWith (C (0xff2c3036), juce::jmin (1.0f, t * 2.5f));
            glow (b.x + t * w * 0.05f + std::sin (t * 5.0f + b.x) * 14.0f, horizonY - h * 0.08f - t * h * 0.42f, (20.0f + 140.0f * t) * sc, c,
                  0.22f * (1.0f - t) * juce::jmin (1.0f, t * 6.0f) * (1.0f + flash));
        }
        // the light under the sea, the water lit around it, and its long reflection toward you
        glow (sunC.x, horizonY, (520.0f + 200.0f * flare) * sc, C (0xff3c8cdc), 0.35f * a * bright);
        glow (sunC.x, horizonY + 90.0f * sc, 340.0f * sc, C (0xff50c8ff), 0.30f * a * bright);
        const auto k = rgbOf2 (C (0xff6ec8ff), 0.22f * a * bright);
        lineSplat ({ sunC.x * s, horizonY * s }, { sunC.x * s, h * s }, (70.0f + 30.0f * flare) * sc * s, k[0], k[1], k[2]);
        // each plate glows from inside
        for (auto& st : strands)
            if (st.tint == 2) glow (st.x, horizonY - st.len * 0.4f, st.width * 1.2f, C (0xff7ad8ff), 0.25f * a * bright);
        if (flare > 0) glow (w * 0.5f, h * 0.5f, w * 0.7f, C (0xff78c8ff), 0.06f * flare);
        if (frosted)
            for (auto& l : lights) glow (l.r.getX(), l.r.getY(), l.r.getWidth(), C (0xffffa040), 0.5f);
    }
}

// ======================================================================== moving things
void Ambient::stepScene2 (float dt)
{
    const float w = (float) width, h = (float) height, sc = h / 1000.0f;
    // lightning: green from the ring, or gold over the burning city, forking three ways
    nextStrike -= dt;
    if (boltActive) { bolt.age += dt; if (bolt.age > bolt.life) boltActive = false; }
    if (nextStrike <= 0.0f && ! boltActive)
    {
        bolt = {}; bolt.life = 0.45f;
        auto jag = [&] (juce::Point<float> p, float dir, float stepY, int steps, float spread)
        {
            std::vector<juce::Point<float>> l { p };
            for (int i = 0; i < steps; ++i) { p += { dir * spread * 0.3f + (rng.nextFloat() - 0.5f) * spread, stepY * (0.8f + rng.nextFloat() * 0.5f) }; l.push_back (p); }
            return l;
        };
        if (kind == Kind::doom)
        {
            const float a = 0.3f + rng.nextFloat() * 2.5f;   // (from the lower half of the ring)
            const juce::Point<float> from (sunC.x + std::cos (a) * sunR, sunC.y + std::sin (a) * sunR);
            bolt.lines.push_back (jag (from, 0, (h * 0.66f - from.y) / 14.0f, 14, 60.0f * sc));
            nextStrike = 5.0f + rng.nextFloat() * 5.0f;
        }
        else
        {
            const float x = w * (0.06f + rng.nextFloat() * 0.28f);
            auto main = jag ({ x, h * 0.04f }, 0, 28.0f * sc, (int) ((horizonY - h * 0.13f) / (28.0f * sc)), 50.0f * sc);
            for (int k = 0; k < 3; ++k)
            {   // three forks off the main bolt
                const auto start = main[juce::jmin (main.size() - 1, (size_t) (3 + k * 2))];
                bolt.lines.push_back (jag (start, (float) (k - 1), 22.0f * sc, 7, 34.0f * sc));
            }
            bolt.lines.insert (bolt.lines.begin(), main);
            nextStrike = 1.2f + rng.nextFloat() * 2.6f;
        }
        boltActive = true;
    }

    if (kind == Kind::doom)
    {
        for (auto& b : haze) if (! b.ember) { b.x += b.vx * dt; if (b.x - b.size > w) b.x = -b.size; }
        for (auto& p : parts)
        {
            p.y += p.vy * dt;
            p.x += std::sin (time * 1.5f + p.phase) * 12.0f * dt;
            if (p.y > h + 4) p.y = -4; else if (p.y < -4) p.y = h + 4;
        }
        nextBlast -= dt;
        if (nextBlast <= 0.0f && blasts.size() < 6)
        {
            Blast b; b.x = w * (0.1f + rng.nextFloat() * 0.8f); b.y = h * (0.1f + rng.nextFloat() * 0.45f);
            b.angle = rng.nextFloat() * kTau2; b.speed = (250.0f + rng.nextFloat() * 250.0f) * sc; b.curve = (rng.nextFloat() - 0.5f) * 1.2f;
            b.life = 0.9f + rng.nextFloat() * 0.4f;
            blasts.push_back (b);
            nextBlast = 0.4f + rng.nextFloat() * 1.0f;
        }
        for (auto& b : blasts) b.age += dt;
        blasts.erase (std::remove_if (blasts.begin(), blasts.end(), [] (const Blast& b) { return b.age > b.life + 0.8f; }), blasts.end());
    }
    else
    {
        for (auto& b : haze) { b.age += dt; if (b.age >= b.life) { b.age = 0.0f; b.x = w * (0.04f + rng.nextFloat() * 0.33f); } }
        for (auto& b : bokeh) { b.x += (8.0f + b.depth * 30.0f) * sc * dt; if (b.x > w + 80) b.x = -80; }
        for (auto& p : parts)
        {
            p.y += p.vy * dt; p.x -= p.vx * dt * 0.3f;
            if (p.y > p.life) spawnDrop (p, false);
        }
    }
}

// ======================================================================== drawing
void Ambient::drawSceneBack2 (juce::Graphics& g)
{
    const float h = (float) height, sc = h / 1000.0f;
    auto drawBolt = [&] (C core, C halo, float wd)
    {
        if (! boltActive) return;
        const float a = boltBrightness();
        for (size_t i = 0; i < bolt.lines.size(); ++i)
        {
            juce::Path p; p.startNewSubPath (bolt.lines[i][0]);
            for (auto& q : bolt.lines[i]) p.lineTo (q);
            const float k = i == 0 ? 1.0f : 0.6f;
            g.setColour (halo.withAlpha (0.25f * a)); g.strokePath (p, juce::PathStrokeType (wd * 3.5f * k));
            g.setColour (core.withAlpha (a)); g.strokePath (p, juce::PathStrokeType (wd * k));
        }
    };
    if (kind == Kind::doom)
    {
        const float flash = boltActive ? boltBrightness() : 0.0f;
        const float pulse = juce::jmin (1.0f, 0.75f + 0.25f * std::sin (time * 1.5f) + flash * 0.4f);
        const C line (0xff78ffaa);
        // the rings and, between them, a six-pointed star turning one way and the runes the other
        for (auto [r, wd] : { std::pair { 1.0f, 3.0f }, { 0.89f, 1.5f }, { 0.65f, 2.0f }, { 0.41f, 1.5f } })
        {
            g.setColour (line.withAlpha (0.18f * pulse)); g.drawEllipse (sunC.x - sunR * r, sunC.y - sunR * r, sunR * r * 2, sunR * r * 2, wd * 4.0f * sc);
            g.setColour (line.withAlpha (0.75f * pulse)); g.drawEllipse (sunC.x - sunR * r, sunC.y - sunR * r, sunR * r * 2, sunR * r * 2, wd * sc);
        }
        const float a1 = time * 0.26f, a2 = -time * 0.13f;
        g.setColour (line.withAlpha (0.7f * pulse));
        for (int k = 0; k < 2; ++k)
        {
            juce::Path tri;
            for (int i = 0; i < 3; ++i)
            {
                const float a = (float) i / 3.0f * kTau2 + (float) k * kTau2 / 6.0f - kTau2 * 0.25f + a1;
                const juce::Point<float> p (sunC.x + sunR * 0.65f * std::cos (a), sunC.y + sunR * 0.65f * std::sin (a));
                if (i == 0) tri.startNewSubPath (p); else tri.lineTo (p);
            }
            tri.closeSubPath();
            g.strokePath (tri, juce::PathStrokeType (1.6f * sc));
        }
        const auto& marks = runeMarks();
        const float rr = sunR * 0.945f, size = sunR * 0.075f;
        g.setColour (C (0xff96ffbe).withAlpha (0.85f * pulse));
        for (int i = 0; i < 36; ++i)
        {
            const float a = (float) i / 36.0f * kTau2 + a2;
            const auto t = juce::AffineTransform::rotation (a + kTau2 * 0.25f).translated (sunC.x + rr * std::cos (a), sunC.y + rr * std::sin (a));
            juce::Path p;
            for (auto& sg : marks[(size_t) (i * 7 % (int) marks.size())]) { p.startNewSubPath (sg.x0 * size, sg.y0 * size); p.lineTo (sg.x1 * size, sg.y1 * size); }
            g.strokePath (p, juce::PathStrokeType (1.3f * sc), t);
        }
        drawBolt (C (0xffd2ffe0), C (0xff3dff8a), 3.0f * sc);
        for (auto& b : blasts)
            if (b.age < b.life)
            {   // the head of each bolt of magic, crisp
                const auto p = blastAt (b, b.age);
                const float r = 7.0f * sc;
                g.setColour (C (0xffe6ffee).withAlpha (0.95f)); g.fillEllipse (p.x - r, p.y - r, r * 2, r * 2);
                const auto q = blastAt (b, juce::jmax (0.0f, b.age - 0.12f));
                g.setColour (C (0xff9effc4).withAlpha (0.6f)); g.drawLine (q.x, q.y, p.x, p.y, r * 1.2f);
            }
    }
    else
    {
        drawBolt (C (0xffffe28a), C (0xffffc83c), 3.5f * sc);
        for (auto& l : lights)
        {   // fires behind the broken buildings
            const float fh = l.r.getWidth() * (1.0f + 0.45f * std::sin (time * l.freq + l.phase) + 0.25f * std::sin (time * l.freq * 2.6f + l.phase * 2.0f));
            const float x = l.r.getX(), y = l.r.getY();
            g.setColour (C (0xffff6a14).withAlpha (0.55f)); g.fillEllipse (x - fh * 0.45f, y - fh * 1.3f, fh * 0.9f, fh * 1.8f);
            g.setColour (C (0xffffd27a).withAlpha (0.8f)); g.fillEllipse (x - fh * 0.2f, y - fh * 0.7f, fh * 0.4f, fh * 0.9f);
        }
    }
}

void Ambient::drawSceneFront2 (juce::Graphics& g)
{
    const float w = (float) width, h = (float) height, sc = h / 1000.0f;
    if (kind == Kind::doom)
    {
        for (auto& l : lights)
        {   // windows, flickering
            const float a = 0.55f + 0.35f * std::sin (time * l.freq * kTau2 + l.phase) * (0.7f + 0.3f * std::sin (time * 11.0f + l.phase));
            g.setColour (C (0xff3dff8a).withAlpha (a * 0.3f)); g.fillRect (l.r.expanded (3.0f * sc));
            g.setColour (C (0xff5aff8c).withAlpha (a)); g.fillRect (l.r);
        }
        for (auto& p : parts)
        {
            const float x = p.x + std::sin (time * 1.5f + p.phase) * 6.0f;
            g.setColour (p.ember ? C (0xff6eff9e).withAlpha (p.amp) : C (0xffaab4af).withAlpha (p.amp * 0.6f));
            g.fillRect (x, p.y, p.size, p.size);
        }
        return;
    }
    // Minus Zero
    const float a = glowCycle(), flare = juce::jmax (0.0f, a - 0.8f) / 0.6f;
    const auto& outline = plateOutline();
    for (int row : { 0, 1, 2 })        // (the two back rows first)
        for (auto& st : strands)
        {
            if (st.tint != row) continue;
            const float bri = row == 2 ? 1.0f : 0.55f;
            const float lv = juce::jlimit (0.0f, 1.0f, (a * 1.1f - std::abs (st.phase / 0.35f - 3.5f) * 0.05f + flare * 0.3f) * bri);
            const float bob = std::sin (time * kTau2 / 6.0f - st.phase) * 14.0f * sc;   // floating: rising and sinking, a wave along the back
            const float base = horizonY + 2.0f * sc, hh = juce::jmax (4.0f, st.len + bob + 8.0f * sc), top = base - hh;
            juce::Path p;
            for (size_t i = 0; i < outline.size(); ++i)
            {
                const auto& q = outline[i];
                const juce::Point<float> pt (st.x + q.x * st.width + q.y * hh * 0.1f, base - q.y * hh);
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            p.closeSubPath();
            juce::ColourGradient grad (C::fromFloatRGBA ((150 + 100 * lv) / 255.0f, (210 + 45 * lv) / 255.0f, 1.0f, 1.0f), 0, top,
                                       C (0xff08182a), 0, base, false);
            grad.addColour (0.4, C::fromFloatRGBA ((30 + 60 * lv) / 255.0f, (100 + 90 * lv) / 255.0f, (200 + 55 * lv) / 255.0f, 1.0f));
            g.setGradientFill (grad); g.fillPath (p);
            g.setColour (C (0xffc8f0ff).withAlpha (0.25f + 0.5f * lv)); g.strokePath (p, juce::PathStrokeType (1.2f * sc));
        }
    // foam where they break the surface
    for (auto& st : strands)
        if (st.tint == 2)
        {
            const float f = 0.2f + 0.15f * std::sin (time * 3.0f + st.phase * 3.0f);
            g.setColour (C (0xffd2ebff).withAlpha (f)); g.fillEllipse (st.x - st.width * 0.6f, horizonY - 2.0f * sc, st.width * 1.2f, 7.0f * sc);
        }
    // waves, catching the light near it
    for (auto& b : bokeh)
    {
        const float len = (6.0f + b.depth * 70.0f) * sc, y = b.y + std::sin (time * 2.0f + b.phase) * 2.0f * (1.0f + b.depth * 3.0f) * sc;
        const float near = juce::jmax (0.0f, 1.0f - std::abs (b.x - sunC.x) / (w * 0.37f)) * (1.0f - b.depth * 0.6f) * a;
        g.setColour (near > 0.15f ? C (0xff78d2ff).withAlpha (juce::jmin (1.0f, 0.12f + near * 0.6f)) : C (0xff96a5b4).withAlpha (0.05f + b.depth * 0.12f));
        g.fillRect (b.x, y, len, (0.6f + b.depth * 1.6f) * sc);   // (a thin rectangle: far cheaper than a line)
    }
    // the fishing boat, rocking; its lantern swinging
    {
        const float rock = std::sin (time * 1.4f) * 0.03f, bob = std::sin (time * 2.8f) * 4.0f * sc;
        const auto t = juce::AffineTransform::scale (sc).rotated (rock).translated (w * 0.26f, h * 0.8f + bob);
        const C dark (0xff050607);
        juce::Path hull;
        hull.startNewSubPath (-150, -20); hull.lineTo (170, -30); hull.lineTo (130, 18); hull.lineTo (-120, 22); hull.closeSubPath();
        hull.addRectangle (-40, -110, 70, 85);
        hull.addRectangle (60, -200, 6, 175);
        g.setColour (dark); g.fillPath (hull, t);
        juce::Path rig; rig.startNewSubPath (63, -200); rig.lineTo (165, -32);
        const float sw = std::sin (time * 1.4f + 1.0f) * 8.0f;
        rig.startNewSubPath (40, -140); rig.lineTo (40 + sw, -126);
        g.strokePath (rig, juce::PathStrokeType (2.0f), t);
        juce::Path lamp; lamp.addEllipse (34 + sw, -126, 12, 12);
        juce::Path win; win.addRectangle (-28, -92, 10, 12);
        g.setColour (C (0xffffb860).withAlpha (0.3f)); g.fillPath (lamp, juce::AffineTransform::scale (2.2f, 2.2f, 40 + sw, -120).followedBy (t));
        g.setColour (C (0xffffc878).withAlpha (0.95f)); g.fillPath (lamp, t); g.fillPath (win, t);
    }
    // rain
    juce::Path rain;   // (one path for every drop: one fill instead of hundreds)
    for (auto& p : parts) { rain.startNewSubPath (p.x, p.y); rain.lineTo (p.x - 6.0f * sc, p.y + 22.0f * sc); }
    g.setColour (C (0xffbecddc).withAlpha (0.22f));
    g.strokePath (rain, juce::PathStrokeType (1.0f));
}
