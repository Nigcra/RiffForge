// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DrumPatterns.h"
#include "DrumMaps.h"
#include <PatternData.h>

static constexpr const auto& laneKey = Lane::keys;

// ================================================================= text
namespace PatternText
{
juce::String encode (const std::vector<uint8_t>& v)
{
    juce::String s;
    s.preallocateBytes (v.size() + 1);
    for (auto x : v) s << (x == Step::accent ? "X" : x == Step::hit ? "x" : x == Step::ghost ? "g" : ".");
    return s;
}

std::vector<uint8_t> decode (const juce::String& s)
{
    std::vector<uint8_t> v;
    for (auto c : s)
    {
        if (c == ' ' || c == '|') continue;   // spacing for people reading the files
        v.push_back (c == 'X' ? Step::accent : c == 'x' ? Step::hit : c == 'g' ? Step::ghost : Step::off);
    }
    return v;
}
}

// ================================================================= one pattern
int DrumPattern::hitCount() const
{
    int n = 0;
    for (auto& l : steps) for (auto v : l) n += v != 0;
    return n;
}

juce::var DrumPattern::toVar() const
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("id", id);
    o->setProperty ("name", name);
    o->setProperty ("genre", genre);
    if (source.isNotEmpty()) o->setProperty ("source", source);
    if (credit.isNotEmpty()) o->setProperty ("credit", credit);
    o->setProperty ("beats", beats);
    if (beatUnit != 4) o->setProperty ("beatUnit", beatUnit);
    if (grouping.isNotEmpty()) o->setProperty ("grouping", grouping);
    o->setProperty ("bars", bars);
    if (bpm > 0) o->setProperty ("bpm", bpm);
    if (swing > 0) { o->setProperty ("swing", std::round (swing * 100.0f) / 100.0f); o->setProperty ("unit", unit); }
    auto* l = new juce::DynamicObject();
    for (int i = 0; i < Lane::count; ++i)
        if (std::any_of (steps[(size_t) i].begin(), steps[(size_t) i].end(), [] (uint8_t v) { return v != 0; }))
            l->setProperty (laneKey[i], PatternText::encode (steps[(size_t) i]));
    o->setProperty ("lanes", l);
    if (res != 4) o->setProperty ("res", res);
    auto* vo = new juce::DynamicObject();
    for (int i = 0; i < Lane::count; ++i)
        if (std::any_of (vel[(size_t) i].begin(), vel[(size_t) i].end(), [] (uint8_t v) { return v != 0; }))
        {
            juce::Array<juce::var> a; for (auto v : vel[(size_t) i]) a.add ((int) v);
            vo->setProperty (laneKey[i], a);
        }
    if (! vo->getProperties().isEmpty()) o->setProperty ("vel", vo); else delete vo;
    auto* ao = new juce::DynamicObject();
    for (int i = 0; i < Lane::count; ++i)
        if (std::any_of (art[(size_t) i].begin(), art[(size_t) i].end(), [] (uint8_t v) { return v != 0; }))
        {
            juce::Array<juce::var> a; for (auto v : art[(size_t) i]) a.add ((int) v);
            ao->setProperty (laneKey[i], a);
        }
    if (! ao->getProperties().isEmpty()) o->setProperty ("art", ao); else delete ao;
    auto* fo = new juce::DynamicObject();
    for (int i = 0; i < Lane::count; ++i)
        if (std::any_of (feel[(size_t) i].begin(), feel[(size_t) i].end(), [] (uint8_t v) { return v != 0; }))
        {
            juce::Array<juce::var> a; for (auto v : feel[(size_t) i]) a.add ((int) v);
            fo->setProperty (laneKey[i], a);
        }
    if (! fo->getProperties().isEmpty()) o->setProperty ("feel", fo); else delete fo;
    return o;
}

std::optional<DrumPattern> DrumPattern::fromVar (const juce::var& v)
{
    if (! v.isObject()) return std::nullopt;
    DrumPattern p;
    p.id = v["id"].toString();
    p.name = v["name"].toString();
    p.genre = v["genre"].toString();
    p.source = v.getProperty ("source", "riffforge").toString();
    p.credit = v["credit"].toString();
    p.beats = juce::jlimit (1, 16, (int) v.getProperty ("beats", 4));
    p.beatUnit = Riff::validUnit ((int) v.getProperty ("beatUnit", 4));
    p.grouping = v["grouping"].toString();
    p.bars = juce::jlimit (1, 64, (int) v.getProperty ("bars", 1));   // (a whole riff, saved as one of yours)
    p.bpm = (int) v.getProperty ("bpm", 0);
    p.swing = juce::jlimit (0.0f, 1.0f, (float) (double) v.getProperty ("swing", 0.0));
    p.unit = (int) v.getProperty ("unit", 16) == 8 ? 8 : 16;
    if (p.id.isEmpty() || p.name.isEmpty()) return std::nullopt;
    const int res = (int) v.getProperty ("res", 4);
    p.res = res == 1 || res == 2 || res == 3 || res == 6 || res == 8 ? res : 4;   // (2.4.6: 1 and 2 are 16ths in x/16 and x/8)
    const int len = p.stepsPerBar() * p.bars;
    const auto lanes = v["lanes"];
    for (int i = 0; i < Lane::count; ++i)
    {
        auto s = PatternText::decode (lanes[laneKey[i]].toString());
        auto& dst = p.steps[(size_t) i];
        dst.assign ((size_t) len, 0);
        // a shorter string repeats (so one bar of hi-hats can cover a two-bar pattern)
        for (int k = 0; k < len && ! s.empty(); ++k) dst[(size_t) k] = s[(size_t) k % s.size()];
        if (auto* va = v["vel"][laneKey[i]].getArray())
        {
            p.vel[(size_t) i].assign ((size_t) len, 0);
            for (int k = 0; k < len && k < va->size(); ++k) p.vel[(size_t) i][(size_t) k] = (uint8_t) juce::jlimit (0, 127, (int) (*va)[k]);
        }
        if (auto* aa = v["art"][laneKey[i]].getArray())
        {
            p.art[(size_t) i].assign ((size_t) len, 0);
            for (int k = 0; k < len && k < aa->size(); ++k) p.art[(size_t) i][(size_t) k] = (uint8_t) juce::jlimit (0, (int) Art::last, (int) (*aa)[k]);
        }
        if (auto* fa = v["feel"][laneKey[i]].getArray())
        {
            p.feel[(size_t) i].assign ((size_t) len, 0);
            for (int k = 0; k < len && k < fa->size(); ++k) p.feel[(size_t) i][(size_t) k] = (uint8_t) juce::jlimit (0, 255, (int) (*fa)[k]);
        }
    }
    return p;
}

