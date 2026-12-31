// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Project.h"
#include "DrumMaps.h"

// =====================================================================================
// Drum patterns for the Virtual Drummer, sorted by genre.
//
//   - RiffForge's own patterns (Resources/Patterns/riffforge.json)
//   - grooves from the Groove MIDI Dataset: real drummers, quantised into loops
//     (Resources/Patterns/groove.json, made by Tools/MakePatterns.cpp; CC BY 4.0)
//   - your own: MIDI files you import, kept next to RiffForge's settings
//
// A pattern is 1, 2 or 4 bars of 16th-note steps per lane, each step off, hit, accent or
// ghost. A riff keeps its own copy, so songs play the same on any computer.
// =====================================================================================
struct DrumPattern
{
    juce::String id;             // "rf:rock", "gmd:d3-s1-12", "user:<hash>"
    juce::String name, genre;
    juce::String source;         // "riffforge", "groove" or "user"
    juce::String credit;         // who made it, and the licence
    int beats = 4;               // quarter notes per bar (the riff's time signature)
    int bars = 1;                // 1, 2 or 4
    int bpm = 0;                 // the tempo it was played at (0: any)
    int unit = 16;               // swing: 16 = 16th swing, 8 = 8th-note shuffle
    float swing = 0;
    std::array<std::vector<uint8_t>, Lane::count> steps;   // beats * res * bars each
    int res = 4;                 // 2.4.6: steps to a beat (4 16ths, 3 or 6 triplets, 8 32nds)
    std::array<std::vector<uint8_t>, Lane::count> vel;     // 2.4.6: hits' own loudness (empty: none)
    std::array<std::vector<uint8_t>, Lane::count> art;     // 2.4.6: how hits are played (Art::; empty: none)
    std::array<std::vector<uint8_t>, Lane::count> feel;    // 2.4.6: hits' feel off the grid (DrumPart::feel; empty: none)
    int beatUnit = 4;            // 2.4.6: x/8 grooves (beats are eighths; listed only for riffs in x/8)
    juce::String grouping;       // 2.4.6: the beat grouping it's written to ("2+2+3"; empty: the usual one)

    int stepsPerBar() const { return beats * res; }
    int length() const { return (int) steps[0].size(); }
    int hitCount() const;
    juce::var toVar() const;
    static std::optional<DrumPattern> fromVar (const juce::var&);
    // Put it in a riff's drum part (fitting it to the riff's time signature).
    void applyTo (DrumPart&, int riffBeatsPerBar) const;
    // The riff's current part, as a pattern (for saving your edits as one of your patterns).
    static DrumPattern fromPart (const DrumPart&, int riffBeatsPerBar, int riffBeatUnit = 4);
};

// Reading drum MIDI files: General MIDI drum notes (plus the usual extras) onto the
// Virtual Drummer's lanes, quantised to 16ths, with swing worked out from the playing.
namespace MidiDrums
{
    struct Hit { double beat; int lane; int velocity; int art = 0; };   // art (2.4.6): Art::stick for a sidestick, Art::rim for a rimshot
    struct Performance
    {
        std::vector<Hit> hits;
        int beats = 4;           // quarter notes per bar
        double bpm = 120;
        int ignoredNotes = 0;    // notes that aren't drums the Virtual Drummer has
    };
    // bpmOverride: the tempo the file was really played at, when its tempo events are wrong.
    std::optional<Performance> read (const juce::MidiFile&, juce::String& error, double bpmOverride = 0, const DrumMap* map = nullptr);   // map: General MIDI when none
    int laneForNote (int note);   // -1: not a drum we play

    struct Grid
    {
        int beats = 4, unit = 16, bars = 0;
        float swing = 0;
        std::array<std::vector<uint8_t>, Lane::count> cells;   // the whole performance
        std::vector<uint8_t> snareArt;   // 2.4.6: how the snare's hits are played: Art::stick, Art::rim or 0 (as long as a lane, or empty: none)
        int stepsPerBar() const { return beats * 4; }
    };
    Grid quantise (const Performance&);
    // Moves the grid so bar lines fall where the groove's "one" is (kick on 1, snare on 2 and 4).
    void alignDownbeat (Grid&);

    struct Loop
    {
        std::vector<int> barIndex;   // the performance's bars that make the loop, in order
        float typicality = 0;        // how much of the performance plays it (0..1)
        int bars() const { return (int) barIndex.size(); }
    };
    // The groove: the shortest loop (1, 2 or 4 bars) that most of the performance plays,
    // made of its most typical bars (so fills and one-off variations are left out).
    Loop findLoop (const Grid&, int maxBars = 4);
    DrumPattern cut (const Grid&, const Loop&);
    // 2.4.6: marks the pattern's snare hits that are sidesticks or rimshots in the grid; from: the grid step each of its steps came from
    void markSnareArt (DrumPattern&, const Grid&, const std::vector<int>& from);

