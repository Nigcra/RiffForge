// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AiDrummer.h"
#include <Eigen/Dense>
#include <random>
#include <mutex>
#include "Http.h"
#include "Drums.h"
#include "DrumPatterns.h"

namespace AiDrummer
{
// ======================================================================== rhythm
// Onsets by spectral flux: how much louder each frequency got since the last frame, summed.
// Distortion doesn't hide it (a pick attack still makes everything jump), and a palm-muted
// chug still has a clear start.
Rhythm detect (const juce::AudioBuffer<float>& audio, double sr, double stepSeconds, int numSteps, double startSeconds)
{
    Rhythm r;
    r.strength.assign ((size_t) juce::jmax (0, numSteps), 0.0f);
    r.offset.assign ((size_t) juce::jmax (0, numSteps), 0.0f);
    if (numSteps <= 0 || sr <= 0 || stepSeconds <= 0 || audio.getNumSamples() == 0) return r;

    constexpr int order = 10, size = 1 << order, hop = 256;
    const int start = juce::jmax (0, (int) std::lround (startSeconds * sr));
    const int wanted = (int) std::ceil ((numSteps + 0.5) * stepSeconds * sr) + size;
    const int n = juce::jmin (audio.getNumSamples() - start, wanted);
    if (n <= size) return r;

    std::vector<float> mono ((size_t) n, 0.0f);
    for (int c = 0; c < audio.getNumChannels(); ++c)
    {
        auto* d = audio.getReadPointer (c, start);
        for (int i = 0; i < n; ++i) mono[(size_t) i] += d[i] / (float) audio.getNumChannels();
    }

    juce::dsp::FFT fft (order);
    std::vector<float> window ((size_t) size), buf ((size_t) size * 2), mag ((size_t) size / 2 + 2, 0.0f);
    for (int i = 0; i < size; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * i / size);
    const int topBin = juce::jmin (size / 2, (int) (9000.0 * size / sr));   // above 9 kHz is mostly hiss and fizz

    // Frame k covers samples [k*hop - size/2, k*hop + size/2): its flux says what started near k*hop.
    // SuperFlux (Boeck & Widmer, 2013): compare with the frame 2 hops back, spread across +-1 bin,
    // so a ringing, saturated note's wobble isn't heard as new notes but a pick attack is.
    const int frames = n / hop;
    std::vector<float> flux ((size_t) frames, 0.0f), level ((size_t) frames, 0.0f);
    std::vector<std::vector<float>> spectra;   // the last 3 frames' log spectra
    for (int k = 0; k < frames; ++k)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        float e = 0;
        for (int i = 0; i < size; ++i)
        {
            const int s = k * hop - size / 2 + i;
            const float v = (s >= 0 && s < n) ? mono[(size_t) s] : 0.0f;
            buf[(size_t) i] = v * window[(size_t) i];
            e += v * v;
        }
        level[(size_t) k] = std::sqrt (e / size);
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        for (int b = 0; b <= topBin + 1 && b < (int) mag.size(); ++b) mag[(size_t) b] = std::log1p (100.0f * buf[(size_t) b]);
        if (spectra.size() == 3) spectra.erase (spectra.begin());
        spectra.push_back (mag);
        if (spectra.size() == 3)
        {
            const auto& ref = spectra[0];
            float f = 0;
            for (int b = 1; b <= topBin; ++b)
            {
                const float r = juce::jmax (ref[(size_t) b - 1], ref[(size_t) b], ref[(size_t) juce::jmin ((int) ref.size() - 1, b + 1)]);
                f += juce::jmax (0.0f, mag[(size_t) b] - r);
            }
            flux[(size_t) k] = f;
        }
    }

    const float peak = *std::max_element (flux.begin(), flux.end());
    const float loudest = *std::max_element (level.begin(), level.end());
    if (peak <= 0 || loudest < 1.0e-4f) return r;   // silence (below -80 dB)
    for (auto& f : flux) f /= peak;

    // Peaks that stand out from their neighbourhood (~±120 ms), at least ~55 ms apart.
    const int near = juce::jmax (2, (int) std::lround (0.12 * sr / hop));
    const int gap = juce::jmax (1, (int) std::lround (0.055 * sr / hop));
    int last = -gap - 1;
    for (int k = 1; k + 1 < frames; ++k)
    {
        const float f = flux[(size_t) k];
        if (f < flux[(size_t) k - 1] || f < flux[(size_t) k + 1]) continue;
        float mean = 0; int cnt = 0;
        for (int j = juce::jmax (0, k - near); j <= juce::jmin (frames - 1, k + near); ++j) { mean += flux[(size_t) j]; ++cnt; }
        mean /= (float) cnt;
        if (f < mean * 1.4f + 0.08f) continue;
        if (level[(size_t) juce::jmin (frames - 1, k + 2)] < loudest * 0.02f) continue;   // a click in a near-silent spot
        if (k - last < gap)
        {
            // too close to the last one: keep the stronger
            continue;
        }
        last = k;
        const double t = (double) k * hop / sr;
        const double pos = t / stepSeconds;
        const int step = (int) std::lround (pos);
        if (step < 0 || step >= numSteps) continue;
        const float strength = std::sqrt (f);
        if (strength > r.strength[(size_t) step])
        {
            r.strength[(size_t) step] = strength;
            r.offset[(size_t) step] = (float) juce::jlimit (-0.5, 0.5, pos - step);
        }
    }
    return r;
}

Rhythm combine (const std::vector<Rhythm>& all)
{
    Rhythm r;
    int steps = 0;
    for (auto& a : all) steps = juce::jmax (steps, a.numSteps());
    r.strength.assign ((size_t) steps, 0.0f);
    r.offset.assign ((size_t) steps, 0.0f);
    for (auto& a : all)
        for (int s = 0; s < a.numSteps(); ++s)
            if (a.strength[(size_t) s] > r.strength[(size_t) s])
            {
                r.strength[(size_t) s] = a.strength[(size_t) s];
                r.offset[(size_t) s] = a.offset[(size_t) s];
            }
    return r;
}