void DrumPattern::applyTo (DrumPart& d, int riffBeats) const
{
    d.style = name;
    d.patternId = id;
    d.genre = genre;
    d.swing = swing;
    d.unit = unit;
    d.bars = bars;
    d.wholeRiff = false;   // a pattern loops (the RiffWorks import makes whole-riff parts itself)
    d.res = res;
    const int spb = stepsPerBar(), riffSpb = riffBeats * res;
    for (int l = 0; l < Lane::count; ++l)
    {
        auto& dst = d.pattern[(size_t) l];
        auto& dv = d.vel[(size_t) l];
        const auto& sv = vel[(size_t) l];
        auto& da = d.art[(size_t) l];
        const auto& sa = art[(size_t) l];
        auto& df = d.feel[(size_t) l];
        const auto& sf = feel[(size_t) l];
        dst.assign ((size_t) (riffSpb * bars), 0);
        dv.clear(); da.clear(); df.clear();
        if (! sv.empty()) dv.assign (dst.size(), 0);
        if (! sa.empty()) da.assign (dst.size(), 0);
        if (! sf.empty()) df.assign (dst.size(), 0);
        // other time signatures: each bar is cut short, or repeats from its start to fill
        for (int b = 0; b < bars; ++b)
            for (int i = 0; i < riffSpb; ++i)
            {
                const auto from = (size_t) (b * spb + i % spb);
                dst[(size_t) (b * riffSpb + i)] = steps[(size_t) l][from];
                if (! sv.empty() && from < sv.size()) dv[(size_t) (b * riffSpb + i)] = sv[from];
                if (! sa.empty() && from < sa.size()) da[(size_t) (b * riffSpb + i)] = sa[from];
                if (! sf.empty() && from < sf.size()) df[(size_t) (b * riffSpb + i)] = sf[from];
            }
    }
}

DrumPattern DrumPattern::fromPart (const DrumPart& d, int riffBeats, int riffBeatUnit)
{
    DrumPattern p;
    p.beatUnit = Riff::validUnit (riffBeatUnit);
    p.name = d.style; p.genre = d.genre; p.swing = d.swing; p.unit = d.unit;
    p.beats = riffBeats; p.bars = juce::jmax (1, d.bars);
    p.steps = d.pattern;
    p.res = d.res; p.vel = d.vel; p.art = d.art; p.feel = d.feel;
    return p;
}

