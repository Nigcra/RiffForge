// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "DrumMaps.h"
#include "DrumPatterns.h"

namespace DrumMaps
{
namespace
{
    constexpr const auto& kLaneNames = Lane::keys;

    DrumMap make (const char* id, const char* name, const char* about, std::initializer_list<std::pair<int, std::initializer_list<int>>> lanes)
    {
        DrumMap m;
        m.id = id; m.name = name; m.about = about;
        for (auto& [lane, notes] : lanes)
            for (int n : notes) if (n >= 0 && n < 128) m.lane[(size_t) n] = (int8_t) lane;
        return m;
    }

    std::vector<DrumMap> makeBuiltIn()
    {
        std::vector<DrumMap> v;
        // General MIDI drums (and the usual extras: Roland's hi-hat edges 22/26). MT Power Drum Kit,
        // and the standard notes of Addictive Drums and Steven Slate Drums, follow it.
        v.push_back (make ("gm", "General MIDI", "General MIDI drum notes (also MT Power Drum Kit, and most drum plugins' standard notes)", {
            { Lane::kick,  { 35, 36 } },
            { Lane::snare, { 37, 38, 39, 40 } },
            { Lane::chh,   { 22, 42 } },
            { Lane::pedal, { 44 } },
            { Lane::ohh,   { 26, 46 } },
            { Lane::tom1,  { 50 } }, { Lane::tom2, { 47, 48 } }, { Lane::tom3, { 45 } }, { Lane::tom4, { 43 } }, { Lane::tom5, { 41 } },
            { Lane::tom,   { 58 } },
            { Lane::crash, { 49 } }, { Lane::crash2, { 57 } }, { Lane::china, { 52 } }, { Lane::splash, { 55 } },
            { Lane::ride,  { 51, 59 } }, { Lane::bell, { 53 } } }));
        // Toontrack's default map, shared by Superior Drummer 3 and EZdrummer (2 and 3): every
        // articulation of each drum; chokes (the "mute" notes) aren't hits
        v.push_back (make ("toontrack", "EZdrummer / Superior Drummer", "Toontrack's default MIDI map (Superior Drummer 3, EZdrummer 2 and 3)", {
            { Lane::kick,  { 34, 35, 36 } },
            { Lane::snare, { 6, 33, 37, 38, 39, 40, 66, 67, 68, 69, 70, 71, 76, 125, 126, 127 } },
            { Lane::chh,   { 7, 8, 9, 10, 11, 18, 19, 20, 21, 22, 23, 42, 61, 62, 63, 119 } },
            { Lane::pedal, { 44 } },
            { Lane::ohh,   { 12, 13, 14, 15, 16, 17, 24, 25, 26, 46, 60, 64, 120, 121, 122, 123, 124 } },
            // the toms' centre hits have their own lanes; rimshots and the other articulations walk round the kit
            { Lane::tom1,  { 48 } }, { Lane::tom2, { 47 } }, { Lane::tom3, { 45 } }, { Lane::tom4, { 43 } }, { Lane::tom5, { 41 } },
            { Lane::tom,   { 72, 73, 74, 75, 77, 78, 79, 80, 81, 82 } },
            { Lane::crash, { 27, 28, 29, 31, 32, 49, 84, 85, 86, 87, 88, 89, 90, 91, 92, 93, 96, 97, 98, 99, 100,
                             101, 102, 103, 104, 105, 108, 109, 110, 111, 112 } },
            { Lane::crash2, { 57 } }, { Lane::china, { 52 } }, { Lane::splash, { 55 } },
            { Lane::ride,  { 30, 51, 59, 113, 114, 115, 116, 117 } }, { Lane::bell, { 53 } } }));
        // the sidestick: 37 in General MIDI and Toontrack's map; the rimshot: 40 (General MIDI's second snare,
        // the rim on Roland's e-kits: MidiDrums::read takes it for one only beside a plain snare)
        for (auto& m : v) { m.sidestick[37] = true; m.rimshot[40] = true; }
        // GetGood Drums' own ("GGD") mapping, as in Invasion and the One Kit Wonder kits
        v.push_back (make ("ggd", "GetGood Drums", "GetGood Drums' GGD mapping (Invasion, One Kit Wonder kits)", {
            { Lane::kick,  { 35, 36 } },
            { Lane::snare, { 37, 38, 39, 40, 41 } },
            { Lane::tom,   { 42, 43, 45, 46, 47 } },
            { Lane::chh,   { 48, 49, 54, 55 } },
            { Lane::ohh,   { 52, 53, 57 } },
            { Lane::crash, { 58, 61, 71, 77 } },
            { Lane::ride,  { 73, 74, 76 } } }));
        // XLN Addictive Drums 2's keymap (its own: the hi-hat sits on 48-59, where General MIDI has
        // toms and cymbals). Brush sweeps, chokes and the Flexi pieces aren't hits we have.
        v.push_back (make ("ad2", "Addictive Drums 2", "XLN Addictive Drums 2's default keymap", {
            { Lane::kick,  { 36 } },
            { Lane::snare, { 37, 38, 39, 40, 41, 42, 43, 44, 75 } },
            { Lane::chh,   { 7, 8, 9, 48, 49, 50, 51, 52, 53 } },
            { Lane::ohh,   { 54, 55, 56, 57, 58, 59 } },
            { Lane::tom,   { 65, 66, 67, 68, 69, 70, 71, 72 } },
            { Lane::ride,  { 45, 60, 61, 62, 84, 85, 86 } },
            { Lane::crash, { 46, 77, 79, 81, 89, 91, 93 } } }));
        return v;
    }