Rhythm accents (const Rhythm& r, float maxDensity)
{
    const int steps = r.numSteps(), notes = r.numNotes();
    if (steps == 0 || notes <= maxDensity * steps) return r;
    // Rank the notes: how hard they were played, plus a little for landing on a beat or an 8th.
    std::vector<std::pair<float, int>> ranked;
    for (int s = 0; s < steps; ++s)
        if (r.strength[(size_t) s] > 0)
            ranked.push_back ({ r.strength[(size_t) s] + (s % 2 == 0 ? 0.06f : 0.0f) + (s % 4 == 0 ? 0.06f : 0.0f), s });
    std::stable_sort (ranked.begin(), ranked.end(), [] (auto& a, auto& b) { return a.first > b.first; });   // ties: earlier first
    const int keep = juce::jmax (2, (int) std::lround (maxDensity * 0.75f * steps));
    Rhythm out = r;
    for (size_t k = (size_t) keep; k < ranked.size(); ++k)
    {
        out.strength[(size_t) ranked[k].second] = 0;
        out.offset[(size_t) ranked[k].second] = 0;
    }
    return out;
}

Rhythm listen (const Project& p, const Riff& r, int layer, int maxBars)
{
    const int bars = juce::jmin (r.bars, maxBars);
    const int steps = r.beatsPerBar * 4 * bars;
    const double stepSeconds = 60.0 / juce::jmax (1.0, r.beatBpm()) / 4.0;
    std::vector<Rhythm> heard;
    for (int i = 0; i < (int) r.takes.size(); ++i)
    {
        if ((layer >= 0 && i != layer) || r.takes[(size_t) i].isEmpty()) continue;
        auto t = p.takes.find (r.takes[(size_t) i]);
        if (t == p.takes.end() || t->second.audio == nullptr) continue;
        heard.push_back (detect (*t->second.audio, t->second.sampleRate, stepSeconds, steps));
    }
    if (heard.empty()) return Rhythm { std::vector<float> ((size_t) steps, 0.0f), std::vector<float> ((size_t) steps, 0.0f) };
    return combine (heard);
}

// ======================================================================== model
using Mat = Eigen::Matrix<float, Eigen::Dynamic, Eigen::Dynamic, Eigen::RowMajor>;
using Vec = Eigen::RowVectorXf;

namespace
{
    struct Dense { Mat kernel; Vec bias; bool ok() const { return kernel.size() > 0; } };

    // TensorFlow's BasicLSTMCell: [x, h] * kernel + bias -> gates i, j, f, o; forget bias 1.
    struct Lstm
    {
        Dense d;
        int hidden() const { return (int) d.bias.size() / 4; }
        void step (const Vec& x, Vec& c, Vec& h) const
        {
            const int H = hidden();
            Vec in (x.size() + H);
            in << x, h;
            const Vec g = in * d.kernel + d.bias;
            auto sig = [] (float v) { return 1.0f / (1.0f + std::exp (-v)); };
            for (int k = 0; k < H; ++k)
            {
                const float i = sig (g[k]), j = std::tanh (g[H + k]), f = sig (g[2 * H + k] + 1.0f), o = sig (g[3 * H + k]);
                c[k] = c[k] * f + i * j;
                h[k] = std::tanh (c[k]) * o;
            }
        }
    };

    float halfToFloat (uint16_t h)
    {
        const uint32_t sign = (uint32_t) (h & 0x8000) << 16, exp = (h >> 10) & 0x1f, man = h & 0x3ff;
        uint32_t bits;
        if (exp == 0) { if (man == 0) bits = sign; else { float v = std::ldexp ((float) man, -24); return sign ? -v : v; } }
        else if (exp == 31) bits = sign | 0x7f800000 | (man << 13);
        else bits = sign | ((exp + 112) << 23) | (man << 13);
        float f; std::memcpy (&f, &bits, 4); return f;
    }
}

struct Model::Impl
{
    Lstm encFw, encBw;
    Dense mu, zToState, outProject;
    std::vector<Lstm> dec;
    int steps = 32, depth = 27, zDims = 0;
    bool humanizer = false;   // 2.4.6: GrooVAE Humanize (hits in, a person's loudness and timing out)

    // TensorFlow.js weights: weights_manifest.json names each tensor, its shape and how it's
    // stored; the tensors follow one another through the group's shard files.
    static bool readWeights (const juce::File& folder, std::map<juce::String, std::pair<std::vector<int>, std::vector<float>>>& out, juce::String& error)
    {
        const auto manifest = juce::JSON::parse (folder.getChildFile ("weights_manifest.json"));
        if (! manifest.isArray()) { error = "weights_manifest.json is missing or unreadable"; return false; }
        for (auto& group : *manifest.getArray())
        {
            juce::MemoryBlock data;   // the group's shards, joined in order
            if (auto* paths = group["paths"].getArray())
                for (auto& p : *paths)
                {
                    juce::MemoryBlock part;
                    if (! folder.getChildFile (p.toString()).loadFileAsData (part)) { error = "missing " + p.toString(); return false; }
                    data.append (part.getData(), part.getSize());
                }
            size_t pos = 0;
            auto* bytes = static_cast<const uint8_t*> (data.getData());
            if (auto* weights = group["weights"].getArray())
                for (auto& w : *weights)
                {
                    std::vector<int> shape;
                    size_t count = 1;
                    if (auto* s = w["shape"].getArray()) for (auto& d : *s) { shape.push_back ((int) d); count *= (size_t) (int) d; }
                    const auto dtype = w["dtype"].toString();
                    const auto q = w["quantization"];
                    const auto qtype = q.isObject() ? q["dtype"].toString() : juce::String();
                    const size_t elem = qtype == "uint8" ? 1 : (qtype == "uint16" || qtype == "float16") ? 2 : 4;
                    if (dtype != "float32" || pos + count * elem > data.getSize()) { error = "unexpected weights in the model files"; return false; }
                    std::vector<float> v (count);
                    const float scale = q.isObject() ? (float) (double) q["scale"] : 1.0f, mn = q.isObject() ? (float) (double) q["min"] : 0.0f;
                    for (size_t i = 0; i < count; ++i)
                    {
                        const uint8_t* b = bytes + pos + i * elem;
                        if (qtype == "uint8") v[i] = b[0] * scale + mn;
                        else if (qtype == "uint16") v[i] = (uint16_t) (b[0] | (b[1] << 8)) * scale + mn;
                        else if (qtype == "float16") v[i] = halfToFloat ((uint16_t) (b[0] | (b[1] << 8)));
                        else std::memcpy (&v[i], b, 4);
                    }
                    pos += count * elem;
                    out[w["name"].toString()] = { shape, std::move (v) };
                }
        }
        return true;
    }

