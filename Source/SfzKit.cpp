// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "SfzKit.h"
#include "Project.h"
#include <sfizz.hpp>

SfzKitPlayer::SfzKitPlayer() : synth (std::make_unique<sfz::Sfizz>())
{
    synth->setNumVoices (256);          // multi-mic kits start a dozen or more voices per hit
    synth->setPreloadSize (8192);
    prepare (48000.0, 512);
}

SfzKitPlayer::~SfzKitPlayer() = default;

bool SfzKitPlayer::load (const juce::File& sfzFile, const KitLaneMap& m, juce::String& error)
{
    map = m;
    loaded = false;
    groupsTagged = false;
    if (! sfzFile.existsAsFile()) { error = "The kit file is missing: " + sfzFile.getFullPathName(); return false; }
    // 2.4.6: each drum on its own output, for the KIT MIXER; the kit as it is if that doesn't work out
    int tagged = 0;
    bool stick = false, rim = false;
    const auto text = tagOutputs (sfzFile, map, tagged, &stick, &rim);
    if (! stick) map.sidestick = -1;   // (the snare plays instead)
    if (! rim) map.rimshot = -1;
    if (tagged > 0 && synth->loadSfzString (sfzFile.getFullPathName().toStdString(), text) && synth->getNumRegions() > 0)
        groupsTagged = true;
    else if (! synth->loadSfzFile (sfzFile.getFullPathName().toStdString()) || synth->getNumRegions() == 0)
    {
        error = "This kit couldn't be read. Try deleting it and downloading it again.";
        return false;
    }
    loaded = true;
    return true;
}

namespace
{
    // an SFZ note: a number, or a name like c4, f#2, eb-1 (c4 = 60)
    int sfzNote (const juce::String& v)
    {
        const auto t = v.trim().toLowerCase();
        if (t.isEmpty()) return -1;
        if (t.containsOnly ("0123456789")) return t.getIntValue();
        static const int base[] { 9, 11, 0, 2, 4, 5, 7 };   // a b c d e f g
        const auto c = t[0];
        if (c < 'a' || c > 'g') return -1;
        int n = base[c - 'a'], i = 1;
        if (t[i] == '#') { ++n; ++i; } else if (t[i] == 'b') { --n; ++i; }
        const auto oct = t.substring (i);
        if (oct.isEmpty() || ! oct.containsOnly ("-0123456789")) return -1;
        return n + (oct.getIntValue() + 1) * 12;
    }

    // the file with comments taken out, #define worked in and #include files put in (relative to the
    // kit's own folder; an include's name can use a define)
    using Defines = std::vector<std::pair<juce::String, juce::String>>;
    juce::String applyDefines (juce::String line, const Defines& defs)
    {
        if (line.containsChar ('$')) for (auto& d : defs) line = line.replace (d.first, d.second);
        return line;
    }
    void inlineSfz (const juce::File& f, const juce::File& root, juce::String& out, Defines& defs, int depth)
    {
        if (depth > 16 || ! f.existsAsFile()) return;
        const auto text = f.loadFileAsString();
        juce::String clean;
        clean.preallocateBytes ((size_t) text.length() + 16);
        for (int i = 0; i < text.length();)
        {
            if (text[i] == '/' && text[i + 1] == '/') { while (i < text.length() && text[i] != '\n') ++i; continue; }
            if (text[i] == '/' && text[i + 1] == '*') { const int e = text.indexOf (i + 2, "*/"); i = e < 0 ? text.length() : e + 2; clean << ' '; continue; }
            const int next = [&] { int j = i; while (j < text.length() && text[j] != '/') ++j; return j; }();
            if (next > i) { clean << text.substring (i, next); i = next; }
            else { clean << "/"; ++i; }
        }
        for (auto line : juce::StringArray::fromLines (clean))
        {
            const auto t = line.trim();
            if (t.startsWith ("#define"))
            {
                auto rest = t.substring (7).trim();
                const auto name = rest.upToFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf ("\t", false, false);
                auto value = applyDefines (rest.substring (name.length()).trim(), defs);
                defs.erase (std::remove_if (defs.begin(), defs.end(), [&] (auto& x) { return x.first == name; }), defs.end());   // (defined again: the new value)
                defs.push_back ({ name, value });
                std::stable_sort (defs.begin(), defs.end(), [] (auto& x, auto& y) { return x.first.length() > y.first.length(); });   // ($KICK2 before $KICK)
                continue;
            }
            // (a line can have several includes, and settings after them: the DRS and Muldjord kits do)
            while (line.contains ("#include"))
            {
                out << applyDefines (line.upToFirstOccurrenceOf ("#include", false, false), defs);
                const auto quoted = line.fromFirstOccurrenceOf ("#include", false, false).fromFirstOccurrenceOf ("\"", false, false);
                const auto name = applyDefines (quoted.upToFirstOccurrenceOf ("\"", false, false), defs).replaceCharacter ('\\', '/');
                inlineSfz (root.getChildFile (name), root, out, defs, depth + 1);
                line = quoted.fromFirstOccurrenceOf ("\"", false, false);
            }
            out << applyDefines (line, defs) << "\n";
        }
    }
}