// ================================================================= MIDI
namespace MidiDrums
{
int laneForNote (int n)
{
    return DrumMaps::generalMidi().laneFor (n);   // (2.4.6: General MIDI toms and cymbals on their own lanes)
}

std::optional<Performance> read (const juce::MidiFile& file, juce::String& error, double bpmOverride, const DrumMap* map)
{
    const int tpq = file.getTimeFormat();
    if (tpq <= 0) { error = "This MIDI file counts time in SMPTE frames, which RiffForge can't read. Save it with beats (PPQ) timing."; return std::nullopt; }

    Performance p;
    // time signature and tempo: the first ones in the file
    int num = 4, den = 4; double tempoSecs = 0.5;   // 120 BPM
    bool gotSig = false, gotTempo = false;
    for (int t = 0; t < file.getNumTracks(); ++t)
        for (auto* e : *file.getTrack (t))
        {
            const auto& m = e->message;
            if (! gotSig && m.isTimeSignatureMetaEvent()) { m.getTimeSignatureInfo (num, den); gotSig = true; }
            if (! gotTempo && m.isTempoMetaEvent()) { tempoSecs = m.getTempoSecondsPerQuarterNote(); gotTempo = tempoSecs > 0; }
        }
    if (den <= 0 || (num * 16) % den != 0 || (num * 16 / den) % 4 != 0)
    {
        error = "RiffForge plays bars of whole beats (2/4, 3/4, 4/4, 6/8...), and this file is in " + juce::String (num) + "/" + juce::String (den) + ".";
        return std::nullopt;
    }
    p.beats = num * 16 / den / 4;
    if (p.beats < 1 || p.beats > 16) { error = "That time signature isn't supported."; return std::nullopt; }
    const double fileBpm = 60.0 / juce::jmax (0.05, tempoSecs);
    p.bpm = bpmOverride > 0 ? bpmOverride : fileBpm;

    // Drums are on channel 10 by convention; files from drum plugins sometimes use another.
    int onTen = 0, total = 0;
    for (int t = 0; t < file.getNumTracks(); ++t)
        for (auto* e : *file.getTrack (t))
            if (e->message.isNoteOn()) { ++total; onTen += e->message.getChannel() == 10; }
    if (total == 0) { error = "There are no notes in this MIDI file."; return std::nullopt; }
    const bool onlyTen = onTen > 0;

    // With bpmOverride, the file's own tempo is only how its ticks map to seconds.
    const double ticksToBeats = bpmOverride > 0 ? (tempoSecs / (60.0 / bpmOverride)) / tpq : 1.0 / tpq;
    const auto& dm = map != nullptr ? *map : DrumMaps::generalMidi();
    // 40 is a rimshot beside a plain snare; in a file that only uses 40, it's the snare (a map of your own says what it means)
    bool rims = dm.id.startsWith ("user:");
    for (int t = 0; t < file.getNumTracks() && ! rims; ++t)
        for (auto* e : *file.getTrack (t))
        {
            const auto& m = e->message;
            if (! m.isNoteOn() || (onlyTen && m.getChannel() != 10)) continue;
            const int n = m.getNoteNumber();
            if (dm.laneFor (n) == Lane::snare && ! dm.isSidestick (n) && ! dm.isRimshot (n)) { rims = true; break; }
        }
    for (int t = 0; t < file.getNumTracks(); ++t)
        for (auto* e : *file.getTrack (t))
        {
            const auto& m = e->message;
            if (! m.isNoteOn() || (onlyTen && m.getChannel() != 10)) continue;
            const int lane = dm.laneFor (m.getNoteNumber());
            if (lane < 0) { ++p.ignoredNotes; continue; }
            p.hits.push_back ({ m.getTimeStamp() * ticksToBeats, lane, (int) m.getVelocity(), dm.isSidestick (m.getNoteNumber()) ? (int) Art::stick : rims && dm.isRimshot (m.getNoteNumber()) ? (int) Art::rim : 0 });
        }
    if (p.hits.empty())
    {
        error = "None of the notes in this file are drums RiffForge knows (it reads General MIDI drum notes: kick 36, snare 38, hi-hat 42...).";
        return std::nullopt;
    }
    std::sort (p.hits.begin(), p.hits.end(), [] (const Hit& a, const Hit& b) { return a.beat < b.beat; });
    return p;
}

// Where a note at position p in the beat (0..1) sits on a straight grid, for swing r
// (r = where the swung off-beat lands: 0.5 straight, 0.667 triplet).
static double unswing (double p, double r)
{
    return p < r ? p * 0.5 / r : 0.5 + (p - r) * 0.5 / (1.0 - r);
}

struct Feel { int unit = 16; double r = 0.5; };

static double placeOnGrid (double beat, const Feel& f)
{
    const double whole = std::floor (beat);
    double frac = beat - whole;
    if (f.r > 0.5 + 1e-6)
    {
        if (f.unit == 8) frac = unswing (frac, f.r);
        else
        {
            const double half = std::floor (frac * 2.0);
            frac = (half + unswing (frac * 2.0 - half, f.r)) / 2.0;
        }
    }
    return (whole + frac) * 4.0;   // in 16ths
}

static double gridError (const Performance& p, const Feel& f, double shift = 0)
{
    double e = 0;
    for (auto& h : p.hits)
    {
        const double s = placeOnGrid (h.beat + shift, f);
        e += (s - std::round (s)) * (s - std::round (s));
    }
    return e / (double) std::max<size_t> (1, p.hits.size());
}

Grid quantise (const Performance& p)
{
    // The feel: straight, an 8th-note shuffle or a 16th swing, whichever the notes sit on best
    // (a swing has to fit clearly better than straight to be chosen). Recordings can also sit
    // a little early or late against the beat overall, so that's found too (less than a 16th).
    Feel best;
    double shift = 0, straightErr = 1e9;
    for (double sh = -0.125; sh < 0.125; sh += 1.0 / 96.0)
        if (const double e = gridError (p, {}, sh); e < straightErr) { straightErr = e; shift = sh; }
    double swungShift = shift; Feel swung;
    double swungErr = 1e9;
    for (int unit : { 8, 16 })
        for (double r = 0.54; r <= 0.72; r += 0.01)
            for (double sh = -0.125; sh < 0.125; sh += 1.0 / 48.0)
            {
                const Feel f { unit, r };
                if (const double e = gridError (p, f, sh); e < swungErr) { swungErr = e; swung = f; swungShift = sh; }
            }
    if (swungErr < straightErr * 0.6 && straightErr - swungErr > 0.0003) { best = swung; shift = swungShift; }   // convincingly swung

    Grid g;
    g.beats = p.beats;
    g.unit = best.unit;
    g.swing = best.r > 0.5 ? (float) juce::jlimit (0.0, 1.0, (best.r - 0.5) / (2.0 / 3.0 - 0.5)) : 0.0f;
    const int spb = g.stepsPerBar();
    const int lastStep = (int) std::llround (placeOnGrid (p.hits.back().beat + shift, best));
    g.bars = juce::jmax (1, lastStep / spb + 1);
    for (auto& c : g.cells) c.assign ((size_t) (g.bars * spb), 0);
    g.snareArt.assign ((size_t) (g.bars * spb), 0);

    // loudness: each lane against its own loudest hits (players differ, and so do kits)
    std::array<int, Lane::count> loud {};
    {
        std::array<std::vector<int>, Lane::count> vels;
        for (auto& h : p.hits) vels[(size_t) h.lane].push_back (h.velocity);
        for (int l = 0; l < Lane::count; ++l)
        {
            auto& v = vels[(size_t) l];
            if (v.empty()) continue;
            std::sort (v.begin(), v.end());
            loud[(size_t) l] = v[(size_t) ((v.size() - 1) * 9 / 10)];   // 90th percentile
        }
    }
    auto rank = [] (uint8_t v) { return v == Step::accent ? 3 : v == Step::hit ? 2 : v == Step::ghost ? 1 : 0; };
    for (auto& h : p.hits)
    {
        const int s = (int) std::llround (placeOnGrid (h.beat + shift, best));
        if (s < 0 || s >= (int) g.cells[0].size()) continue;
        const int ref = juce::jmax (1, loud[(size_t) h.lane]);
        uint8_t v = Step::hit;
        if (h.velocity < ref * 0.55 && h.velocity < 70) v = Step::ghost;
        else if (h.velocity >= ref * 0.97 && ref >= 64) v = Step::accent;
        auto& c = g.cells[(size_t) h.lane][(size_t) s];
        if (rank (v) > rank (c))
        {
            c = v;
            if (h.lane == Lane::snare) g.snareArt[(size_t) s] = (uint8_t) h.art;
        }
    }
    return g;
}

void alignDownbeat (Grid& g)
{
    // Drummers come in on the "one" with a kick, hit the snare on the backbeat and keep time on
    // the hats or ride on the 8ths. If that fits clearly better somewhere later in the bar, the
    // recording started mid-bar (or a 16th off), so the bar lines move.
    const int spb = g.stepsPerBar(), n = (int) g.cells[0].size();
    if (n < spb * 2) return;
    auto score = [&] (int shift)
    {
        double s = 0;
        for (int i = shift; i < n; ++i)
        {
            const int pos = (i - shift) % spb;
            const auto k = g.cells[Lane::kick][(size_t) i], sn = g.cells[Lane::snare][(size_t) i];
            if (k && pos == 0) s += 2;
            if (sn && sn != Step::ghost && g.beats >= 2 && pos % 8 == 4) s += 1;
            for (int l : { (int) Lane::chh, (int) Lane::ride, (int) Lane::ohh })
                if (g.cells[(size_t) l][(size_t) i] && g.cells[(size_t) l][(size_t) i] != Step::ghost) s += pos % 2 == 0 ? 0.2 : -0.2;
        }
        return s;
    };
    int bestShift = 0;
    double best = score (0);
    for (int sh = 1; sh < spb; ++sh)
        if (const double v = score (sh); v > best * 1.15 + 1.0) { best = v; bestShift = sh; }
    if (bestShift == 0) return;
    for (auto& c : g.cells) c.erase (c.begin(), c.begin() + bestShift);
    if ((int) g.snareArt.size() >= bestShift) g.snareArt.erase (g.snareArt.begin(), g.snareArt.begin() + bestShift);
    g.bars = juce::jmax (1, (int) g.cells[0].size() / spb);
    for (auto& c : g.cells) c.resize ((size_t) (g.bars * spb), 0);
    g.snareArt.resize ((size_t) (g.bars * spb), 0);
}

static bool barIsEmpty (const Grid& g, int bar)
{
    const int spb = g.stepsPerBar();
    for (int l = 0; l < Lane::count; ++l)
        for (int i = 0; i < spb; ++i)
            if (g.cells[(size_t) l][(size_t) (bar * spb + i)]) return false;
    return true;
}

// How alike two stretches of bars are: shared hits / all hits (crashes don't count; they
// mark sections, not the groove).
static float similarity (const Grid& g, int a, int b, int bars)
{
    const int spb = g.stepsPerBar();
    int both = 0, either = 0;
    for (int l = 0; l < Lane::count; ++l)
    {
        if (l == Lane::crash) continue;
        for (int i = 0; i < bars * spb; ++i)
        {
            const bool x = g.cells[(size_t) l][(size_t) (a * spb + i)] != 0, y = g.cells[(size_t) l][(size_t) (b * spb + i)] != 0;
            both += x && y; either += x || y;
        }
    }
    return either == 0 ? 1.0f : (float) both / (float) either;
}

Loop findLoop (const Grid& g, int maxBars)
{
    // For a loop of L bars, each place in it (bar 1 of L, bar 2 of L...) gets the bar that's
    // most like the others in that place. How typical the loop is: how alike every bar is to
    // its place's bar, on average. The shortest loop that's typical enough wins.
    auto tryLength = [&] (int L)
    {
        Loop loop;
        double total = 0; int counted = 0, all = 0, outliers = 0;
        for (int phase = 0; phase < L; ++phase)
        {
            std::vector<int> barsHere;
            for (int b = phase; b < g.bars; b += L) if (! barIsEmpty (g, b)) barsHere.push_back (b);
            if (barsHere.empty()) return Loop {};
            int medoid = barsHere.front(); float best = -1;
            for (int a : barsHere)
            {
                float sum = 0;
                for (int b : barsHere) if (b != a) sum += similarity (g, a, b, 1);
                if (sum > best) { best = sum; medoid = a; }
            }
            loop.barIndex.push_back (medoid);
            // bars nothing like their place's bar are fills or breaks: they don't count against
            // the loop, as long as there aren't too many of them
            for (int b : barsHere)
            {
                if (b == medoid && barsHere.size() > 1) continue;
                const float sim = similarity (g, medoid, b, 1);
                ++all;
                if (sim < 0.5f) { ++outliers; continue; }
                total += sim; ++counted;
            }
        }
        loop.typicality = counted > 0 ? (float) (total / counted) : (all == 0 ? 1.0f : 0.0f);
        if (all > 0 && outliers * 3 > all) loop.typicality *= 0.5f;   // mostly not this loop
        return loop;
    };
    std::vector<Loop> loops;
    float most = 0;
    for (int L = 1; L <= juce::jmin (maxBars, g.bars); L *= 2)
    {
        auto loop = tryLength (L);
        if (loop.barIndex.empty()) continue;
        most = juce::jmax (most, loop.typicality);
        loops.push_back (loop);
    }
    if (loops.empty()) { Loop l; l.barIndex = { 0 }; return l; }
    for (auto& l : loops) if (l.typicality >= 0.95f) return l;            // it repeats (nearly) exactly
    for (auto& l : loops) if (l.typicality >= most - 0.04f) return l;     // the shortest that's about as typical as any
    return loops.back();
}

void markSnareArt (DrumPattern& p, const Grid& g, const std::vector<int>& from)
{
    auto& a = p.art[(size_t) Lane::snare];
    a.clear();
    for (size_t k = 0; k < from.size() && k < p.steps[(size_t) Lane::snare].size(); ++k)
        if (from[k] >= 0 && from[k] < (int) g.snareArt.size() && g.snareArt[(size_t) from[k]] && p.steps[(size_t) Lane::snare][k])
        {
            if (a.empty()) a.assign (p.steps[(size_t) Lane::snare].size(), 0);
            a[k] = g.snareArt[(size_t) from[k]];
        }
}

DrumPattern cut (const Grid& g, const Loop& loop)
{
    DrumPattern p;
    p.beats = g.beats; p.bars = loop.bars(); p.unit = g.unit; p.swing = g.swing;
    const int spb = g.stepsPerBar();
    for (int l = 0; l < Lane::count; ++l)
    {
        auto& dst = p.steps[(size_t) l];
        dst.clear();
        for (int b : loop.barIndex)
        {
            auto& src = g.cells[(size_t) l];
            dst.insert (dst.end(), src.begin() + b * spb, src.begin() + (b + 1) * spb);
        }
    }
    std::vector<int> steps;   // the sidesticks and rimshots (2.4.6) go with their hits
    for (int b : loop.barIndex) for (int i = 0; i < spb; ++i) steps.push_back (b * spb + i);
    markSnareArt (p, g, steps);
    return p;
}

float similarity (const DrumPattern& a, const DrumPattern& b)
{
    if (a.beats != b.beats) return 0.0f;
    const int spb = a.stepsPerBar(), len = spb * juce::jmax (a.bars, b.bars);
    int both = 0, either = 0;
    for (int l : { (int) Lane::kick, (int) Lane::snare, (int) Lane::chh, (int) Lane::ohh, (int) Lane::ride })
    {
        const int w = l == Lane::kick || l == Lane::snare ? 2 : 1;
        const auto& x = a.steps[(size_t) l]; const auto& y = b.steps[(size_t) l];
        for (int i = 0; i < len; ++i)
        {
            const bool hx = ! x.empty() && x[(size_t) (i % (int) x.size())] != 0 && x[(size_t) (i % (int) x.size())] != Step::ghost;
            const bool hy = ! y.empty() && y[(size_t) (i % (int) y.size())] != 0 && y[(size_t) (i % (int) y.size())] != Step::ghost;
            both += (hx && hy) * w; either += (hx || hy) * w;
        }
    }
    return either == 0 ? 1.0f : (float) both / (float) either;
}

SongSplit splitGrid (const Grid& g, int phraseBars)
{
    SongSplit out;
    out.bars = g.bars;
    phraseBars = juce::jlimit (1, 16, phraseBars);
    const int spb = g.stepsPerBar();
    auto sub = [&] (int from, int bars)
    {
        Grid s; s.beats = g.beats; s.unit = g.unit; s.swing = g.swing; s.bars = bars;
        for (int l = 0; l < Lane::count; ++l)
            s.cells[(size_t) l].assign (g.cells[(size_t) l].begin() + from * spb, g.cells[(size_t) l].begin() + (from + bars) * spb);
        if (g.snareArt.size() == g.cells[0].size()) s.snareArt.assign (g.snareArt.begin() + from * spb, g.snareArt.begin() + (from + bars) * spb);
        return s;
    };
    for (int from = 0; from < g.bars; from += phraseBars)
    {
        const int bars = juce::jmin (phraseBars, g.bars - from);
        const auto s = sub (from, bars);
        auto groove = cut (s, findLoop (s, juce::jmin (2, bars)));
        // silent phrases (a break) count as their own groove only if nothing else is silent
        int best = -1; float bestSim = 0;
        for (int k = 0; k < (int) out.grooves.size(); ++k)
            if (const float sim = similarity (groove, out.grooves[(size_t) k]); sim > bestSim) { bestSim = sim; best = k; }
        if (best < 0 || bestSim < 0.72f)
        {
            out.grooves.push_back (groove);
            best = (int) out.grooves.size() - 1;
        }
        // one phrase straight after another of the same groove: the same section
        if (! out.sections.empty() && out.sections.back().groove == best) out.sections.back().bars += bars;
        else out.sections.push_back ({ from, bars, best });
    }
    // each groove's pattern: its main loop from all the bars it plays
    for (int k = 0; k < (int) out.grooves.size(); ++k)
    {
        Grid all; all.beats = g.beats; all.unit = g.unit; all.swing = g.swing;
        for (auto& sec : out.sections)
            if (sec.groove == k)
            {
                for (int l = 0; l < Lane::count; ++l)
                    all.cells[(size_t) l].insert (all.cells[(size_t) l].end(), g.cells[(size_t) l].begin() + sec.fromBar * spb, g.cells[(size_t) l].begin() + (sec.fromBar + sec.bars) * spb);
                if (g.snareArt.size() == g.cells[0].size())
                    all.snareArt.insert (all.snareArt.end(), g.snareArt.begin() + sec.fromBar * spb, g.snareArt.begin() + (sec.fromBar + sec.bars) * spb);
                all.bars += sec.bars;
            }
        out.grooves[(size_t) k] = cut (all, findLoop (all, juce::jmin (4, all.bars)));
    }
    return out;
}

std::optional<SongSplit> splitSong (const juce::File& f, juce::String& error, const juce::String& mapId, int phraseBars)
{
    juce::FileInputStream in (f);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in)) { error = "Couldn't read " + f.getFileName() + " as a MIDI file."; return std::nullopt; }
    return splitSong (mf, f.getFileName(), error, mapId, phraseBars);
}