    bool load (const juce::File& folder, juce::String& error)
    {
        const auto config = juce::JSON::parse (folder.getChildFile ("config.json"));
        if (! config.isObject()) { error = "config.json is missing or unreadable"; return false; }
        const auto conv = config["dataConverter"];
        if (conv["type"].toString() != "GrooveConverter") { error = "this isn't a GrooVAE model"; return false; }
        steps = (int) conv["args"].getProperty ("numSteps", 32);
        humanizer = (bool) conv["args"].getProperty ("humanize", false);

        std::map<juce::String, std::pair<std::vector<int>, std::vector<float>>> w;
        if (! readWeights (folder, w, error)) return false;
        auto dense = [&] (const juce::String& prefix, Dense& d) -> bool
        {
            auto k = w.find (prefix + "kernel"), b = w.find (prefix + "bias");
            if (k == w.end() || b == w.end() || k->second.first.size() != 2) return false;
            d.kernel = Eigen::Map<Mat> (k->second.second.data(), k->second.first[0], k->second.first[1]);
            d.bias = Eigen::Map<Vec> (b->second.second.data(), (Eigen::Index) b->second.second.size());
            return d.kernel.cols() == d.bias.size();
        };
        const juce::String bidi = "encoder/cell_0/bidirectional_rnn/%s/multi_rnn_cell/cell_0/lstm_cell/";
        if (! dense (bidi.replace ("%s", "fw"), encFw.d) || ! dense (bidi.replace ("%s", "bw"), encBw.d)
            || ! dense ("encoder/mu/", mu) || ! dense ("decoder/z_to_initial_state/", zToState)
            || ! dense ("decoder/output_projection/", outProject))
        { error = "the model files don't have the layers RiffForge expects"; return false; }
        dec.clear();
        for (int l = 0;; ++l)
        {
            Lstm cell;
            if (! dense ("decoder/multi_rnn_cell/cell_" + juce::String (l) + "/lstm_cell/", cell.d)) break;
            dec.push_back (std::move (cell));
        }
        depth = (int) outProject.bias.size();
        zDims = (int) mu.bias.size();
        int stateSize = 0;
        for (auto& c : dec) stateSize += 2 * c.hidden();
        if (dec.empty() || depth != 3 * Drum::count || zToState.kernel.rows() != zDims || zToState.bias.size() != stateSize
            || encFw.d.kernel.rows() != depth + encFw.hidden() || mu.kernel.rows() != encFw.hidden() + encBw.hidden())
        { error = "the model's layer sizes don't fit together"; dec.clear(); return false; }
        return true;
    }

    Vec encode (const std::vector<Vec>& x) const
    {
        Vec c = Vec::Zero (encFw.hidden()), h = Vec::Zero (encFw.hidden());
        for (auto& v : x) encFw.step (v, c, h);
        Vec cb = Vec::Zero (encBw.hidden()), hb = Vec::Zero (encBw.hidden());
        for (auto it = x.rbegin(); it != x.rend(); ++it) encBw.step (*it, cb, hb);
        Vec both (h.size() + hb.size());
        both << h, hb;   // forward's last state, backward's state at the first step
        return both * mu.kernel + mu.bias;
    }

    // force: 2.4.6, the hits to play (the Humanize model: its hits are ours, it adds the loudness and timing)
    std::vector<GrooveStep> decode (const Vec& z, float temperature, std::mt19937& rng, const std::vector<GrooveStep>* force = nullptr) const
    {
        const Vec init = (z * zToState.kernel + zToState.bias).array().tanh();
        std::vector<Vec> c, h;
        int at = 0;
        for (auto& cell : dec)
        {
            const int H = cell.hidden();
            c.push_back (init.segment (at, H)); at += H;
            h.push_back (init.segment (at, H)); at += H;
        }
        std::uniform_real_distribution<float> uni (0.0f, 1.0f);
        auto sig = [] (float v) { return 1.0f / (1.0f + std::exp (-v)); };
        std::vector<GrooveStep> out;
        Vec prev = Vec::Zero (depth);
        for (int s = 0; s < steps; ++s)
        {
            Vec x (depth + z.size());
            x << prev, z;
            for (size_t l = 0; l < dec.size(); ++l) dec[l].step (l == 0 ? x : h[l - 1], c[l], h[l]);
            const Vec o = h.back() * outProject.kernel + outProject.bias;
            GrooveStep st;
            for (int d = 0; d < Drum::count; ++d)
            {
                const float p = temperature > 0 ? sig (o[d] / temperature) : sig (o[d]);
                const bool on = force != nullptr ? (s < (int) force->size() && (*force)[(size_t) s][(size_t) d].on)
                              : temperature > 0 ? p > uni (rng) : p > 0.5f;
                const float vel = sig (o[Drum::count + d]), off = std::tanh (o[2 * Drum::count + d]);
                st[(size_t) d] = { on, vel, off };
                prev[d] = on ? 1.0f : 0.0f;
                prev[Drum::count + d] = vel;
                prev[2 * Drum::count + d] = off;
            }
            out.push_back (st);
        }
        return out;
    }
};

Model::Model() : impl (std::make_unique<Impl>()) {}
Model::~Model() = default;
bool Model::load (const juce::File& f, juce::String& e) { auto fresh = std::make_unique<Impl>(); if (! fresh->load (f, e)) return false; impl = std::move (fresh); return true; }
bool Model::isLoaded() const { return ! impl->dec.empty(); }
int Model::stepsPerChunk() const { return impl->steps; }
bool Model::isHumanizer() const { return isLoaded() && impl->humanizer; }

std::vector<GrooveStep> Model::humanize (const std::vector<GrooveStep>& hits) const
{
    if (! isLoaded()) return {};
    // As Magenta's GrooveConverter(humanize=True): the hits, no loudness, no timing
    std::vector<Vec> x;
    for (int s = 0; s < impl->steps; ++s)
    {
        Vec v = Vec::Zero (impl->depth);
        if (s < (int) hits.size())
            for (int d = 0; d < Drum::count; ++d) if (hits[(size_t) s][(size_t) d].on) v[d] = 1.0f;
        x.push_back (v);
    }
    std::mt19937 rng (1);
    std::vector<GrooveStep> force (hits);
    force.resize ((size_t) impl->steps);
    return impl->decode (impl->encode (x), 0.0f, rng, &force);
}