std::string SfzKitPlayer::tagOutputs (const juce::File& sfzFile, const KitLaneMap& map, int& regionsTagged, bool* sidestick, bool* rimshot)
{
    regionsTagged = 0;
    if (sidestick != nullptr) *sidestick = false;
    if (rimshot != nullptr) *rimshot = false;
    juce::String flat;
    Defines defs;
    inlineSfz (sfzFile, sfzFile.getParentDirectory(), flat, defs, 0);
    if (flat.isEmpty()) return {};
    // which mixer group plays each note (the notes RiffForge sends: Engine, Drums)
    std::map<int, int> groupOf;
    for (int lane = 0; lane < Lane::count; ++lane)
        for (juce::uint32 h = 0; h < 4; ++h)
            for (float pos : { 0.0f, 0.3f, 0.6f, 0.9f })
                if (const int n = map.noteFor (lane, pos, h); n >= 0 && ! groupOf.count (n)) groupOf[n] = Lane::mixGroup (lane);
    for (int n : { map.sidestick, map.rimshot }) if (n >= 0 && ! groupOf.count (n)) groupOf[n] = Lane::mixGroup (Lane::snare);
    // headers and what each sets (a region gets its key from itself, its group, master or global)
    juce::String out;
    out.preallocateBytes ((size_t) flat.length() + 4096);
    int offset = 0;
    std::map<juce::String, juce::String> global, master, group;
    juce::String header, body;
    auto keyOf = [] (const juce::String& seg, std::map<juce::String, juce::String>& into)
    {
        for (auto* name : { "key", "lokey", "hikey" })
        {
            const juce::String pat = juce::String (name) + "=";
            for (int at = seg.indexOf (pat); at >= 0; at = seg.indexOf (at + 1, pat))
                if (at == 0 || juce::CharacterFunctions::isWhitespace (seg[at - 1]))
                    into[name] = seg.substring (at + pat.length()).upToFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf ("\t", false, false)
                                                                    .upToFirstOccurrenceOf ("\n", false, false).upToFirstOccurrenceOf ("\r", false, false);
        }
        for (auto* name : { "default_path", "sample" })   // (file names can have spaces: up to the next setting or the line's end)
        {
            const juce::String pat = juce::String (name) + "=";
            const int at = seg.indexOf (pat);
            if (at < 0) continue;
            auto v = seg.substring (at + pat.length()).upToFirstOccurrenceOf ("\n", false, false).upToFirstOccurrenceOf ("\r", false, false);
            if (const int eq = v.indexOfChar ('='); eq >= 0) v = v.substring (0, eq).trimEnd().upToLastOccurrenceOf (" ", false, false);
            into[name] = v.trim().replaceCharacter ('\\', '/');
        }
        const juce::String no = "note_offset=", oo = "octave_offset=";
        if (seg.contains (no)) into["note_offset"] = seg.fromFirstOccurrenceOf (no, false, false).upToFirstOccurrenceOf (" ", false, false).trim();
        if (seg.contains (oo)) into["octave_offset"] = seg.fromFirstOccurrenceOf (oo, false, false).upToFirstOccurrenceOf (" ", false, false).trim();
    };
    std::map<juce::String, juce::String> control;
    auto flush = [&]
    {
        if (header == "region")
        {
            std::map<juce::String, juce::String> r = global;
            for (auto& [k, v] : master) r[k] = v;
            for (auto& [k, v] : group) r[k] = v;
            keyOf (body, r);
            int key = r.count ("key") ? sfzNote (r["key"]) : r.count ("lokey") ? sfzNote (r["lokey"]) : r.count ("hikey") ? sfzNote (r["hikey"]) : -1;
            if (key >= 0) key -= control["note_offset"].getIntValue() + 12 * control["octave_offset"].getIntValue();   // (the note that's sent)
            if (key >= 0 && (key == map.sidestick || key == map.rimshot)
                && sfzFile.getParentDirectory().getChildFile (control["default_path"] + r["sample"]).existsAsFile())
            {
                const auto name = r["sample"].toLowerCase().removeCharacters (" -_");
                const bool isRimshot = name.contains ("rimshot");
                // ("Snare_rim": the DRS Kit's name for its sidestick)
                if (sidestick != nullptr && key == map.sidestick && ! isRimshot && (name.contains ("stick") || name.contains ("snarerim"))) *sidestick = true;
                if (rimshot != nullptr && key == map.rimshot && isRimshot) *rimshot = true;
            }
            const auto it = groupOf.find (key);
            const int out1 = it == groupOf.end() ? 0 : 1 + it->second;
            if (out1 > 0) ++regionsTagged;
            out << body << "\noutput=" << out1 << "\n";
        }
        else
        {
            if (header == "global") { global.clear(); master.clear(); group.clear(); keyOf (body, global); }
            else if (header == "master") { master.clear(); group.clear(); keyOf (body, master); }
            else if (header == "group") { group.clear(); keyOf (body, group); }
            else if (header == "control") keyOf (body, control);
            out << body;
        }
        body = {};
    };
    while (offset < flat.length())
    {
        const int lt = flat.indexOf (offset, "<");
        const int gt = lt < 0 ? -1 : flat.indexOf (lt, ">");
        if (lt < 0 || gt < 0) { body << flat.substring (offset); break; }
        body << flat.substring (offset, lt);
        flush();
        header = flat.substring (lt + 1, gt).trim().toLowerCase();
        out << "<" << header << ">";
        offset = gt + 1;
    }
    flush();
    return out.toStdString();
}