std::optional<SongSplit> splitSong (const juce::MidiFile& mf, const juce::String& fileName, juce::String& error, const juce::String& mapId, int phraseBars)
{
    DrumMap map = DrumMaps::generalMidi();
    if (mapId == "auto") map = DrumMaps::guess (mf).map;
    else if (auto m = DrumMaps::find (mapId)) map = *m;
    auto perf = read (mf, error, 0, &map);
    if (! perf) return std::nullopt;
    auto grid = quantise (*perf);
    int first = 0;
    while (first < grid.bars - 1 && barIsEmpty (grid, first)) ++first;
    if (first > 0)
    {
        for (auto& c : grid.cells) c.erase (c.begin(), c.begin() + first * grid.stepsPerBar());
        grid.snareArt.erase (grid.snareArt.begin(), grid.snareArt.begin() + first * grid.stepsPerBar());
        grid.bars -= first;
    }
    if (grid.bars < phraseBars * 2) { error = fileName + " is only " + juce::String (grid.bars) + " bars: import it as a pattern instead."; return std::nullopt; }
    auto split = splitGrid (grid, phraseBars);
    split.bpm = (int) std::lround (perf->bpm);
    split.map = map.name;
    for (auto& p : split.grooves) p.bpm = split.bpm;
    return split;
}