std::vector<GrooveStep> Model::drumify (const Rhythm& taps, float variation, juce::int64 seed) const
{
    if (! isLoaded()) return {};
    // The model's input: every note as a "tap" on one drum (its channel 3), no velocity, with
    // its timing offset (2 * how early, in steps), like Magenta's GrooveConverter(tapify=True).
    constexpr int tapChannel = 3;
    std::vector<Vec> x;
    for (int s = 0; s < impl->steps; ++s)
    {
        Vec v = Vec::Zero (impl->depth);
        if (s < taps.numSteps() && taps.strength[(size_t) s] > 0)
        {
            v[tapChannel] = 1.0f;
            v[2 * Drum::count + tapChannel] = -2.0f * taps.offset[(size_t) s];
        }
        x.push_back (v);
    }
    std::mt19937 rng ((uint32_t) seed);
    Vec z = impl->encode (x);
    if (variation > 0)
    {
        // a nudge in the model's "idea space"
        std::normal_distribution<float> n (0.0f, 1.0f);
        for (int i = 0; i < z.size(); ++i) z[i] += n (rng) * 0.5f * variation;
    }
    // Some freedom when it picks each hit. variation < 0: the model's single most likely groove
    // (which is often too timid to use: sparse riffs get almost no kick or snare).
    const float temperature = variation < 0 ? 0.0f : 0.5f + 0.7f * variation;
    return impl->decode (z, temperature, rng);
}

// ======================================================================== part
int drumForLane (int lane)
{
    switch (Lane::family (lane))
    {
        case Lane::kick:  return Drum::kick;
        case Lane::snare: return Drum::snare;
        case Lane::ohh:   return Drum::openHat;
        case Lane::chh:   return Drum::closedHat;
        case Lane::ride:  return Drum::ride;
        case Lane::crash: return Drum::crash;
        default: break;
    }
    return lane == Lane::tom1 ? Drum::highTom : lane == Lane::tom4 || lane == Lane::tom5 ? Drum::lowTom : Drum::midTom;
}

DrumPart toPart (const std::vector<GrooveStep>& groove, int beats, int bars) { return toPart (groove, beats, bars, 4, false); }

DrumPart toPart (const std::vector<GrooveStep>& groove, int beats, int bars, int res, bool keepFeel)
{
    DrumPart p;
    p.style = "AI Drummer";
    p.patternId = "ai:drummer";
    p.genre = "AI";
    p.bars = bars;
    p.res = juce::jlimit (1, 4, res);
    p.crashOnStart = false;   // the model decides its own crashes
    const int steps = beats * p.res * bars;
    for (auto& lane : p.pattern) lane.assign ((size_t) steps, Step::off);
    if (keepFeel) { for (auto& v : p.vel) v.assign ((size_t) steps, 0); for (auto& f : p.feel) f.assign ((size_t) steps, 0); }
    // 2.4.6: its three toms on their own lanes (low = the floor tom)
    static const int laneFor[Drum::count] = { Lane::kick, Lane::snare, Lane::chh, Lane::ohh, Lane::tom4, Lane::tom2, Lane::tom1, Lane::crash, Lane::ride };
    auto rank = [] (uint8_t x) { return x == Step::accent ? 3 : x == Step::hit ? 2 : x == Step::ghost ? 1 : 0; };
    for (int s = 0; s < steps && s < (int) groove.size(); ++s)
        for (int d = 0; d < Drum::count; ++d)
        {
            const auto& hit = groove[(size_t) s][(size_t) d];
            if (! hit.on) continue;
            const uint8_t v = hit.velocity < 0.33f ? Step::ghost : hit.velocity > 0.78f ? Step::accent : Step::hit;
            const auto lane = (size_t) laneFor[d];
            auto& cell = p.pattern[lane][(size_t) s];
            if (rank (v) > rank (cell))
            {
                cell = v;
                if (keepFeel)
                {
                    p.vel[lane][(size_t) s] = (uint8_t) juce::jlimit (1, 127, (int) std::lround (hit.velocity * 127.0f));
                    // GrooVAE's offset: -1..1, how early in half steps (Magenta: start = (step - offset / 2) * step length)
                    p.feel[lane][(size_t) s] = std::abs (hit.offset) < 0.04f ? (uint8_t) 0 : DrumPart::feelValue (-hit.offset * 0.5);
                }
            }
        }
    // An open and a closed hat on the same step: a drummer plays one.
    for (int s = 0; s < steps; ++s)
        if (p.pattern[Lane::ohh][(size_t) s] != Step::off) p.pattern[Lane::chh][(size_t) s] = Step::off;
    if (keepFeel)
    {
        for (int l = 0; l < Lane::count; ++l)
        {
            for (int s = 0; s < steps; ++s) if (! p.pattern[(size_t) l][(size_t) s]) { p.vel[(size_t) l][(size_t) s] = 0; p.feel[(size_t) l][(size_t) s] = 0; }
            if (std::none_of (p.vel[(size_t) l].begin(), p.vel[(size_t) l].end(), [] (uint8_t x) { return x != 0; })) p.vel[(size_t) l].clear();
            if (std::none_of (p.feel[(size_t) l].begin(), p.feel[(size_t) l].end(), [] (uint8_t x) { return x != 0; })) p.feel[(size_t) l].clear();
        }
    }
    return p;
}

// How well a groove fits the riff, like a producer listening back to takes. Higher is better.
//   - kicks land on the riff's notes, and the riff's strong notes get a kick or snare
//   - a backbeat: a snare (or tom) at least once a bar
//   - something keeps time: hi-hat or ride through the bar
//   - not empty, not a drum solo
float score (const std::vector<GrooveStep>& g, const Rhythm& riff, int stepsPerBar)
{
    const int n = (int) juce::jmin (g.size(), (size_t) riff.numSteps());
    if (n == 0) return -100.0f;
    const int bars = juce::jmax (1, n / juce::jmax (1, stepsPerBar));
    int kicks = 0, kicksOnNotes = 0, timeSteps = 0, total = 0, snares = 0, ghosts = 0;
    float strong = 0, strongKicked = 0;
    std::vector<bool> barHasSnare ((size_t) bars, false);
    for (int s = 0; s < n; ++s)
    {
        const auto& st = g[(size_t) s];
        const float note = riff.strength[(size_t) s];
        const bool kick = st[Drum::kick].on, snare = st[Drum::snare].on;
        for (auto& h : st) { total += h.on; ghosts += h.on && h.velocity < 0.33f; }
        if (kick) { ++kicks; if (note > 0) ++kicksOnNotes; }
        if (snare && st[Drum::snare].velocity >= 0.33f) ++snares;
        if (snare || st[Drum::midTom].on || st[Drum::lowTom].on) barHasSnare[(size_t) juce::jmin (bars - 1, s / juce::jmax (1, stepsPerBar))] = true;
        if (st[Drum::closedHat].on || st[Drum::openHat].on || st[Drum::ride].on) ++timeSteps;
        if (note > 0) { strong += note; if (kick) strongKicked += note; }
    }
    int snareBars = 0;
    for (bool b : barHasSnare) snareBars += b;
    float sc = 0;
    sc += kicks > 0 ? 2.0f * (float) kicksOnNotes / (float) kicks : -2.0f;        // kicks with the riff
    sc += strong > 0 ? 1.5f * juce::jmin (1.0f, 2.0f * strongKicked / strong) : 0.0f;   // ...on a good share of it
    sc += 1.5f * (float) snareBars / (float) bars;                                 // a backbeat
    sc += 1.0f * juce::jmin (1.0f, (float) timeSteps / (float) (bars * 4));        // time-keeping
    const float snarePerBar = (float) snares / (float) bars, ghostPerBar = (float) ghosts / (float) bars;
    if (snarePerBar > 4.0f) sc -= 0.6f * (snarePerBar - 4.0f);                     // not a snare roll
    if (ghostPerBar > 5.0f) sc -= 0.3f * (ghostPerBar - 5.0f);
    const float perStep = (float) total / (float) n;
    if (perStep < 0.5f) sc -= 2.0f * (0.5f - perStep);
    if (perStep > 1.8f) sc -= 1.5f * (perStep - 1.8f);
    return sc;
}