void SfzKitPlayer::prepare (double sampleRate, int block)
{
    maxBlock = juce::jmax (32, block);
    rate = sampleRate;
    synth->setSampleRate ((float) sampleRate);
    synth->setSamplesPerBlock (maxBlock);
    bufL.assign ((size_t) maxBlock, 0.0f);
    bufR.assign ((size_t) maxBlock, 0.0f);
    outBufs.assign (12, std::vector<float> ((size_t) maxBlock, 0.0f));
}

void SfzKitPlayer::setOffline (bool offline)
{
    if (offline) synth->enableFreeWheeling(); else synth->disableFreeWheeling();
}

int SfzKitPlayer::numRegions() const { return synth->getNumRegions(); }
int SfzKitPlayer::numActiveVoices() const { return synth->getNumActiveVoices(); }

int KitLaneMap::noteFor (int lane, float barPos, juce::uint32 hits, int art) const
{
    auto or_ = [] (int own, int instead) { return own >= 0 ? own : instead; };
    switch (lane)
    {
        case Lane::kick:   return kick;
        case Lane::snare:  return art == Art::stick ? or_ (sidestick, snare) : art == Art::rim ? or_ (rimshot, snare) : snare;
        case Lane::chh:    return hatClosed;
        case Lane::ohh:    return hatOpen;
        case Lane::ride:   return ride;
        case Lane::crash:  return (hits & 1) ? crash2 : crash1;
        case Lane::tom:    return barPos < 0.5f ? tomHigh : barPos < 0.9f ? tomMid : tomFloor;
        case Lane::crash2: return or_ (crash2, crash1);
        case Lane::china:  return or_ (china, crash2 >= 0 ? crash2 : crash1);
        case Lane::splash: return or_ (splash, crash1);
        case Lane::bell:   return or_ (rideBell, ride);
        case Lane::pedal:  return or_ (hatPedal, hatClosed);
        default: break;
    }
    if (lane >= Lane::tom1 && lane <= Lane::tom5)
    {
        const int i = lane - Lane::tom1;
        if (toms[i] >= 0) return toms[i];
        // the nearest tom the kit has, then the three the old tom lane uses
        for (int d = 1; d < 5; ++d)
        {
            if (i + d < 5 && toms[i + d] >= 0) return toms[i + d];
            if (i - d >= 0 && toms[i - d] >= 0) return toms[i - d];
        }
        return i < 2 ? tomHigh : i < 3 ? tomMid : tomFloor;
    }
    return -1;
}