std::optional<DrumPattern> importFile (const juce::File& f, juce::String& error, juce::String& note, const juce::String& mapId)
{
    juce::FileInputStream in (f);
    juce::MidiFile mf;
    if (! in.openedOk() || ! mf.readFrom (in)) { error = "Couldn't read " + f.getFileName() + " as a MIDI file."; return std::nullopt; }
    return importMidi (mf, f.getFileNameWithoutExtension(), error, note, mapId);
}

std::optional<DrumPattern> importMidi (const juce::MidiFile& mf, const juce::String& name, juce::String& error, juce::String& note, const juce::String& mapId)
{
    // 2.4.6: whose drum notes (a plugin's map, or General MIDI)
    DrumMap map = DrumMaps::generalMidi();
    if (mapId == "auto") map = DrumMaps::guess (mf).map;
    else if (auto m = DrumMaps::find (mapId)) map = *m;
    auto perf = read (mf, error, 0, &map);
    if (! perf) return std::nullopt;
    auto grid = quantise (*perf);
    // skip a silent lead-in
    int first = 0;
    while (first < grid.bars - 1 && barIsEmpty (grid, first)) ++first;
    if (first > 0)
    {
        for (auto& c : grid.cells) c.erase (c.begin(), c.begin() + first * grid.stepsPerBar());
        grid.snareArt.erase (grid.snareArt.begin(), grid.snareArt.begin() + first * grid.stepsPerBar());
        grid.bars -= first;
    }
    const auto loop = findLoop (grid, 4);
    auto p = cut (grid, loop);
    p.bpm = (int) std::lround (perf->bpm);
    p.name = name.replaceCharacter ('_', ' ').trim();
    p.source = "user";
    if (grid.bars > loop.bars())
        note = "used the main groove (" + juce::String (loop.bars()) + (loop.bars() == 1 ? " bar" : " bars") + ") from its " + juce::String (grid.bars) + " bars";
    if (perf->ignoredNotes > 0)
        note << (note.isEmpty() ? "" : "; ") << juce::String (perf->ignoredNotes) << " notes weren't drums the Virtual Drummer plays";
    if (map.id != "gm") note << (note.isEmpty() ? "" : "; ") << "read as " << map.name << " notes";
    return p;
}

juce::MidiFile toMidi (const DrumPattern& p, int repeats)
{
    juce::MidiMessageSequence seq;
    const int tpq = 480, stepTicks = tpq / 4;
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (p.beats, 4), 0);
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / juce::jmax (40, p.bpm > 0 ? p.bpm : 120))), 0);
    const int len = p.length();
    for (int r = 0; r < juce::jmax (1, repeats); ++r)
        for (int i = 0; i < len; ++i)
            for (int l = 0; l < Lane::count; ++l)
            {
                const auto v = p.steps[(size_t) l][(size_t) i];
                if (! v) continue;
                double t = (double) ((r * len + i) * stepTicks);
                // as the Virtual Drummer plays it (swingOffset in Drums.cpp)
                if (p.swing > 0)
                {
                    static const double k8[] = { 0, 0.333, 0.667, 0.333 };
                    t += p.unit == 8 ? p.swing * stepTicks * k8[i % 4] : (i % 2 == 1 ? p.swing * stepTicks * 0.333 : 0.0);
                }
                const auto& arts = p.art[(size_t) l];
                const int art = l == Lane::snare && i < (int) arts.size() ? arts[(size_t) i] : 0;
                const int note = art == Art::stick ? 37 : art == Art::rim ? 40 : l == Lane::tom ? 45 : Lane::gmNote[l];
                const juce::uint8 vel = v == Step::accent ? 120 : v == Step::ghost ? 45 : 90;
                seq.addEvent (juce::MidiMessage::noteOn (10, note, vel), t);
                seq.addEvent (juce::MidiMessage::noteOff (10, note), t + stepTicks / 2);
            }
    seq.updateMatchedPairs();
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (tpq);
    mf.addTrack (seq);
    return mf;
}
}

// ================================================================= library
DrumPatterns& DrumPatterns::get() { static DrumPatterns d; return d; }

static void loadInto (std::vector<DrumPattern>& out, const char* data, int size)
{
    const auto v = juce::JSON::parse (juce::String::fromUTF8 (data, size));
    if (auto* a = v["patterns"].getArray())
        for (auto& x : *a)
            if (auto p = DrumPattern::fromVar (x)) out.push_back (*p);
}