// Where the model left a bar without a backbeat or a kick (it's shy on very syncopated or
// off-beat riffs), do what a drummer would: snare on 2 and 4, kicks on the riff's strongest
// notes. Bars the model already played are left alone. (2.4.6: spb steps to a beat, and in odd
// meters the backbeat on the groups after the first: a 7/8 as 2+2+3 gets it on 3 and 5.)
void anchor (std::vector<GrooveStep>& g, const Rhythm& riff, int stepsPerBar, int beats, int spb = 4, const std::vector<int>& grouping = {})
{
    const int n = (int) juce::jmin (g.size(), (size_t) riff.numSteps());
    std::vector<int> backbeatAt;   // in the bar
    int groupsSum = 0;
    for (int x : grouping) groupsSum += x;
    if (grouping.size() > 1 && groupsSum == beats)
    {
        int at = 0;
        for (size_t i = 0; i + 1 < grouping.size(); ++i) { at += grouping[i]; backbeatAt.push_back (at * spb); }
        if (backbeatAt.size() > 2) backbeatAt = { backbeatAt[0], backbeatAt.back() };   // (not on every group)
    }
    else if (beats == 3) backbeatAt = { 2 * spb };                                        // a waltz: on 3
    else for (int beat = 1; beat < beats; beat += 2) backbeatAt.push_back (beat * spb);   // 2 and 4 (and 6...)
    for (int bar = 0; bar * stepsPerBar < n; ++bar)
    {
        const int b0 = bar * stepsPerBar, b1 = juce::jmin (n, b0 + stepsPerBar);
        bool snare = false, kick = false; int time = 0;
        for (int s = b0; s < b1; ++s)
        {
            const auto& st = g[(size_t) s];
            auto real = [] (const Hit& h) { return h.on && h.velocity >= 0.33f; };   // a ghost note isn't a backbeat
            snare |= real (st[Drum::snare]) || real (st[Drum::midTom]) || real (st[Drum::lowTom]);
            kick |= st[Drum::kick].on;
            time += st[Drum::closedHat].on || st[Drum::openHat].on || st[Drum::ride].on;
        }
        std::vector<int> backbeat;
        for (int x : backbeatAt) backbeat.push_back (b0 + x);
        if (! snare)
            for (int s : backbeat) if (s < b1) g[(size_t) s][Drum::snare] = { true, 0.72f, 0 };
        if (! kick)
        {
            std::vector<std::pair<float, int>> notes;
            for (int s = b0; s < b1; ++s)
                if (riff.strength[(size_t) s] > 0 && (s - b0) % juce::jmax (1, spb / 2) == 0 && std::find (backbeat.begin(), backbeat.end(), s) == backbeat.end())
                    notes.push_back ({ riff.strength[(size_t) s] + (s == b0 ? 1.0f : 0.0f), s });   // the one first
            std::sort (notes.rbegin(), notes.rend());
            if (notes.empty()) notes.push_back ({ 1.0f, b0 });
            for (size_t k = 0; k < notes.size() && k < 3; ++k) g[(size_t) notes[k].second][Drum::kick] = { true, k == 0 ? 0.85f : 0.65f, 0 };
        }
        if (time < 2)
            for (int s = b0; s < b1; s += spb)
                if (! g[(size_t) s][Drum::openHat].on && ! g[(size_t) s][Drum::ride].on) g[(size_t) s][Drum::closedHat] = { true, 0.55f, 0 };
    }
}

static int unitForSpb (int spb) { return spb == 2 ? 8 : spb == 1 ? 16 : 4; }

float styleMatch (const DrumPart& part, const juce::String& genre, int beats, int beatUnit)
{
    if (genre.isEmpty()) return 0;
    const auto pats = DrumPatterns::get().inGenre (genre, beats, beatUnit);
    if (pats.empty()) return 0;
    const auto mine = DrumPattern::fromPart (part, beats, beatUnit);
    float best = 0;
    for (auto& p : pats) if (p.res == part.res) best = juce::jmax (best, MidiDrums::similarity (mine, p));
    return best;
}

Swing measureSwing (const Rhythm& r, int stepsPerBeat)
{
    Swing out;
    if (stepsPerBeat != 4) return out;   // (x/8 and x/16 keep their own feel)
    double late16 = 0, late8 = 0; int n16 = 0, n8 = 0, nOn = 0;
    for (int k = 0; k < r.numSteps(); ++k)
    {
        if (r.strength[(size_t) k] <= 0) continue;
        const float off = r.offset[(size_t) k];
        const int i = k % 4;
        if (i == 0) ++nOn;
        // the "and": a shuffled one lands two thirds through the beat, so it can round to the next 16th
        // (only when the 16th before it is empty: straight 16ths don't shuffle)
        const bool shuffledAnd = i == 3 && off < -0.15f && k > 0 && r.strength[(size_t) k - 1] <= 0;
        if (shuffledAnd) { late8 += 1.0 + off; ++n8; }
        else if (i == 1 || i == 3) { late16 += off; ++n16; }
        if (i == 2 && off > 0) { late8 += off; ++n8; }
    }
    const double m16 = n16 ? late16 / n16 : 0, m8 = n8 ? late8 / n8 : 0;
    if (n8 >= 3 && m8 > 0.12 && n8 >= n16 / 2) { out.unit = 8; out.swing = (float) juce::jlimit (0.0, 1.0, m8 / 0.667); }
    else if (n16 >= 4 && m16 > 0.06) { out.unit = 16; out.swing = (float) juce::jlimit (0.0, 1.0, m16 / 0.333); }
    out.swing = std::round (out.swing * 20.0f) / 20.0f;
    return out;
}

