// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DrumTranscriber.h"

namespace DrumTranscriber
{
namespace
{
constexpr int fftOrder = 11, fftSize = 1 << fftOrder, hop = 256, numBands = 40;

struct Bands
{
    std::vector<std::vector<std::pair<int, float>>> bins;   // per band: (bin, weight)
    std::array<float, numBands> centre {};

    explicit Bands (double sr)
    {
        const double lo = 30.0, hi = juce::jmin (16000.0, sr * 0.45);
        bins.resize (numBands);
        const int numBins = fftSize / 2 + 1;
        for (int b = 0; b < numBands; ++b)
        {
            const double e0 = lo * std::pow (hi / lo, (double) b / numBands), e1 = lo * std::pow (hi / lo, (double) (b + 1) / numBands);
            centre[(size_t) b] = (float) std::sqrt (e0 * e1);
            for (int k = 0; k < numBins; ++k)
            {
                const double f = k * sr / fftSize;
                if (f >= e0 && f < e1) bins[(size_t) b].push_back ({ k, 1.0f });
            }
            if (bins[(size_t) b].empty())   // narrower than a bin: the one nearest its lower edge
                bins[(size_t) b].push_back ({ juce::jlimit (0, numBins - 1, (int) std::lround (e0 * fftSize / sr)), 1.0f });
            for (auto& [k, w] : bins[(size_t) b]) w = 1.0f / (float) bins[(size_t) b].size();
        }
    }
};

using Frame = std::array<float, numBands>;

// Band magnitudes, one frame per hop; frame i is centred on sample i * hop.
std::vector<Frame> spectrum (const float* x, int n, const Bands& bands)
{
    juce::dsp::FFT fft (fftOrder);
    juce::dsp::WindowingFunction<float> window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<float> buf ((size_t) fftSize * 2);
    std::vector<Frame> out;
    const int frames = n / hop + 1;
    out.reserve ((size_t) frames);
    for (int i = 0; i < frames; ++i)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        const int start = i * hop - fftSize / 2;
        for (int k = 0; k < fftSize; ++k)
            if (const int s = start + k; s >= 0 && s < n) buf[(size_t) k] = x[s];
        window.multiplyWithWindowingTable (buf.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        Frame f {};
        for (int b = 0; b < numBands; ++b)
        {
            float s = 0;
            for (auto& [k, w] : bands.bins[(size_t) b]) s += buf[(size_t) k] * w;
            f[(size_t) b] = s;
        }
        out.push_back (f);
    }
    return out;
}

float median (std::vector<float> v)
{
    if (v.empty()) return 0;
    const auto mid = v.begin() + (long) (v.size() / 2);
    std::nth_element (v.begin(), mid, v.end());
    return *mid;
}

// Frames where something starts: peaks of the summed rise in (log) energy across the bands.
std::vector<int> onsets (const std::vector<Frame>& B)
{
    const int n = (int) B.size();
    std::vector<float> d ((size_t) n, 0.0f);
    for (int i = 1; i < n; ++i)
        for (int b = 0; b < numBands; ++b)
            d[(size_t) i] += juce::jmax (0.0f, std::log1p (B[(size_t) i][(size_t) b] * 100.0f) - std::log1p (B[(size_t) i - 1][(size_t) b] * 100.0f));
    if (n == 0) return {};
    const float globalMed = median (d), mx = *std::max_element (d.begin(), d.end());
    std::vector<int> out;
    for (int i = 0; i < n; ++i)
    {
        std::vector<float> near;
        for (int k = i - 15; k <= i + 15; ++k) near.push_back (d[(size_t) juce::jlimit (0, n - 1, k)]);
        const float thr = median (near) + 0.5f * globalMed + 0.08f * mx;
        bool peak = d[(size_t) i] > thr;
        for (int k = juce::jmax (0, i - 3); peak && k <= juce::jmin (n - 1, i + 3); ++k)
            if (d[(size_t) k] > d[(size_t) i] || (k < i && d[(size_t) k] == d[(size_t) i])) peak = false;
        if (peak) out.push_back (i);
    }
    return out;
}

// How fast energy e dies away after the onset at frame i (dB per second, from its peak to the
// next onset, at most maxFrames). NaN when there's too little to tell.
float decaySlope (const std::vector<float>& e, int i, int next, int maxFrames, double sr)
{
    const int n = (int) e.size();
    int pk = i;
    for (int k = i; k < juce::jmin (n, i + 6); ++k) if (e[(size_t) k] > e[(size_t) pk]) pk = k;
    const int end = juce::jmin (next - 1, pk + maxFrames, n);
    if (end - pk < 3) return std::numeric_limits<float>::quiet_NaN();
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    const int m = end - pk;
    for (int k = 0; k < m; ++k)
    {
        const double t = k * hop / sr, y = 10.0 * std::log10 (e[(size_t) (pk + k)] + 1e-12);
        sx += t; sy += y; sxx += t * t; sxy += t * y;
    }
    const double den = m * sxx - sx * sx;
    return den <= 0 ? std::numeric_limits<float>::quiet_NaN() : (float) ((m * sxy - sx * sy) / den);
}

using Matrix = std::vector<std::vector<float>>;   // rows

// V (n x numBands) ~= H (n x K) W (K x numBands), W starting from W0 and adapting after a while.
Matrix nmf (const Matrix& V, Matrix W, int iters = 200)
{
    const int n = (int) V.size(), K = (int) W.size();
    Matrix H ((size_t) n, std::vector<float> ((size_t) K, 0.1f));
    std::vector<float> WWt ((size_t) (K * K));
    for (int it = 0; it < iters; ++it)
    {
        for (int a = 0; a < K; ++a)
            for (int b = 0; b < K; ++b)
            {
                float s = 0;
                for (int f = 0; f < numBands; ++f) s += W[(size_t) a][(size_t) f] * W[(size_t) b][(size_t) f];
                WWt[(size_t) (a * K + b)] = s;
            }
        for (int r = 0; r < n; ++r)
        {
            const auto old = H[(size_t) r];   // every drum's update from the same starting point
            for (int a = 0; a < K; ++a)
            {
                float num = 0, den = 0;
                for (int f = 0; f < numBands; ++f) num += V[(size_t) r][(size_t) f] * W[(size_t) a][(size_t) f];
                for (int b = 0; b < K; ++b) den += old[(size_t) b] * WWt[(size_t) (b * K + a)];
                H[(size_t) r][(size_t) a] *= num / (den + 1e-9f);
            }
        }
        if (it <= 20) continue;
        std::vector<float> HtH ((size_t) (K * K), 0.0f);
        for (int r = 0; r < n; ++r)
            for (int a = 0; a < K; ++a)
                for (int b = 0; b < K; ++b) HtH[(size_t) (a * K + b)] += H[(size_t) r][(size_t) a] * H[(size_t) r][(size_t) b];
        const auto oldW = W;
        for (int a = 0; a < K; ++a)
        {
            float mx = 0;
            for (int f = 0; f < numBands; ++f)
            {
                float num = 0, den = 0;
                for (int r = 0; r < n; ++r) num += H[(size_t) r][(size_t) a] * V[(size_t) r][(size_t) f];
                for (int b = 0; b < K; ++b) den += HtH[(size_t) (a * K + b)] * oldW[(size_t) b][(size_t) f];
                W[(size_t) a][(size_t) f] = oldW[(size_t) a][(size_t) f] * num / (den + 1e-9f);
                mx = juce::jmax (mx, W[(size_t) a][(size_t) f]);
            }
            for (auto& w : W[(size_t) a]) w /= mx + 1e-9f;
        }
    }
    return H;
}

// Each drum's activations against its own strongest few (so a quiet kit reads like a loud one).
void normaliseColumns (Matrix& H)
{
    if (H.empty()) return;
    const int K = (int) H[0].size(), n = (int) H.size();
    for (int a = 0; a < K; ++a)
    {
        std::vector<float> v;
        for (auto& r : H) v.push_back (r[(size_t) a]);
        std::sort (v.rbegin(), v.rend());
        const int top = juce::jmax (1, juce::jmin (5, n / 8 + 1));
        float ref = 0;
        for (int k = 0; k < top; ++k) ref += v[(size_t) k];
        ref = ref / (float) top + 1e-9f;
        for (auto& r : H) r[(size_t) a] /= ref;
    }
}

struct Onset
{
    double beat = 0;          // from the start of the performance
    Frame att4 {}, att7 {};   // what's new: the rise over the first 4 and 7 frames
    float hiSlope = 0, broadSlope = 0;
};
}

MidiDrums::Performance transcribe (const std::vector<Segment>& segments, double sr, double bpm, int beatsPerBar)
{
    MidiDrums::Performance perf;
    perf.beats = beatsPerBar;
    perf.bpm = bpm;
    const Bands bands (sr);
    const double secondsPerBeat = 60.0 / bpm;

    // The kit's overall spectrum, for evening out the bands (cymbals are quiet next to kicks).
    std::array<std::vector<float>, numBands> bandValues;
    std::vector<Onset> all;
    double beatOffset = 0;
    for (auto& seg : segments)
    {
        if (seg.audio == nullptr || seg.numSamples <= 0) { beatOffset += seg.bars * beatsPerBar; continue; }
        const auto B = spectrum (seg.audio, seg.numSamples, bands);
        for (auto& f : B) for (int b = 0; b < numBands; ++b) bandValues[(size_t) b].push_back (f[(size_t) b]);
        const auto fr = onsets (B);
        std::vector<float> ehi (B.size()), ebr (B.size());
        for (size_t i = 0; i < B.size(); ++i)
            for (int b = 0; b < numBands; ++b)
            {
                const float p = B[i][(size_t) b] * B[i][(size_t) b];
                if (bands.centre[(size_t) b] > 5000) ehi[i] += p;
                if (bands.centre[(size_t) b] > 800) ebr[i] += p;
            }
        const int n = (int) B.size();
        for (size_t j = 0; j < fr.size(); ++j)
        {
            const int i = fr[j];
            const double t = i * hop / sr - seg.riffStart;
            if (t < -0.5 * secondsPerBeat / 4 || t >= seg.bars * beatsPerBar * secondsPerBeat - 0.5 * secondsPerBeat / 4) continue;   // outside the riff
            Onset o;
            o.beat = beatOffset + t / secondsPerBeat;
            Frame pre {};
            const int p0 = juce::jmax (0, i - 8), p1 = juce::jmax (1, i - 2);
            for (int k = p0; k < p1; ++k) for (int b = 0; b < numBands; ++b) pre[(size_t) b] += B[(size_t) k][(size_t) b] / (float) (p1 - p0);
            for (int b = 0; b < numBands; ++b)
            {
                float m4 = 0, m7 = 0;
                for (int k = i; k < juce::jmin (n, i + 7); ++k)
                {
                    m7 = juce::jmax (m7, B[(size_t) k][(size_t) b]);
                    if (k < i + 4) m4 = m7;
                }
                o.att4[(size_t) b] = juce::jmax (0.0f, m4 - pre[(size_t) b]);
                o.att7[(size_t) b] = juce::jmax (0.0f, m7 - pre[(size_t) b]);
            }
            const int next = j + 1 < fr.size() ? fr[j + 1] : i + 80;
            o.hiSlope = decaySlope (ehi, i, next, 50, sr);
            o.broadSlope = decaySlope (ebr, i, next, 80, sr);
            all.push_back (o);
        }
        beatOffset += seg.bars * beatsPerBar;
    }
    if (all.empty()) return perf;

    // Starting shapes of each drum, over the bands.
    auto shape = [&] (std::initializer_list<std::array<float, 3>> parts)   // (centre Hz, width in octaves, level)
    {
        std::vector<float> w ((size_t) numBands, 0.0f);
        for (int b = 0; b < numBands; ++b)
            for (auto& p : parts)
            {
                const float d = (std::log2 (bands.centre[(size_t) b]) - std::log2 (p[0])) / p[1];
                w[(size_t) b] += p[2] * std::exp (-0.5f * d * d);
            }
        return w;
    };
    const auto kickShape  = shape ({ { 70, 0.7f, 1 }, { 3000, 1.0f, 0.15f } });
    const auto snareShape = shape ({ { 220, 0.6f, 0.6f }, { 3000, 1.5f, 1 } });
    const auto tomShape   = shape ({ { 130, 0.8f, 1 }, { 2000, 1.0f, 0.1f } });
    const auto hatShape   = shape ({ { 9000, 0.7f, 1 } });
    const auto cymShape   = shape ({ { 1500, 1.2f, 0.4f }, { 6000, 1.3f, 1 } });
    auto normRows = [] (Matrix W) { for (auto& r : W) { const float m = *std::max_element (r.begin(), r.end()) + 1e-9f; for (auto& x : r) x /= m; } return W; };

    // Drums with bodies (kick, snare, tom): plain magnitudes, where the low end dominates.
    Matrix V1, V2;
    for (auto& o : all) { V1.emplace_back (o.att4.begin(), o.att4.end()); V2.emplace_back (o.att7.begin(), o.att7.end()); }
    auto H1 = nmf (V1, normRows ({ kickShape, snareShape, tomShape }));
    normaliseColumns (H1);
    // Metal (hats and cymbals): the bands evened out, so the quiet top end counts.
    std::array<float, numBands> wgt {};
    for (int b = 0; b < numBands; ++b)
    {
        auto& v = bandValues[(size_t) b];
        const float mean = v.empty() ? 0.0f : (float) (std::accumulate (v.begin(), v.end(), 0.0) / (double) v.size());
        wgt[(size_t) b] = 1.0f / (median (v) + mean + 1e-6f);
    }
    for (auto& r : V2) for (int b = 0; b < numBands; ++b) r[(size_t) b] *= wgt[(size_t) b];
    auto weighted = [&] (std::vector<float> s) { for (int b = 0; b < numBands; ++b) s[(size_t) b] *= wgt[(size_t) b]; return s; };
    auto H2 = nmf (V2, normRows ({ weighted (kickShape), weighted (snareShape), weighted (hatShape), weighted (cymShape) }));
    normaliseColumns (H2);

    auto add = [&] (double beat, int lane, float strength)
    {
        perf.hits.push_back ({ beat, lane, juce::jlimit (1, 127, (int) std::lround (strength * 110.0f)) });
    };
    std::vector<int> cymbals;
    for (size_t j = 0; j < all.size(); ++j)
    {
        const float kick = juce::jmax (H1[j][0], H2[j][0]), snare = H1[j][1], tom = H1[j][2], hat = H2[j][2], cym = H2[j][3];
        if (kick > 0.3f && kick >= 0.6f * tom) add (all[j].beat, Lane::kick, kick);
        if (tom > 0.45f && tom > 1.5f * kick && snare < 0.4f) add (all[j].beat, Lane::tom, tom);
        if (snare > 0.25f) add (all[j].beat, Lane::snare, snare);
        if (hat > 0.25f || cym > 0.35f) cymbals.push_back ((int) j);
    }
    // Cymbals: a crash rings on (broadly); the rest keep time. The riff's timekeeper is the
    // hats if its cymbals mostly die away fast, else the ride; a hat that rings is an open hat.
    std::vector<int> timekeeping;
    for (int j : cymbals)
    {
        const float hat = H2[(size_t) j][2], cym = H2[(size_t) j][3];
        if (cym > 0.5f && cym > hat && ! std::isnan (all[(size_t) j].broadSlope) && all[(size_t) j].broadSlope > -45.0f) add (all[(size_t) j].beat, Lane::crash, cym);
        else timekeeping.push_back (j);
    }
    if (! timekeeping.empty())
    {
        std::vector<float> slopes;
        for (int j : timekeeping) if (! std::isnan (all[(size_t) j].hiSlope)) slopes.push_back (all[(size_t) j].hiSlope);
        const float typical = slopes.empty() ? -100.0f : median (slopes);
        const bool hats = typical < -85.0f;
        for (int j : timekeeping)
        {
            const float s = std::isnan (all[(size_t) j].hiSlope) ? typical : all[(size_t) j].hiSlope;
            const int lane = ! hats ? Lane::ride : s > -60.0f ? Lane::ohh : Lane::chh;
            add (all[(size_t) j].beat, lane, juce::jmax (H2[(size_t) j][2], H2[(size_t) j][3]));
        }
    }
    std::sort (perf.hits.begin(), perf.hits.end(), [] (auto& a, auto& b) { return a.beat < b.beat; });
    return perf;
}

void fillHiddenTime (DrumPattern& p)
{
    // A snare (and a kick's click) hides a hi-hat or ride played with it, so a steady 8th-note
    // hat often comes out with gaps on the backbeat. When a cymbal clearly keeps time on a grid
    // (most of the grid played, little off it), it's put back where another drum was hit.
    const int n = p.length();
    for (int lane : { (int) Lane::chh, (int) Lane::ride })
    {
        auto& c = p.steps[(size_t) lane];
        if ((int) c.size() != n || n == 0) continue;
        for (int every : { 1, 2, 4 })
        {
            int on = 0, slots = 0, off = 0, total = 0;
            for (int i = 0; i < n; ++i)
            {
                const bool hit = c[(size_t) i] != 0;
                total += hit;
                if (i % every == 0) { ++slots; on += hit; } else off += hit;
            }
            if (total == 0 || on * 10 < slots * 6 || off * 5 > total) continue;   // under 60% of the grid, or over 20% off it
            for (int i = 0; i < n; i += every)
            {
                const bool masked = p.steps[Lane::snare][(size_t) i] != 0 || p.steps[Lane::kick][(size_t) i] != 0;
                const bool crashed = p.steps[Lane::crash][(size_t) i] != 0;
                if (c[(size_t) i] == 0 && masked && ! crashed) c[(size_t) i] = Step::hit;
            }
            break;
        }
    }
}

std::optional<DrumPattern> wholeRiff (const MidiDrums::Performance& perf, int beatsPerBar, int riffBars)
{
    if (perf.hits.size() < 4 || riffBars < 1) return std::nullopt;
    auto grid = MidiDrums::quantise (perf);
    const int spb = grid.stepsPerBar(), passLen = riffBars * spb;
    const int passes = juce::jmax (1, ((int) grid.cells[0].size() + passLen - 1) / passLen);
    for (auto& c : grid.cells) c.resize ((size_t) (passes * passLen), 0);
    grid.snareArt.resize ((size_t) (passes * passLen), 0);
    // the pass most like the others (shared hits over all hits; crashes left out, as in findLoop)
    auto similarity = [&] (int a, int b)
    {
        int both = 0, either = 0;
        for (int l = 0; l < Lane::count; ++l)
        {
            if (l == Lane::crash) continue;
            for (int i = 0; i < passLen; ++i)
            {
                const bool x = grid.cells[(size_t) l][(size_t) (a * passLen + i)] != 0, y = grid.cells[(size_t) l][(size_t) (b * passLen + i)] != 0;
                both += x && y; either += x || y;
            }
        }
        return either == 0 ? 0.0f : (float) both / (float) either;
    };
    int best = 0; float bestScore = -1;
    for (int a = 0; a < passes; ++a)
    {
        float s = 0;
        int hits = 0;
        for (int l = 0; l < Lane::count; ++l) for (int i = 0; i < passLen; ++i) hits += grid.cells[(size_t) l][(size_t) (a * passLen + i)] != 0;
        if (hits == 0) continue;   // a pass cut short or silent
        for (int b = 0; b < passes; ++b) if (b != a) s += similarity (a, b);
        if (s > bestScore) { bestScore = s; best = a; }
    }
    DrumPattern p;
    p.beats = beatsPerBar; p.bars = riffBars; p.unit = grid.unit; p.swing = grid.swing;
    for (int l = 0; l < Lane::count; ++l)
        p.steps[(size_t) l].assign (grid.cells[(size_t) l].begin() + best * passLen, grid.cells[(size_t) l].begin() + (best + 1) * passLen);
    std::vector<int> from ((size_t) passLen);
    for (int i = 0; i < passLen; ++i) from[(size_t) i] = best * passLen + i;
    MidiDrums::markSnareArt (p, grid, from);
    fillHiddenTime (p);
    if (p.hitCount() < 2) return std::nullopt;
    return p;
}

std::optional<DrumPattern> toPattern (const MidiDrums::Performance& perf, int beatsPerBar)
{
    if (perf.hits.size() < 4) return std::nullopt;
    auto grid = MidiDrums::quantise (perf);
    const auto loop = MidiDrums::findLoop (grid, 4);
    auto p = MidiDrums::cut (grid, loop);
    p.beats = beatsPerBar;
    fillHiddenTime (p);
    if (p.hitCount() < 2) return std::nullopt;
    return p;
}
}