// 2.4.6: x/8 grooves, written to each meter's beat grouping: 16ths (2 steps an eighth), the hats or
// ride on the eighths, the first beat of each group accented, kick and snare trading group by group.
static void addEighthGrooves (std::vector<DrumPattern>& out)
{
    struct Meter { int beats; const char* grouping; };
    const Meter meters[] { { 5, "2+3" }, { 5, "3+2" }, { 6, "3+3" }, { 7, "2+2+3" }, { 7, "3+2+2" }, { 8, "3+3+2" },
                           { 9, "3+3+3" }, { 9, "2+2+2+3" }, { 10, "3+3+2+2" }, { 11, "2+2+3+2+2" }, { 12, "3+3+3+3" }, { 13, "2+2+3+3+3" }, { 15, "3+3+3+3+3" } };
    enum Style { rock, ballad, metal, shuffle, jazz, latin, balkan };
    struct Kind { Style s; const char* name; const char* genre; };
    const Kind kinds[] { { rock, "Rock", "Rock" }, { ballad, "Ballad", "Rock" }, { metal, "Metal", "Metal" }, { shuffle, "Slow Blues", "Blues" },
                         { jazz, "Jazz Waltz", "Jazz" }, { latin, "Afro-Cuban 6/8", "Latin" }, { balkan, "Balkan", "World" } };
    for (auto& m : meters)
    {
        const auto g = parseGrouping (m.grouping, m.beats);
        const bool compound = m.beats % 3 == 0 && std::all_of (g.begin(), g.end(), [] (int n) { return n == 3; });
        std::vector<int> starts;
        { int at = 0; for (int n : g) { starts.push_back (at); at += n; } }
        for (auto& k : kinds)
        {
            // which kinds fit which meters: the ballad, blues and latin feels are compound (6/8, 9/8, 12/8);
            // Balkan dances are the odd ones (7/8, 9/8 2+2+2+3, 11/8...)
            if ((k.s == ballad || k.s == shuffle || k.s == latin) && ! compound) continue;
            if (k.s == shuffle && m.beats != 12) continue;
            if (k.s == jazz && m.beats != 6 && m.beats != 9) continue;
            if (k.s == balkan && compound) continue;
            DrumPattern p;
            p.beats = m.beats; p.beatUnit = 8; p.res = 2; p.bars = 1;
            p.grouping = groupingText (g) == groupingText (defaultGrouping (m.beats)) ? juce::String() : juce::String (m.grouping);
            p.genre = k.genre; p.source = "riffforge"; p.credit = "RiffForge (AGPL)";
            const juce::String meter = juce::String (m.beats) + "/8";
            p.name = k.s == latin ? juce::String (k.name) : meter + " " + k.name;
            if (k.s == latin && m.beats != 6) p.name = meter + " Afro-Cuban";
            if (p.grouping.isNotEmpty()) p.name << " (" << m.grouping << ")";
            p.id = "rf:x8-" + juce::String (k.name).toLowerCase().replaceCharacters (" /", "--").removeCharacters ("-") + "-" + juce::String (m.beats) + "-" + groupingText (g).replaceCharacter ('+', '.');
            const int len = m.beats * 2;
            for (auto& l : p.steps) l.assign ((size_t) len, 0);
            auto put = [&] (int lane, int step, uint8_t v) { if (step >= 0 && step < len) p.steps[(size_t) lane][(size_t) step] = v; };
            const int hatLane = k.s == jazz || k.s == shuffle ? Lane::ride : Lane::chh;
            for (int e = 0; e < m.beats; ++e)
            {
                const bool gs = std::find (starts.begin(), starts.end(), e) != starts.end();
                if (k.s != latin) put (hatLane, e * 2, gs ? Step::accent : Step::hit);
                if (k.s == metal) { put (Lane::kick, e * 2, Step::hit); put (Lane::kick, e * 2 + 1, Step::hit); }
            }
            for (size_t gi = 0; gi < starts.size(); ++gi)
            {
                const int at = starts[gi] * 2;
                const bool backbeat = gi % 2 == 1;
                switch (k.s)
                {
                    case rock:
                        put (backbeat ? Lane::snare : Lane::kick, at, Step::accent);
                        if (! backbeat && g[gi] == 3) put (Lane::kick, at + 4, Step::hit);   // (a push into the next group)
                        break;
                    case ballad:
                        put (backbeat ? Lane::snare : Lane::kick, at, Step::accent);
                        if (! backbeat) put (Lane::kick, at + 5, Step::ghost);
                        break;
                    case metal:
                        if (backbeat) put (Lane::snare, at, Step::accent);
                        if (gi == 0) put (Lane::crash, 0, Step::accent);
                        break;
                    case shuffle:
                        put (backbeat ? Lane::snare : Lane::kick, at, backbeat ? Step::accent : Step::hit);
                        put (Lane::pedal, at, Step::hit);
                        break;
                    case jazz:
                        put (Lane::pedal, at, Step::hit);
                        if (gi == 0) put (Lane::kick, at, Step::ghost);
                        put (Lane::snare, at + 4, Step::ghost);
                        break;
                    case latin:
                        put (Lane::kick, at, Step::accent);
                        put (Lane::pedal, at + 2, Step::hit);
                        put (Lane::tom3, at + 4, Step::hit);
                        break;
                    case balkan:
                        put (gi + 1 == starts.size() || backbeat ? Lane::snare : Lane::kick, at, Step::accent);
                        put (Lane::tom2, at + 1, Step::ghost);
                        put (Lane::chh, at, Step::accent);
                        break;
                }
            }
            if (k.s == latin)
            {   // the standard bell (x.x.xx.x.x.x in 12/8; its first half in 6/8), on the ride bell
                static const int bell12[] { 0, 2, 4, 5, 7, 9, 11 };
                for (int e : bell12)
                    for (int rep = 0; rep < m.beats; rep += 12)
                        if (e + rep < m.beats && (m.beats != 6 || e < 6)) put (Lane::bell, (e + rep) * 2, e == 0 ? Step::accent : Step::hit);
                if (m.beats == 9) for (int e : { 0, 2, 4, 6, 7 }) put (Lane::bell, e * 2, Step::hit);
            }
            out.push_back (p);
        }
    }
}

DrumPatterns::DrumPatterns()
{
    loadInto (builtIn, PatternData::riffforge_json, PatternData::riffforge_jsonSize);
    loadInto (builtIn, PatternData::groove_json, PatternData::groove_jsonSize);
    addEighthGrooves (builtIn);
}

const juce::StringArray& DrumPatterns::genres()
{
    static const juce::StringArray g { "Rock", "Metal", "Punk", "Blues", "Jazz", "Country", "Funk", "Pop",
                                       "Soul & R&B", "Hip-Hop", "Reggae", "Latin", "World", "Dance", "My Patterns" };
    return g;
}

void DrumPatterns::setUserFolder (const juce::File& folder)
{
    {
        const juce::ScopedLock sl (lock);
        userFolder = folder;
        user.clear();
        const auto v = juce::JSON::parse (folder.getChildFile ("patterns.json").loadFileAsString());
        if (auto* a = v["patterns"].getArray())
            for (auto& x : *a)
                if (auto p = DrumPattern::fromVar (x)) { p->source = "user"; user.push_back (*p); }
        loadPacks();
    }
    sendChangeMessage();
}