void keepLocked (DrumPart& fresh, const DrumPart& old, const std::array<bool, Lane::count>& locked)
{
    DrumPart o = old;
    if (o.res != fresh.res) setGridRes (o, fresh.res);
    const int len = fresh.length(), olen = o.length();
    if (len <= 0 || olen <= 0) return;
    auto tile = [&] (const std::vector<uint8_t>& from) { std::vector<uint8_t> n ((size_t) len, 0); for (int k = 0; k < len; ++k) n[(size_t) k] = from[(size_t) (k % olen)]; return n; };
    for (int l = 0; l < Lane::count; ++l)
    {
        if (! locked[(size_t) l]) continue;
        fresh.pattern[(size_t) l] = tile (o.pattern[(size_t) l]);
        fresh.vel[(size_t) l] = o.vel[(size_t) l].size() == (size_t) olen ? tile (o.vel[(size_t) l]) : std::vector<uint8_t>();
        fresh.art[(size_t) l] = o.art[(size_t) l].size() == (size_t) olen ? tile (o.art[(size_t) l]) : std::vector<uint8_t>();
        fresh.feel[(size_t) l] = o.feel[(size_t) l].size() == (size_t) olen ? tile (o.feel[(size_t) l]) : std::vector<uint8_t>();
    }
}

void applyMetal (DrumPart& d, const Rhythm& riff, Options::Metal metal, int beats, const std::vector<int>& grouping)
{
    if (metal == Options::Metal::off) return;
    const int len = d.length(), spb = juce::jmax (1, d.res), bar = juce::jmax (1, beats * spb);
    if (len <= 0) return;
    auto clear = [&] (int lane) { auto& p = d.pattern[(size_t) lane]; std::fill (p.begin(), p.end(), (uint8_t) 0); d.vel[(size_t) lane].clear(); d.feel[(size_t) lane].clear(); d.art[(size_t) lane].clear(); };
    auto set = [&] (int lane, int k, uint8_t v) { if (k >= 0 && k < len) d.pattern[(size_t) lane][(size_t) k] = v; };
    auto note = [&] (int k) { return riff.numSteps() > 0 ? riff.strength[(size_t) (k % riff.numSteps())] : 0.0f; };
    std::vector<int> backbeat;   // in the bar: 2 and 4, or the group after the first in odd meters
    int gsum = 0; for (int x : grouping) gsum += x;
    if (grouping.size() > 1 && gsum == beats) backbeat = { grouping[0] * spb };
    else if (beats == 3) backbeat = { 2 * spb };
    else for (int b = 1; b < beats; b += 2) backbeat.push_back (b * spb);
    const bool sixteenths = spb == 4 || spb == 2 || spb == 1;   // (every step a 16th note)
    juce::ignoreUnused (sixteenths);
    if (metal == Options::Metal::chugs || (metal == Options::Metal::gallop && spb != 4))
    {
        // double kick on the riff's palm-muted chugs; the model's kicks on the beat stay
        auto& kick = d.pattern[(size_t) Lane::kick];
        for (int k = 0; k < len; ++k)
            if (note (k) > 0) kick[(size_t) k] = note (k) > 0.7f ? Step::accent : Step::hit;
            else if (k % spb != 0) kick[(size_t) k] = 0;
        d.vel[(size_t) Lane::kick].clear(); d.feel[(size_t) Lane::kick].clear();
    }
    else if (metal == Options::Metal::gallop)
    {
        clear (Lane::kick);
        for (int k = 0; k < len; k += 4) { set (Lane::kick, k, Step::accent); set (Lane::kick, k + 2, Step::hit); set (Lane::kick, k + 3, Step::hit); }   // da-ga-da
    }
    else if (metal == Options::Metal::blast)
    {
        for (int l : { (int) Lane::kick, (int) Lane::snare, (int) Lane::chh, (int) Lane::ohh, (int) Lane::ride }) clear (l);
        for (int k = 0; k < len; ++k)
        {
            if (k % 2 == 0) { set (Lane::kick, k, Step::hit); set (Lane::ride, k, Step::hit); }
            else set (Lane::snare, k, Step::hit);
        }
        for (int b = 0; b < len; b += bar) { set (Lane::crash, b, Step::accent); set (Lane::ride, b, 0); }
        return;
    }
    // a solid backbeat, and the ride (or the hats) on the quarters as metal drummers keep time
    for (int b = 0; b < len; b += bar)
        for (int x : backbeat) set (Lane::snare, b + x, Step::accent);
    if (metal == Options::Metal::gallop)
    {
        auto& hats = d.pattern[(size_t) Lane::chh];
        for (int k = 0; k < len; ++k) { if (hats[(size_t) k] && k % spb != 0) hats[(size_t) k] = 0; }
    }
    set (Lane::crash, 0, Step::accent);
}

Section sectionFor (const juce::String& name)
{
    const auto n = name.toLowerCase();
    if (n.contains ("pre")) return Section::normal;
    if (n.contains ("chorus") || n.contains ("solo") || n.contains ("hook") || n.contains ("drop") || n.contains ("refrain")) return Section::big;
    if (n.contains ("verse") || n.contains ("intro") || n.contains ("outro") || n.contains ("break") || n.contains ("quiet")) return Section::calm;
    return Section::normal;
}

void applySection (DrumPart& d, Section s)
{
    d.songFills = true;   // fills where the song moves on to another riff
    if (s == Section::calm) { d.intensity = 0.4f; return; }
    if (s == Section::normal) { d.intensity = 0.5f; return; }
    d.intensity = 0.65f;
    d.crashOnStart = true;
    // the chorus on the ride: the hats' hits move over (an open hat: a louder one)
    auto& ride = d.pattern[(size_t) Lane::ride];
    auto& chh = d.pattern[(size_t) Lane::chh];
    auto& ohh = d.pattern[(size_t) Lane::ohh];
    for (size_t k = 0; k < ride.size() && k < chh.size(); ++k)
    {
        if (ohh[k]) ride[k] = Step::accent;
        else if (chh[k] && ! ride[k]) ride[k] = chh[k];
        chh[k] = ohh[k] = 0;
    }
    for (int l : { (int) Lane::chh, (int) Lane::ohh, (int) Lane::ride }) { d.vel[(size_t) l].clear(); d.art[(size_t) l].clear(); }
}

