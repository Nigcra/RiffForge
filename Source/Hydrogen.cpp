// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Hydrogen.h"

namespace Hydrogen
{
namespace
{
    constexpr int ticksPerQuarter = 48, ticksPer16th = 12;

    // Hydrogen's default kit (GMRockKit), for old files whose notes name only an instrument number
    const char* kGmRockKit[] = { "Kick", "Stick", "Snare", "Hand Clap", "Snare Rimshot", "Floor Tom", "Hat Closed", "Tom 2",
                                 "Hat Pedal", "Tom 1", "Hat Open", "Cowbell", "Ride", "Crash", "Ride 2", "Splash", "Hat Semi-Open", "Bell" };

    juce::String child (const juce::XmlElement& e, const char* tag) { return e.getChildElementAllSubText (tag, {}).trim(); }

    std::optional<DrumPattern> readPattern (const juce::XmlElement& pe, const std::map<int, juce::String>& instruments, File& out)
    {
        const int size = child (pe, "size").getIntValue();
        int denominator = child (pe, "denominator").getIntValue();
        if (denominator <= 0) denominator = 4;
        if (size <= 0) return std::nullopt;
        // bars and beats (quarter notes): a pattern longer than a 4/4 bar is several bars of 4/4
        int beats = 4, bars = 1;
        if (size > ticksPerQuarter * 4 && size % (ticksPerQuarter * 4) == 0) bars = size / (ticksPerQuarter * 4);
        else if (size % ticksPerQuarter == 0) beats = size / ticksPerQuarter;
        else return std::nullopt;   // a bar of half-beats (5/8...): not a grid RiffForge has yet
        if (beats < 1 || beats > 16 || bars > 64) return std::nullopt;

        DrumPattern p;
        p.name = child (pe, "name");
        if (p.name.isEmpty()) p.name = "Hydrogen pattern";
        p.beats = beats; p.bars = bars; p.unit = 16;
        const int len = p.stepsPerBar() * bars;
        for (auto& lane : p.steps) lane.assign ((size_t) len, 0);
        int hits = 0;
        if (auto* notes = pe.getChildByName ("noteList"))
            for (auto* n : notes->getChildWithTagNameIterator ("note"))
            {
                if (child (*n, "note_off") == "true") continue;
                // which drum: the note's instrument type (newer files), else the instrument's name
                juce::String what = child (*n, "type");
                const int inst = child (*n, "instrument").getIntValue();
                if (what.isEmpty()) { auto it = instruments.find (inst); what = it != instruments.end() ? it->second : juce::String(); }
                if (what.isEmpty() && inst >= 0 && inst < (int) std::size (kGmRockKit)) what = kGmRockKit[inst];
                const int lane = laneForName (what);
                if (lane < 0) { ++out.unknownNotes; continue; }
                const int pos = child (*n, "position").getIntValue();
                if (pos % ticksPer16th != 0) ++out.offGrid;
                const int step = (int) std::lround ((double) pos / ticksPer16th);
                if (step < 0 || step >= len) continue;
                const double vel = child (*n, "velocity").getDoubleValue();
                const uint8_t s = vel >= 0.9 ? Step::accent : vel > 0 && vel < 0.45 ? Step::ghost : Step::hit;
                auto& cell = p.steps[(size_t) lane][(size_t) step];
                if (cell == 0 || s == Step::accent)
                {
                    cell = s;
                    if (lane == Lane::snare)
                    {   // 2.4.6: "Stick", "Side Stick"... stay a sidestick, "Snare Rimshot" a rimshot
                        const bool stick = what.containsIgnoreCase ("stick") && ! what.containsIgnoreCase ("snare");
                        const bool rim = what.removeCharacters (" -_").containsIgnoreCase ("rimshot");
                        auto& a = p.art[(size_t) lane];
                        if ((stick || rim) && a.empty()) a.assign ((size_t) len, 0);
                        if (! a.empty()) a[(size_t) step] = rim ? Art::rim : stick ? Art::stick : Art::normal;
                    }
                }
                ++hits;
            }
        if (hits == 0) return std::nullopt;
        return p;
    }
}

int laneForName (const juce::String& s)
{
    const auto n = s.toLowerCase();
    auto has = [&] (const char* w) { return n.contains (w); };
    // drum-machine shorthand as a word of its own ("BD Big", "SD Tight", "OH", "CH 2")
    juce::StringArray words; words.addTokens (n, " _-.0123456789", "");
    words.removeEmptyStrings();
    if (words.contains ("bd") || words.contains ("kd")) return Lane::kick;
    if (words.contains ("sd")) return Lane::snare;
    if (words.contains ("oh") || words.contains ("ohh")) return Lane::ohh;
    if (words.contains ("ch") || words.contains ("chh") || words.contains ("ph")) return Lane::chh;
    if (has ("kick") || has ("bass drum") || has ("bassdrum")) return Lane::kick;
    if (has ("hat") || has ("hh"))
        return has ("open") ? Lane::ohh : has ("pedal") || has ("foot") ? Lane::pedal : Lane::chh;   // semi-open: still a closed hat here
    if (has ("ride") || has ("bell")) return has ("cowbell") ? -1 : has ("bell") ? Lane::bell : Lane::ride;
    if (has ("china")) return Lane::china;
    if (has ("splash")) return Lane::splash;
    if (has ("crash") || has ("cymbal")) return n.containsChar ('2') ? Lane::crash2 : Lane::crash;
    if (has ("tom"))
        return has ("floor") ? Lane::tom4 : has ("high") || has ("hi ") || n.endsWith ("hi") ? Lane::tom1
             : has ("mid") ? Lane::tom2 : has ("low") || has ("lo ") || n.endsWith ("lo") ? Lane::tom3 : Lane::tom;
    if (has ("snare") || has ("stick") || has ("rim") || has ("clap")) return Lane::snare;
    return -1;
}

bool isHydrogenFile (const juce::File& f) { return f.hasFileExtension ("h2pattern;h2song"); }

std::optional<File> parse (const juce::String& xml, const juce::String& fileName, juce::String& error)
{
    auto doc = juce::parseXML (xml);
    if (doc == nullptr) { error = fileName + " isn't a Hydrogen file (it isn't XML)."; return std::nullopt; }
    File out;
    std::map<int, juce::String> instruments;
    if (auto* list = doc->getChildByName ("instrumentList"))
        for (auto* i : list->getChildWithTagNameIterator ("instrument"))
            instruments[child (*i, "id").getIntValue()] = child (*i, "name");

    if (doc->hasTagName ("drumkit_pattern"))
    {
        auto* pe = doc->getChildByName ("pattern");
        if (pe == nullptr) { error = fileName + " has no pattern in it."; return std::nullopt; }
        auto p = readPattern (*pe, instruments, out);
        if (! p) { error = fileName + ": the pattern is empty, or in a time signature RiffForge can't play yet."; return std::nullopt; }
        // its style, when it names one of ours ("Pop", "Rock"...)
        if (auto* tags = pe->getChildByName ("tags"))
            for (auto* t : tags->getChildWithTagNameIterator ("tag"))
                if (DrumPatterns::genres().contains (t->getAllSubText().trim())) { p->genre = t->getAllSubText().trim(); break; }
        out.name = p->name;
        out.patterns.push_back (*p);
        return out;
    }
    if (doc->hasTagName ("song"))
    {
        out.name = child (*doc, "name");
        if (out.name.isEmpty() || out.name == "Untitled Song") out.name = juce::File::createFileWithoutCheckingPath (fileName).getFileNameWithoutExtension();
        out.bpm = (int) std::lround (child (*doc, "bpm").getDoubleValue());
        if (auto* list = doc->getChildByName ("patternList"))
            for (auto* pe : list->getChildWithTagNameIterator ("pattern"))
                if (auto p = readPattern (*pe, instruments, out)) { p->bpm = out.bpm; out.patterns.push_back (*p); }
        if (auto* seq = doc->getChildByName ("patternSequence"))
            for (auto* g : seq->getChildWithTagNameIterator ("group"))
                for (auto* id : g->getChildWithTagNameIterator ("patternID"))
                {   // (several patterns at once in a group: the first is named)
                    out.sequence.add (id->getAllSubText().trim());
                    break;
                }
        if (out.patterns.empty()) { error = fileName + " has no patterns RiffForge can play."; return std::nullopt; }
        return out;
    }
    error = fileName + " isn't a Hydrogen pattern or song.";
    return std::nullopt;
}

std::optional<File> read (const juce::File& f, juce::String& error)
{
    if (! f.existsAsFile()) { error = "Couldn't find " + f.getFileName() + "."; return std::nullopt; }
    return parse (f.loadFileAsString(), f.getFileName(), error);
}
}