// ---------------------------------------------------------------- groove packs
static DrumPatterns::InstalledPack packInfoFrom (const juce::var& v)
{
    DrumPatterns::InstalledPack i;
    i.id = v["id"].toString(); i.name = v["name"].toString(); i.credit = v["credit"].toString(); i.licence = v["licence"].toString();
    i.version = juce::jmax (1, (int) v.getProperty ("version", 1));
    return i;
}

void DrumPatterns::loadPacks()
{
    packs.clear();
    if (userFolder == juce::File()) return;
    for (auto& f : userFolder.getChildFile ("Packs").findChildFiles (juce::File::findFiles, false, "*.json"))
    {
        const auto v = juce::JSON::parse (f.loadFileAsString());
        auto info = packInfoFrom (v["pack"]);
        if (info.id.isEmpty()) continue;
        std::vector<DrumPattern> list;
        if (auto* a = v["patterns"].getArray())
            for (auto& x : *a)
                if (auto p = DrumPattern::fromVar (x)) { p->source = "pack"; list.push_back (*p); }
        info.count = (int) list.size();
        packs.push_back ({ info, std::move (list) });
    }
    std::sort (packs.begin(), packs.end(), [] (auto& a, auto& b) { return a.first.name < b.first.name; });
}

std::vector<DrumPatterns::InstalledPack> DrumPatterns::installedPacks() const
{
    const juce::ScopedLock sl (lock);
    std::vector<InstalledPack> out;
    for (auto& [info, list] : packs) out.push_back (info);
    return out;
}

std::vector<DrumPattern> DrumPatterns::inPack (const juce::String& packId, int beats, int beatUnit) const
{
    const juce::ScopedLock sl (lock);
    std::vector<DrumPattern> out;
    for (auto& [info, list] : packs)
        if (info.id == packId)
            for (auto& p : list) if (beats == 0 || (p.beats == beats && p.beatUnit == beatUnit)) out.push_back (p);
    return out;
}