int humanizePart (const Model& humanizer, DrumPart& d, juce::String& error)
{
    if (! humanizer.isHumanizer()) { error = TRANS ("The AI Humanize model isn't installed yet"); return 0; }
    if (d.res != 4) { error = TRANS ("AI Humanize works on a 16th-note grid (GRID: 16THS)"); return 0; }
    const int len = d.length(), chunk = humanizer.stepsPerChunk();
    if (len <= 0) { error = TRANS ("This part is empty"); return 0; }
    int touched = 0;
    for (int at = 0; at < len; at += chunk)
    {
        std::vector<GrooveStep> hits ((size_t) chunk);
        bool any = false;
        for (int s = 0; s < chunk; ++s)
        {
            const int k = (at + s) % len;   // (a short pattern is heard looping)
            for (int l = 0; l < Lane::count; ++l)
                if (d.pattern[(size_t) l][(size_t) k]) { hits[(size_t) s][(size_t) drumForLane (l)].on = true; any = true; }
        }
        if (! any) continue;
        const auto played = humanizer.humanize (hits);
        for (int s = 0; s < chunk && at + s < len && s < (int) played.size(); ++s)
        {
            const int k = at + s;
            for (int l = 0; l < Lane::count; ++l)
            {
                if (! d.pattern[(size_t) l][(size_t) k]) continue;
                const auto& h = played[(size_t) s][(size_t) drumForLane (l)];
                auto& v = d.vel[(size_t) l];
                auto& f = d.feel[(size_t) l];
                if (v.size() != (size_t) len) v.assign ((size_t) len, 0);
                if (f.size() != (size_t) len) f.assign ((size_t) len, 0);
                v[(size_t) k] = (uint8_t) juce::jlimit (1, 127, (int) std::lround (h.velocity * 127.0f));
                f[(size_t) k] = std::abs (h.offset) < 0.04f ? (uint8_t) 0 : DrumPart::feelValue (-h.offset * 0.5);
                ++touched;
            }
        }
    }
    if (touched == 0) error = TRANS ("This part has no hits to humanize");
    return touched;
}

std::optional<DrumPart> generate (const Model& model, const Rhythm& rhythm, int beats, int bars, const Options& o, juce::String& error)
{
    if (! model.isLoaded()) { error = "The AI Drummer isn't installed yet"; return {}; }
    if (beats < 1 || bars < 1) { error = "This riff has no length"; return {}; }
    const int useBars = juce::jmin (bars, juce::jlimit (1, 64, o.maxBars));
    const int spb = juce::jlimit (1, 4, o.stepsPerBeat);
    const int barSteps = beats * spb;
    const int steps = barSteps * useBars;
    if (rhythm.numNotes() < 2) { error = "Couldn't hear enough notes in this riff. Record a layer first, or pick another one to listen to."; return {}; }

    // The model writes 2 bars of 4/4 (32 steps) at a time, so longer riffs go in chunks (2.4.6: the
    // 4-bar model, when it's installed, in 4-bar phrases for parts of 3 bars or more).
    // A 1-bar riff is heard twice (as a drummer would hear it loop) and the first bar kept.
    // Each chunk: several takes, the best-fitting one kept (2.4.6: and with a STYLE, the most like it).
    const Model& m = o.phraseModel != nullptr && o.phraseModel->isLoaded() && ! o.phraseModel->isHumanizer() && useBars >= 3 ? *o.phraseModel : model;
    const int chunk = m.stepsPerChunk();
    const auto heard = accents (rhythm, o.maxDensity);
    const int unit = unitForSpb (spb);
    std::vector<GrooveStep> groove;
    for (int at = 0; at < steps; at += chunk)
    {
        Rhythm taps;
        taps.strength.assign ((size_t) chunk, 0.0f);
        taps.offset.assign ((size_t) chunk, 0.0f);
        for (int s = 0; s < chunk; ++s)
        {
            const int src = (at + s) % steps;
            if (src < heard.numSteps()) { taps.strength[(size_t) s] = heard.strength[(size_t) src]; taps.offset[(size_t) s] = heard.offset[(size_t) src]; }
        }
        std::vector<GrooveStep> best;
        float bestScore = -1.0e9f;
        const int chunkBars = juce::jmax (1, chunk / barSteps);
        for (int k = 0; k < juce::jmax (1, o.takes); ++k)
        {
            auto take = m.drumify (taps, o.variation, o.seed * 7919 + at * 131 + k);
            float sc = score (take, taps, barSteps);
            if (o.style.isNotEmpty()) sc += o.styleWeight * styleMatch (toPart (take, beats, chunkBars, spb, false), o.style, beats, unit);
            if (sc > bestScore) { bestScore = sc; best = std::move (take); }
        }
        if (o.keepBackbeat) anchor (best, taps, barSteps, beats, spb, o.grouping);
        groove.insert (groove.end(), best.begin(), best.end());
    }
    groove.resize ((size_t) steps);
    auto part = toPart (groove, beats, useBars, spb, o.feel);
    if (o.feel)
    {
        // FEEL FROM MY PLAYING: the riff's swing on the part, and the model's push and pull around it
        const auto sw = measureSwing (rhythm, spb);
        part.swing = sw.swing; part.unit = sw.unit;
        if (sw.swing > 0)
            for (auto& f : part.feel)
                for (int k = 0; k < (int) f.size(); ++k)
                    if (f[(size_t) k])
                    {
                        const double rest = (f[(size_t) k] - 128) / 256.0 - swingOffset (k % barSteps, 1.0, sw.swing, sw.unit);
                        f[(size_t) k] = std::abs (rest) < 0.02 ? (uint8_t) 0 : DrumPart::feelValue (rest);
                    }
    }
    if (o.metal != Options::Metal::off) applyMetal (part, rhythm, o.metal, beats, o.grouping);
    return part;
}

std::vector<DrumPart> ideas (const Model& model, const Rhythm& rhythm, int beats, int bars, const Options& o, int count, juce::String& error)
{
    std::vector<DrumPart> out;
    for (int i = 0; i < count; ++i)
    {
        auto oi = o;
        oi.seed = o.seed * 31 + i * 1009;
        oi.variation = juce::jlimit (0.0f, 1.0f, o.variation + 0.08f * (float) i);   // (each a little bolder than the last)
        if (auto p = generate (model, rhythm, beats, bars, oi, error)) out.push_back (std::move (*p));
        else break;
    }
    return out;
}