    // A whole MIDI file to one pattern. note says which bars were used, when it was long.
    // mapId: a drum map (DrumMaps.h), or "auto" to find which plugin's notes the file uses (2.4.6).
    std::optional<DrumPattern> importFile (const juce::File&, juce::String& error, juce::String& note, const juce::String& mapId = "auto");
    // 2.4.6: the same from MIDI already in memory (Guitar Pro drum tracks)
    std::optional<DrumPattern> importMidi (const juce::MidiFile&, const juce::String& name, juce::String& error, juce::String& note, const juce::String& mapId = "auto");
    // 2.4.6: a whole song's drums (one long MIDI file, from a drummer, a DAW or Guitar Pro) split
    // into its sections: phrases of phraseBars bars, each joined to the earlier section whose groove
    // it plays (verse, chorus... come out as A, B, A). Each section's pattern is its main groove.
    struct Section
    {
        int fromBar = 0, bars = 0;   // in the file (after any silent lead-in)
        int groove = 0;              // 0 = A, 1 = B, ...
    };
    struct SongSplit
    {
        std::vector<Section> sections;
        std::vector<DrumPattern> grooves;   // one per distinct groove, in order of first appearance
        int bars = 0, bpm = 0;
        juce::String map;                   // the drum map used (its name)
    };
    std::optional<SongSplit> splitSong (const juce::File&, juce::String& error, const juce::String& mapId = "auto", int phraseBars = 4);
    std::optional<SongSplit> splitSong (const juce::MidiFile&, const juce::String& fileName, juce::String& error, const juce::String& mapId = "auto", int phraseBars = 4);
    SongSplit splitGrid (const Grid&, int phraseBars = 4);
    float similarity (const DrumPattern&, const DrumPattern&);   // 0..1, the grooves (kick, snare, hats, ride); fills and crashes aside

    // The other way: a pattern as a General MIDI drum file (for using it in other apps).
    juce::MidiFile toMidi (const DrumPattern&, int repeats = 1);
}

class DrumPatterns : public juce::ChangeBroadcaster
{
public:
    static DrumPatterns& get();

    // Where your imported patterns are kept. Loads them.
    void setUserFolder (const juce::File&);
    juce::File getUserFolder() const { return userFolder; }

    static const juce::StringArray& genres();   // in menu order
    std::vector<DrumPattern> all() const;
    std::vector<DrumPattern> inGenre (const juce::String& genre, int beats = 0, int beatUnit = 4) const;   // beats 0: any (2.4.6: beatUnit, the riff's bottom number)
    std::optional<DrumPattern> find (const juce::String& id) const;
    // 2.4.6: a riff's time signature changed: a part from the library that doesn't fit it any more is swapped
    // for a groove of the same genre (or any) that does, and grouping gets the groove's beat grouping.
    // Edited parts (Custom) stay as they are. True when it swapped.
    bool fitToMeter (DrumPart&, int beatsPerBar, int beatUnit, juce::String& grouping) const;
    // Patterns from before 1.9.5 are named by style ("Rock", "Funk"...).
    std::optional<DrumPattern> findByName (const juce::String& name) const;
    int count (const juce::String& genre = {}, int beats = 0, int beatUnit = 4) const;

    juce::String addUser (DrumPattern, juce::String& error);   // returns its id
    bool removeUser (const juce::String& id);
    bool renameUser (const juce::String& id, const juce::String& name, const juce::String& genre);

    // ---- groove packs (2.4.2, "Get more grooves...": GroovePacks.h), kept in the user folder's Packs.
    // Their patterns aren't in the genre lists (there are hundreds): each pack has its own place in
    // the menu. A riff that plays one keeps it, by id, like any other pattern.
    struct InstalledPack { juce::String id, name, credit, licence; int version = 1, count = 0; };
    std::vector<InstalledPack> installedPacks() const;
    std::vector<DrumPattern> inPack (const juce::String& packId, int beats = 0, int beatUnit = 4) const;
    // Installs a pack from its file's contents (replacing an older version). False, with a reason, if it isn't one.
    bool installPack (const InstalledPack& info, const juce::String& json, juce::String& error);
    bool removePack (const juce::String& packId);

private:
    DrumPatterns();
    void saveUser() const;
    void loadPacks();   // lock held
    mutable juce::CriticalSection lock;
    std::vector<DrumPattern> builtIn, user;
    std::vector<std::pair<InstalledPack, std::vector<DrumPattern>>> packs;
    juce::File userFolder;
};

// Lane strings in pattern files: one character per step.
namespace PatternText
{
    juce::String encode (const std::vector<uint8_t>&);            // . x X g
    std::vector<uint8_t> decode (const juce::String&);
}

// PART (2.4.0, in the spirit of RiffWorks' InstantDrummer): a pattern is a session, a drummer
// playing a style, and each session has parts that go together, made from its groove:
//   Intro      sparse: the time on quarter notes, the kick on 1, no backbeat
//   Verse      the groove as it is
//   Chorus     bigger: the hats move to the ride, a crash on 1, the backbeat accented
//   Bridge     half time: the backbeat on 3, the time on 8ths
//   Breakdown  heavy half time: the groove's kick, the snare on 3, crashes on every beat
//   Fill       one bar: the groove for half a bar, then snare and toms into the next riff
//   Ending     one bar: a last hit, kick and crash on 1
namespace DrumParts
{
    const juce::StringArray& names();
    DrumPattern make (const DrumPattern& session, const juce::String& part);
}