bool DrumPatterns::installPack (const InstalledPack& info, const juce::String& json, juce::String& error)
{
    const auto v = juce::JSON::parse (json);
    int good = 0;
    if (auto* a = v["patterns"].getArray())
        for (auto& x : *a) good += DrumPattern::fromVar (x).has_value() ? 1 : 0;
    if (good == 0) { error = "It isn't a pack of drum patterns RiffForge can read."; return false; }
    if (info.id.isEmpty() || ! info.id.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-_"))
    { error = "The pack's name isn't one RiffForge can keep."; return false; }
    {
        const juce::ScopedLock sl (lock);
        if (userFolder == juce::File()) { error = "There's no folder for your patterns yet."; return false; }
        auto dir = userFolder.getChildFile ("Packs");
        dir.createDirectory();
        auto* o = new juce::DynamicObject();
        auto* pk = new juce::DynamicObject();
        pk->setProperty ("id", info.id); pk->setProperty ("name", info.name); pk->setProperty ("credit", info.credit);
        pk->setProperty ("licence", info.licence); pk->setProperty ("version", info.version);
        o->setProperty ("pack", juce::var (pk));
        o->setProperty ("about", v["about"]);
        o->setProperty ("patterns", v["patterns"]);
        if (! dir.getChildFile (info.id + ".json").replaceWithText (juce::JSON::toString (juce::var (o))))
        { error = "Couldn't save it in " + dir.getFullPathName(); return false; }
        loadPacks();
    }
    sendChangeMessage();
    return true;
}

bool DrumPatterns::removePack (const juce::String& packId)
{
    {
        const juce::ScopedLock sl (lock);
        if (userFolder == juce::File() || packId.isEmpty()) return false;
        if (! userFolder.getChildFile ("Packs").getChildFile (packId + ".json").deleteFile()) return false;
        loadPacks();
    }
    sendChangeMessage();
    return true;
}

void DrumPatterns::saveUser() const
{
    if (userFolder == juce::File()) return;
    userFolder.createDirectory();
    juce::Array<juce::var> a;
    for (auto& p : user) a.add (p.toVar());
    auto* o = new juce::DynamicObject();
    o->setProperty ("version", 1);
    o->setProperty ("patterns", a);
    userFolder.getChildFile ("patterns.json").replaceWithText (juce::JSON::toString (juce::var (o)));
}

std::vector<DrumPattern> DrumPatterns::all() const
{
    const juce::ScopedLock sl (lock);
    auto out = builtIn;
    out.insert (out.end(), user.begin(), user.end());
    return out;
}

bool DrumPatterns::fitToMeter (DrumPart& d, int beats, int unit, juce::String& grouping) const
{
    unit = Riff::validUnit (unit);
    if (d.style == "Custom" || d.patternId.isEmpty()) return false;   // (drums that are off swap too, so they fit when turned on)
    const auto now = find (d.patternId);
    if (now && now->beats == beats && now->beatUnit == unit) return false;
    if (! now && unit == 4) return false;
    auto list = inGenre (now ? now->genre : d.genre, beats, unit);
    if (list.empty()) list = inGenre ({}, beats, unit);
    if (list.empty()) return false;
    // the one written to the grouping the riff has, if there is one
    const auto* pick = &list.front();
    const auto want = groupingText (parseGrouping (grouping, beats));
    for (auto& p : list) if (groupingText (parseGrouping (p.grouping, beats)) == want) { pick = &p; break; }
    const bool wasFill = d.fill, wasCrash = d.crashOnStart;
    const float intensity = d.intensity, variation = d.variation, humanize = d.humanize;
    pick->applyTo (d, beats);
    d.fill = wasFill; d.crashOnStart = wasCrash; d.intensity = intensity; d.variation = variation; d.humanize = humanize;
    if (unit != 4) grouping = pick->grouping;
    return true;
}

std::vector<DrumPattern> DrumPatterns::inGenre (const juce::String& genre, int beats, int beatUnit) const
{
    const juce::ScopedLock sl (lock);
    std::vector<DrumPattern> out;
    auto take = [&] (const std::vector<DrumPattern>& from)
    {
        for (auto& p : from)
            if ((genre.isEmpty() || p.genre == genre || (genre == "My Patterns" && p.source == "user")) && (beats == 0 || (p.beats == beats && p.beatUnit == beatUnit)))
                out.push_back (p);
    };
    if (genre == "My Patterns") take (user);
    else { take (builtIn); take (user); }
    return out;
}

std::optional<DrumPattern> DrumPatterns::find (const juce::String& id) const
{
    const juce::ScopedLock sl (lock);
    for (auto* list : { &builtIn, &user })
        for (auto& p : *list) if (p.id == id) return p;
    for (auto& [info, list] : packs)
        for (auto& p : list) if (p.id == id) return p;
    return std::nullopt;
}

std::optional<DrumPattern> DrumPatterns::findByName (const juce::String& name) const
{
    const juce::ScopedLock sl (lock);
    for (auto& p : builtIn) if (p.source == "riffforge" && p.name == name) return p;
    return std::nullopt;
}

int DrumPatterns::count (const juce::String& genre, int beats, int beatUnit) const { return (int) inGenre (genre, beats, beatUnit).size(); }

juce::String DrumPatterns::addUser (DrumPattern p, juce::String& error)
{
    if (p.hitCount() == 0) { error = "That pattern has no hits."; return {}; }
    if (p.name.trim().isEmpty()) p.name = "My pattern";
    if (p.genre.isEmpty() || ! genres().contains (p.genre)) p.genre = "My Patterns";
    p.source = "user";
    juce::String text;
    for (auto& l : p.steps) text << PatternText::encode (l) << "|";
    p.id = "user:" + juce::String::toHexString (text.hashCode64()) + juce::String::toHexString (juce::Random::getSystemRandom().nextInt (0xffff));
    {
        const juce::ScopedLock sl (lock);
        user.push_back (p);
        saveUser();
    }
    sendChangeMessage();
    return p.id;
}

bool DrumPatterns::removeUser (const juce::String& id)
{
    {
        const juce::ScopedLock sl (lock);
        auto it = std::find_if (user.begin(), user.end(), [&] (auto& p) { return p.id == id; });
        if (it == user.end()) return false;
        user.erase (it);
        saveUser();
    }
    sendChangeMessage();
    return true;
}

bool DrumPatterns::renameUser (const juce::String& id, const juce::String& name, const juce::String& genre)
{
    {
        const juce::ScopedLock sl (lock);
        auto it = std::find_if (user.begin(), user.end(), [&] (auto& p) { return p.id == id; });
        if (it == user.end()) return false;
        if (name.trim().isNotEmpty()) it->name = name.trim();
        if (genres().contains (genre)) it->genre = genre;
        saveUser();
    }
    sendChangeMessage();
    return true;
}

// ================================================================= PARTs
namespace DrumParts
{
const juce::StringArray& names()
{
    static const juce::StringArray n { "Intro", "Verse", "Chorus", "Bridge", "Breakdown", "Fill", "Ending" };
    return n;
}

DrumPattern make (const DrumPattern& s, const juce::String& part)
{
    DrumPattern p = s;
    const int spb = s.stepsPerBar(), len = s.length();
    if (len <= 0 || part.isEmpty() || part == "Verse") return p;
    auto& st = p.steps;
    auto count = [&] (int lane) { int n = 0; for (auto v : s.steps[(size_t) lane]) n += v != 0; return n; };
    // the lane that keeps time: the hats, or the ride when the groove's on it
    const int time = count (Lane::ride) > count (Lane::chh) ? Lane::ride : Lane::chh;
    auto clearAll = [&] { for (auto& l : st) std::fill (l.begin(), l.end(), (uint8_t) Step::off); };
    auto oneBar = [&]
    {
        p.bars = 1;
        for (auto& l : st) l.resize ((size_t) spb);
    };
    const int backbeat3 = (s.beats / 2) * 4;   // beat 3 in 4/4 (the half-time backbeat)

    if (part == "Intro")
    {
        const auto src = s.steps;
        clearAll();
        for (int k = 0; k < len; ++k)
        {
            const int i = k % spb;
            if (i % 4 == 0 && (src[(size_t) time][(size_t) k] || src[Lane::chh][(size_t) k] || src[Lane::ride][(size_t) k])) st[(size_t) time][(size_t) k] = Step::hit;
            if (i == 0) st[Lane::kick][(size_t) k] = Step::hit;
        }
        // a pickup into the riff after it on the last beat
        if (len >= 4) { st[Lane::snare][(size_t) (len - 2)] = Step::hit; st[Lane::snare][(size_t) (len - 1)] = Step::accent; }
    }
    else if (part == "Chorus")
    {
        for (int k = 0; k < len; ++k)
        {
            const int i = k % spb;
            // the time moves to the ride (an open hat becomes a ride accent)
            if (time == Lane::chh)
            {
                const auto h = std::max (st[Lane::chh][(size_t) k], st[Lane::ohh][(size_t) k]);
                if (h) st[Lane::ride][(size_t) k] = st[Lane::ohh][(size_t) k] ? (uint8_t) Step::accent : h;
                st[Lane::chh][(size_t) k] = st[Lane::ohh][(size_t) k] = Step::off;
            }
            if (st[Lane::snare][(size_t) k] == Step::hit && i % 4 == 0) st[Lane::snare][(size_t) k] = Step::accent;
        }
        st[Lane::crash][0] = Step::accent;
        if (p.bars >= 2) st[Lane::crash][(size_t) (len / 2)] = Step::hit;   // and halfway through a longer pattern
    }
    else if (part == "Bridge")
    {
        const auto src = s.steps;
        clearAll();
        for (int k = 0; k < len; ++k)
        {
            const int i = k % spb;
            if (i % 2 == 0 && (src[(size_t) time][(size_t) k] || src[Lane::ohh][(size_t) k] || i % 4 == 0)) st[(size_t) time][(size_t) k] = Step::hit;
            if (i == backbeat3) st[Lane::snare][(size_t) k] = Step::accent;
            if (i == 0 || (src[Lane::kick][(size_t) k] && i == backbeat3 + 2)) st[Lane::kick][(size_t) k] = Step::hit;   // 1, and the and-of-3 if the groove has it
        }
    }
    else if (part == "Breakdown")
    {
        // heavy and half time: the groove's kick, the snare on 3, crashes on every beat (accented on 1), no hats
        const auto src = s.steps;
        clearAll();
        for (int k = 0; k < len; ++k)
        {
            const int i = k % spb;
            if (src[Lane::kick][(size_t) k] || i == 0) st[Lane::kick][(size_t) k] = i == 0 ? (uint8_t) Step::accent : src[Lane::kick][(size_t) k];
            if (i == backbeat3) st[Lane::snare][(size_t) k] = Step::accent;
            if (i % 4 == 0) st[Lane::crash][(size_t) k] = i == 0 ? (uint8_t) Step::accent : (uint8_t) Step::hit;
        }
    }
    else if (part == "Fill")
    {
        oneBar();
        for (int i = spb / 2; i < spb; ++i)
        {
            for (int l = 0; l < Lane::count; ++l) st[(size_t) l][(size_t) i] = Step::off;
            if (i >= spb - 4) st[Lane::tom][(size_t) i] = i == spb - 1 ? (uint8_t) Step::accent : (uint8_t) Step::hit;
            else st[Lane::snare][(size_t) i] = (i % 4 == 0) ? (uint8_t) Step::accent : (uint8_t) Step::hit;
            if (i % 4 == 0) st[Lane::kick][(size_t) i] = Step::hit;
        }
    }
    else if (part == "Ending")
    {
        oneBar();
        clearAll();
        st[Lane::kick][0] = Step::accent;
        st[Lane::crash][0] = Step::accent;
    }
    return p;
}
}