// ======================================================================== library
namespace Library
{
    static juce::File testFolder;
    static std::mutex modelLock;
    static std::shared_ptr<const Model> loaded[numModels];
    static std::atomic<bool> downloading[numModels];

    const char* modelName (int which)
    {
        static const char* names[] = { "tap2drum_2bar", "tap2drum_4bar", "groovae_2bar_humanize" };
        return names[juce::jlimit (0, (int) numModels - 1, which)];
    }

    juce::File folder (int which)
    {
        which = juce::jlimit (0, (int) numModels - 1, which);
        if (testFolder != juce::File())
            return which == drumify2 ? testFolder : testFolder.getSiblingFile (testFolder.getFileName() + "-" + modelName (which));
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("RiffForge").getChildFile ("AI Drummer").getChildFile (modelName (which));
    }
    void setFolderForTesting (const juce::File& f) { const std::lock_guard<std::mutex> l (modelLock); testFolder = f; for (auto& m : loaded) m = nullptr; }

    const juce::String& sourceUrl (int which)
    {
        static const juce::String u[] = { "https://storage.googleapis.com/magentadata/js/checkpoints/groovae/tap2drum_2bar",
                                          "https://storage.googleapis.com/magentadata/js/checkpoints/groovae/tap2drum_4bar",
                                          "https://storage.googleapis.com/magentadata/js/checkpoints/music_vae/groovae_2bar_humanize" };
        return u[juce::jlimit (0, (int) numModels - 1, which)];
    }
    const std::vector<File>& files (int which)
    {
        // Magenta's checkpoints as of December 2026 (if Google ever changes them, the checksums
        // stop matching and RiffForge says so instead of loading something unexpected)
        static const std::vector<File> f[] = {
            { { "config.json",           "9d8b28c29eda854e1a64cd5c05364c4c0ae93544cbb768b051ffef91a7572cbd" },
              { "weights_manifest.json", "9a3e43f02cb0782ad8f352012135de701c91649494b6f952a69a531fb70f9d87" },
              { "group1-shard1of1",      "319ff769c148b61121d7f3b44c10c5c24e114bc118f906d96407f5e34a9b9ce0" } },
            { { "config.json",           "dbd99458bc8c232a2d6f8dfe520189c39689c26be242e3630512c7b1febfd68d" },
              { "weights_manifest.json", "9a3e43f02cb0782ad8f352012135de701c91649494b6f952a69a531fb70f9d87" },
              { "group1-shard1of1",      "a4edee95f48779f0848dd193fbd193ac9830bcef08d7ef700f9ce5287655446e" } },
            { { "config.json",           "64096919d9452afc6404c441904f95c4b91f4da7e514f0725e858586fca94bc5" },
              { "weights_manifest.json", "c124d59c9c8338c7722998a8f15301d82ffcce2aeaab3470f983f8f35152674a" },
              { "group1-shard1of4",      "1612d3ed51d794229a33d5cc0cd563cf6aedb600d47d68c458147e215d499e3d" },
              { "group1-shard2of4",      "080df5f4cef89f2b17147f744e8e2c75b61c71a464094634ac87a20933696f2b" },
              { "group1-shard3of4",      "f323d2dec213af7693cd16f94bfe16e5028b6f9a24fc42db2b97baaedcae846f" },
              { "group1-shard4of4",      "b99d2e4ce5725bcb895a3699b25e4326a59ebf0a85e09cae3b78e3a8779463df" } } };
        return f[juce::jlimit (0, (int) numModels - 1, which)];
    }
    bool isInstalled (int which)
    {
        const auto dir = folder (which);
        for (auto& f : files (which)) if (! dir.getChildFile (f.name).existsAsFile()) return false;
        return true;
    }
    bool isDownloading (int which) { return downloading[juce::jlimit (0, (int) numModels - 1, which)].load(); }

    void download (std::function<void (juce::String)> done, int which)
    {
        which = juce::jlimit (0, (int) numModels - 1, which);
        if (downloading[which].exchange (true)) return;
        juce::Thread::launch ([done, which]
        {
            juce::String error;
            const auto dir = folder (which);
            const auto temp = dir.getSiblingFile (dir.getFileName() + ".download");
            temp.deleteRecursively();
            temp.createDirectory();
            for (auto& f : files (which))
            {
                const auto r = Http::send ("GET", sourceUrl (which) + "/" + f.name, {}, {}, 180, 64 * 1024 * 1024);
                if (r.status != 200 || r.body.getSize() == 0)
                { error = "Couldn't download the AI Drummer" + (r.status > 0 ? " (" + juce::String (r.status) + ")" : ": " + r.error) + ". Check your internet connection and try again."; break; }
                if (juce::SHA256 (r.body.getData(), r.body.getSize()).toHexString() != f.sha256)
                { error = "The AI Drummer files on Magenta's server have changed, so RiffForge didn't install them. A RiffForge update will fix this."; break; }
                if (! temp.getChildFile (f.name).replaceWithData (r.body.getData(), r.body.getSize()))
                { error = "Couldn't save the AI Drummer to " + temp.getFullPathName(); break; }
            }
            if (error.isEmpty())
            {
                Model test;
                juce::String e;
                if (! test.load (temp, e)) error = "The AI Drummer downloaded but won't load: " + e;
            }
            if (error.isEmpty())
            {
                const std::lock_guard<std::mutex> l (modelLock);
                dir.deleteRecursively();
                dir.getParentDirectory().createDirectory();
                if (! temp.moveFileTo (dir)) error = "Couldn't install the AI Drummer in " + dir.getFullPathName();
                loaded[which] = nullptr;
            }
            temp.deleteRecursively();
            downloading[which].store (false);
            juce::MessageManager::callAsync ([done, error] { if (done) done (error); });
        });
    }

    std::shared_ptr<const Model> model (juce::String& error, int which)
    {
        which = juce::jlimit (0, (int) numModels - 1, which);
        const std::lock_guard<std::mutex> l (modelLock);
        if (loaded[which]) return loaded[which];
        if (! isInstalled (which)) { error = "The AI Drummer isn't installed yet"; return {}; }
        auto m = std::make_shared<Model>();
        if (! m->load (folder (which), error)) { error = "The AI Drummer's files are damaged (" + error + "). Download it again."; return {}; }
        loaded[which] = m;
        return loaded[which];
    }
}
}