    // names for the snare played as a sidestick
    bool isStickName (const juce::String& s)
    {
        const auto n = s.toLowerCase().removeCharacters (" -_");
        return n == "sidestick" || n == "crossstick" || n == "xstick";
    }
    bool isRimshotName (const juce::String& s) { return s.toLowerCase().removeCharacters (" -_") == "rimshot"; }

    juce::File userMapsFolder() { return DrumPatterns::get().getUserFolder() == juce::File() ? juce::File() : DrumPatterns::get().getUserFolder().getChildFile ("DrumMaps"); }
}

const std::vector<DrumMap>& builtIn() { static const auto v = makeBuiltIn(); return v; }
const DrumMap& generalMidi() { return builtIn().front(); }

juce::String laneName (int lane) { return lane >= 0 && lane < Lane::count ? juce::String (kLaneNames[lane]) : juce::String ("none"); }

int laneFromName (const juce::String& s)
{
    const auto n = s.trim().toLowerCase();
    for (int i = 0; i < Lane::count; ++i) if (n == kLaneNames[i]) return i;
    if (n == "hihat" || n == "hi-hat" || n == "closed hat" || n == "closedhat" || n == "pedal") return Lane::chh;
    if (n == "open hat" || n == "openhat") return Lane::ohh;
    if (n == "toms") return Lane::tom;
    if (n == "bass drum" || n == "bd") return Lane::kick;
    return -1;
}

std::optional<DrumMap> fromJson (const juce::String& json, const juce::String& id, juce::String& error)
{
    const auto v = juce::JSON::parse (json);
    if (! v.isObject()) { error = "isn't a drum map (JSON with \"name\" and \"notes\")"; return std::nullopt; }
    DrumMap m;
    m.id = id;
    m.name = v["name"].toString().trim();
    m.about = v.getProperty ("about", "").toString();
    if (m.name.isEmpty()) m.name = id;
    auto* notes = v["notes"].getDynamicObject();
    if (notes == nullptr) { error = "has no \"notes\""; return std::nullopt; }
    int mapped = 0;
    for (auto& p : notes->getProperties())
    {
        const auto key = p.name.toString();
        if (! key.containsOnly ("0123456789")) continue;
        const int note = key.getIntValue();
        if (note < 0 || note > 127) continue;
        const bool stick = isStickName (p.value.toString());
        const bool rim = isRimshotName (p.value.toString());
        const auto lane = stick || rim ? (int) Lane::snare : laneFromName (p.value.toString());
        m.sidestick[(size_t) note] = stick;
        m.rimshot[(size_t) note] = rim;
        m.lane[(size_t) note] = (int8_t) lane;
        mapped += lane >= 0;
    }
    if (mapped == 0) { error = "doesn't put any note on a drum (kick, snare, sidestick, rimshot, chh, ohh, tom, crash, ride, or the 2.4.6 lanes: crash2, china, splash, bell, pedal, tom1-tom5)"; return std::nullopt; }
    return m;
}

juce::String toJson (const DrumMap& m)
{
    auto* notes = new juce::DynamicObject();
    for (int n = 0; n < 128; ++n) if (m.lane[(size_t) n] >= 0) notes->setProperty (juce::String (n), m.sidestick[(size_t) n] ? juce::String ("sidestick") : m.rimshot[(size_t) n] ? juce::String ("rimshot") : laneName (m.lane[(size_t) n]));
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", m.name);
    if (m.about.isNotEmpty()) o->setProperty ("about", m.about);
    o->setProperty ("notes", juce::var (notes));
    return juce::JSON::toString (juce::var (o));
}

std::vector<DrumMap> all()
{
    auto v = builtIn();
    const auto folder = userMapsFolder();
    if (folder.isDirectory())
        for (auto& f : folder.findChildFiles (juce::File::findFiles, false, "*.json"))
        {
            juce::String err;
            if (auto m = fromJson (f.loadFileAsString(), "user:" + f.getFileNameWithoutExtension(), err)) v.push_back (*m);
        }
    return v;
}

std::optional<DrumMap> find (const juce::String& id)
{
    for (auto& m : all()) if (m.id == id) return m;
    return std::nullopt;
}

Guess guess (const juce::MidiFile& file)
{
    // how often each note is played (on channel 10 when the file uses it)
    std::array<int, 128> count {};
    int onTen = 0, total = 0;
    for (int t = 0; t < file.getNumTracks(); ++t)
        for (auto* e : *file.getTrack (t))
            if (e->message.isNoteOn()) { ++total; onTen += e->message.getChannel() == 10; }
    for (int t = 0; t < file.getNumTracks(); ++t)
        for (auto* e : *file.getTrack (t))
            if (e->message.isNoteOn() && (onTen == 0 || e->message.getChannel() == 10)) ++count[(size_t) e->message.getNoteNumber()];
    Guess best { generalMidi(), 0 };
    float bestScore = -1;
    for (auto& m : all())
    {
        int known = 0, all = 0;
        std::array<int, Lane::count> perLane {};
        for (int n = 0; n < 128; ++n)
        {
            all += count[(size_t) n];
            if (const int l = m.laneFor (n); l >= 0) { known += count[(size_t) n]; perLane[(size_t) Lane::family (l)] += count[(size_t) n]; }
        }
        if (all == 0) break;
        // another plugin's map must find a groove in it: some kick and some snare
        if (m.id != "gm" && (perLane[(size_t) Lane::kick] == 0 || perLane[(size_t) Lane::snare] == 0)) continue;
        const auto busiest = (int) (std::max_element (perLane.begin(), perLane.end()) - perLane.begin());
        const float covered = (float) known / (float) all;
        const bool timekeeping = busiest == Lane::chh || busiest == Lane::ohh || busiest == Lane::ride;
        // (a margin: General MIDI, first, wins unless another map reads clearly more of the file;
        // one odd note, like a triangle another map happens to have, isn't enough)
        const float score = covered + (timekeeping ? 0.15f : 0.0f) - (m.id == "gm" ? 0.0f : 0.05f);
        if (score > bestScore) { bestScore = score; best = { m, covered }; }
    }
    return best;
}
}