bool KitLaneMap::hasOwn (int lane) const
{
    switch (lane)
    {
        case Lane::crash2: return crash2 >= 0 && crash2 != crash1;
        case Lane::china:  return china >= 0;
        case Lane::splash: return splash >= 0;
        case Lane::bell:   return rideBell >= 0 && rideBell != ride;
        case Lane::pedal:  return hatPedal >= 0 && hatPedal != hatClosed;
        default: break;
    }
    if (lane >= Lane::tom1 && lane <= Lane::tom5) return toms[lane - Lane::tom1] >= 0;
    return lane >= 0 && lane < Lane::count;
}

void SfzKitPlayer::trigger (int lane, int vel, float barPos, juce::uint32 hit, int art)
{
    if (! loaded) return;
    if (map.hatCC >= 0 && (lane == Lane::chh || lane == Lane::pedal)) synth->cc (0, map.hatCC, map.hatClosedValue);
    if (map.hatCC >= 0 && lane == Lane::ohh)
    {   // 2.4.6: half open is half way to closed, just a crack most of the way
        const float shut = art == Art::half ? 0.5f : art == Art::crack ? 0.8f : 0.0f;
        synth->cc (0, map.hatCC, juce::roundToInt ((float) map.hatOpenValue + ((float) map.hatClosedValue - (float) map.hatOpenValue) * shut));
    }
    const int note = map.noteFor (lane, barPos, hit, art);
    if (art == Art::stick && lane == Lane::snare && map.sidestick < 0) vel = juce::roundToInt ((float) vel * 0.6f);   // (no sidestick in this kit: a softer snare)
    if (note < 0) return;
    lastNote[(size_t) lane] = note + 1;
    // No note-off: drum hits ring out on their own (and some kits' cymbals aren't one-shots,
    // so a note-off would cut them short).
    synth->noteOn (0, note, juce::jlimit (1, 127, vel));
}

void SfzKitPlayer::choke (int lane)
{
    if (! loaded || lane < 0 || lane >= (int) lastNote.size() || lastNote[(size_t) lane] <= 0) return;
    synth->noteOff (0, lastNote[(size_t) lane] - 1, 0);
}

void SfzKitPlayer::render (float* L, float* R, int n, float gain)
{
    if (! loaded) return;
    int done = 0;
    while (done < n)
    {
        const int chunk = juce::jmin (maxBlock, n - done);
        float* outs[12];
        for (size_t c = 0; c < 12; ++c) { std::fill (outBufs[c].begin(), outBufs[c].begin() + chunk, 0.0f); outs[c] = outBufs[c].data(); }
        synth->renderBlock (outs, (size_t) chunk, groupsTagged ? 6 : 1);
        for (int o = 0; o < (groupsTagged ? 6 : 1); ++o)
        {
            const float g = gain * (o == 0 ? 1.0f : mix[(size_t) (o - 1)]);
            juce::FloatVectorOperations::addWithMultiply (L + done, outs[2 * o], g, chunk);
            juce::FloatVectorOperations::addWithMultiply (R + done, outs[2 * o + 1], g, chunk);
        }
        done += chunk;
    }
}

void SfzKitPlayer::silence() { synth->allSoundOff(); }
