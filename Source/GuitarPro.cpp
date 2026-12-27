// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GuitarPro.h"
#include <map>
#include <stdexcept>

namespace GuitarPro
{
std::vector<int> Score::drumTracks() const
{
    std::vector<int> out;
    for (int i = 0; i < (int) tracks.size(); ++i) if (tracks[(size_t) i].drums) out.push_back (i);
    return out;
}

// ======================================================================== Guitar Pro 3-5
namespace
{
    struct Overrun {};

    // Little-endian reader over the file; any read past the end throws Overrun (a damaged file).
    struct In
    {
        const uint8_t* d; size_t n, pos = 0;
        void need (size_t k) const { if (pos + k > n) throw Overrun(); }
        void skip (size_t k) { need (k); pos += k; }
        uint8_t u8() { need (1); return d[pos++]; }
        int8_t i8() { return (int8_t) u8(); }
        bool boolean() { return u8() != 0; }
        int16_t i16() { need (2); const int v = d[pos] | (d[pos + 1] << 8); pos += 2; return (int16_t) v; }
        int32_t i32() { need (4); const uint32_t v = (uint32_t) d[pos] | ((uint32_t) d[pos + 1] << 8) | ((uint32_t) d[pos + 2] << 16) | ((uint32_t) d[pos + 3] << 24); pos += 4; return (int32_t) v; }
        juce::String chars (size_t k)
        {
            need (k);
            juce::String s;
            for (size_t i = 0; i < k; ++i) if (d[pos + i]) s << juce::String::charToString ((juce::juce_wchar) d[pos + i]); else break;   // (Latin-1)
            pos += k;
            return s;
        }
        // a byte for its length, then `size` bytes of room
        juce::String byteSizeString (size_t size) { const size_t len = u8(); auto s = chars (size); return s.substring (0, (int) len); }
        // an int for the room that follows, which starts with a length byte
        juce::String intByteSizeString()
        {
            const int room = i32();
            if (room <= 0) return {};
            if ((size_t) room > n) throw Overrun();
            const size_t len = u8();
            auto s = chars ((size_t) room - 1);
            return s.substring (0, (int) len);
        }
        juce::String intSizeString() { const int len = i32(); if (len < 0 || (size_t) len > n) throw Overrun(); return chars ((size_t) len); }
    };

    struct Binary
    {
        In in;
        int major = 5, minor = 0;
        bool v500() const { return major == 5 && minor == 0; }
        bool above500() const { return major == 5 && minor > 0; }

        Score score;
        struct TrackInfo { int strings = 6; };
        std::vector<TrackInfo> trackInfo;

        void version()
        {
            const auto v = in.byteSizeString (30);
            juce::String num = v.fromLastOccurrenceOf ("v", false, false);
            if (v.startsWith ("CLIPBOARD")) throw std::runtime_error ("This is a copied part of a tab (clipboard), not a song");
            if (! v.startsWith ("FICHIER GUITAR PRO")) throw std::runtime_error ("This isn't a Guitar Pro 3, 4 or 5 file");
            major = num.upToFirstOccurrenceOf (".", false, false).getIntValue();
            minor = num.fromFirstOccurrenceOf (".", false, false).substring (0, 1).getIntValue();
            if (major < 3 || major > 5) throw std::runtime_error (("Guitar Pro " + juce::String (major) + " files aren't supported (3, 4, 5, 6, 7 and 8 are)").toStdString());
            score.format = "Guitar Pro " + juce::String (major);
        }

        void info()
        {
            score.title = in.intByteSizeString();
            in.intByteSizeString();                       // subtitle
            score.artist = in.intByteSizeString();
            in.intByteSizeString();                       // album
            in.intByteSizeString();                       // words
            if (major == 5) in.intByteSizeString();      // music
            in.intByteSizeString();                       // copyright
            in.intByteSizeString();                       // tabbed by
            in.intByteSizeString();                       // instructions
            const int lines = in.i32();
            if (lines < 0 || lines > 10000) throw Overrun();
            for (int i = 0; i < lines; ++i) in.intByteSizeString();
        }

        void lyrics() { in.i32(); for (int i = 0; i < 5; ++i) { in.i32(); in.intSizeString(); } }

        std::array<int, 64> channels() { std::array<int, 64> instr {}; for (auto& c : instr) { c = in.i32(); in.skip (6 + 2); } return instr; }

        void color() { in.skip (4); }

        void marker (Bar& b) { b.marker = in.intByteSizeString().trim(); color(); }

        void headers (int count)
        {
            int existingAlt = 0;
            for (int i = 0; i < count; ++i)
            {
                if (major == 5 && i > 0) in.skip (1);
                const auto flags = in.u8();
                Bar b;
                if (i > 0) { b.numerator = score.bars.back().numerator; b.denominator = score.bars.back().denominator; }
                if (flags & 0x01) b.numerator = in.i8();
                if (flags & 0x02) b.denominator = in.i8();
                b.repeatOpen = (flags & 0x04) != 0;
                if (b.repeatOpen) existingAlt = 0;
                if (flags & 0x08) b.repeats = juce::jmax (0, (int) in.i8() - (major == 5 ? 1 : 0));
                if (major < 5)
                {
                    if (flags & 0x10) { const int v = in.u8(); b.alternatives = ((1 << v) - 1) ^ existingAlt; existingAlt |= b.alternatives; }
                    if (flags & 0x20) marker (b);
                    if (flags & 0x40) in.skip (2);       // key
                }
                else
                {
                    if (flags & 0x20) marker (b);
                    if (flags & 0x40) in.skip (2);       // key
                    if (flags & 0x10) b.alternatives = in.u8();
                    if (flags & 0x03) in.skip (4);       // beams
                    if ((flags & 0x10) == 0) in.skip (1);
                    in.skip (1);                         // triplet feel
                }
                if (b.numerator < 1 || b.numerator > 32 || b.denominator < 1 || b.denominator > 64) throw Overrun();
                score.bars.push_back (b);
            }
        }

        void tracks (int count, const std::array<int, 64>& instr)
        {
            juce::ignoreUnused (instr);
            for (int t = 0; t < count; ++t)
            {
                if (major == 5 && (t == 0 || v500())) in.skip (1);
                const auto flags = in.u8();
                Track tr;
                tr.name = in.byteSizeString (40).trim();
                TrackInfo ti;
                ti.strings = in.i32();
                if (ti.strings < 1 || ti.strings > 7) throw Overrun();
                in.skip (7 * 4);                         // tunings
                in.i32();                                // port
                const int channel = in.i32() - 1;        // (1-based, of 64)
                in.i32();                                // effect channel
                tr.drums = (flags & 0x01) != 0 || (channel >= 0 && channel % 16 == 9);
                in.i32(); in.i32();                      // frets, capo
                color();
                if (major == 5)
                {
                    in.i16();                            // display flags
                    in.u8(); in.u8(); in.u8();           // accentuation, bank, humanize
                    in.i32(); in.i32(); in.i32();
                    in.skip (12);
                    rseInstrument();
                    if (above500()) { in.skip (4); in.intByteSizeString(); in.intByteSizeString(); }   // equaliser, RSE effect
                }
                score.tracks.push_back (tr);
                trackInfo.push_back (ti);
            }
            if (major == 5) in.skip (v500() ? 2 : 1);
        }

        void rseInstrument() { in.i32(); in.i32(); in.i32(); if (v500()) { in.i16(); in.skip (1); } else in.i32(); }

        void bend() { in.i8(); in.i32(); const int points = in.i32(); if (points < 0 || points > 1000) throw Overrun(); in.skip ((size_t) points * 9); }

        void chord (int strings)
        {
            juce::ignoreUnused (strings);
            const bool newFormat = in.boolean();
            if (! newFormat)
            {
                in.intByteSizeString();
                if (in.i32() != 0) in.skip (6 * 4);
                return;
            }
            if (major == 3)
            {
                in.boolean(); in.skip (3);
                in.skip (5 * 4); in.boolean(); in.byteSizeString (22);
                in.skip (3 * 4); in.i32(); in.skip (6 * 4);
                in.i32(); in.skip (6 * 4);               // barres
                in.skip (7); in.skip (1);
                return;
            }
            in.boolean(); in.skip (3);
            in.skip (3);                                 // root, type, extension
            in.i32(); in.i32();                          // bass, tonality
            in.boolean(); in.byteSizeString (22);
            in.skip (3);                                 // fifth, ninth, eleventh
            in.i32(); in.skip (7 * 4);                   // first fret, frets
            in.u8(); in.skip (15);                       // barres
            in.skip (7); in.skip (1);                    // omissions
            in.skip (7); in.boolean();                   // fingerings, show
        }

        void beatEffects()
        {
            if (major == 3)
            {
                const auto f1 = in.u8();
                if (f1 & 0x20) { in.u8(); in.i32(); }    // tapping/slapping or tremolo bar
                if (f1 & 0x40) in.skip (2);              // stroke
                return;
            }
            const auto f1 = in.u8(), f2 = in.u8();
            if (f1 & 0x20) in.i8();
            if (f2 & 0x04) bend();                       // tremolo bar
            if (f1 & 0x40) in.skip (2);
            if (f2 & 0x02) in.i8();                      // pick stroke
        }

        double mixTable()   // returns a new tempo (0: none)
        {
            int volume, balance, chorus, reverb, phaser, tremolo, tempo;
            in.i8();                                     // instrument
            if (major == 5) { rseInstrument(); if (v500()) in.skip (1); }
            volume = in.i8(); balance = in.i8(); chorus = in.i8(); reverb = in.i8(); phaser = in.i8(); tremolo = in.i8();
            if (major == 5) in.intByteSizeString();      // tempo name
            tempo = in.i32();
            for (int v : { volume, balance, chorus, reverb, phaser, tremolo }) if (v >= 0) in.i8();
            if (tempo >= 0) { in.i8(); if (above500()) in.boolean(); }
            if (major >= 4) in.i8();                     // apply to all tracks
            if (major == 5) { in.i8(); if (above500()) { in.intByteSizeString(); in.intByteSizeString(); } }   // wah, RSE effect
            return tempo > 0 ? tempo : 0;
        }

        void grace() { in.skip (major == 5 ? 5 : 4); }

        void noteEffects()
        {
            if (major == 3)
            {
                const auto f = in.u8();
                if (f & 0x01) bend();
                if (f & 0x10) grace();
                return;
            }
            const auto f1 = in.u8(), f2 = in.u8();
            if (f1 & 0x01) bend();
            if (f1 & 0x10) grace();
            if (f2 & 0x04) in.i8();                      // tremolo picking
            if (f2 & 0x08) in.u8();                      // slide
            if (f2 & 0x10)                               // harmonic
            {
                const int type = in.i8();
                if (major == 5) { if (type == 2) in.skip (3); else if (type == 3) in.skip (1); }
            }
            if (f2 & 0x20) in.skip (2);                  // trill
        }

        // returns its velocity, 0 when it's a tie (the note before it, still sounding)
        int note (int& fret)
        {
            const auto flags = in.u8();
            int type = 1, dyn = 6;   // (forte)
            if (flags & 0x20) type = in.u8();
            if (major < 5 && (flags & 0x01)) in.skip (2);
            if (flags & 0x10) dyn = in.i8();
            if (flags & 0x20) fret = in.i8();
            if (flags & 0x80) in.skip (2);
            if (major == 5 && (flags & 0x01)) in.skip (8);
            if (major == 5) in.u8();
            if (flags & 0x08) noteEffects();
            if (type == 2) return 0;
            int vel = juce::jlimit (1, 127, 15 + 16 * (juce::jlimit (1, 8, dyn) - 1));
            if (flags & 0x04) vel = juce::jmax (1, vel / 2);           // ghost note
            if (flags & 0x40 || (major == 5 && (flags & 0x02))) vel = juce::jmin (127, vel + 16);   // accents
            if (type == 3) vel = juce::jmax (1, vel / 2);              // dead note
            return vel;
        }

        // one beat; returns its length in quarters (0 for an empty one)
        double beat (Track& tr, int strings, int bar, double at)
        {
            const auto flags = in.u8();
            int status = 1;
            if (flags & 0x40) status = in.u8();
            const int dur = in.i8();
            double q = 4.0 / std::pow (2.0, juce::jlimit (-2, 6, dur + 2));   // -2 whole ... 4 64th
            if (flags & 0x01) q *= 1.5;
            if (flags & 0x20)
            {
                const int n = in.i32();
                static const std::map<int, int> times { { 3, 2 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 9, 8 }, { 10, 8 }, { 11, 8 }, { 12, 8 }, { 13, 8 } };
                if (auto it = times.find (n); it != times.end()) q *= (double) it->second / n;
            }
            if (flags & 0x02) chord (strings);
            if (flags & 0x04) in.intByteSizeString();
            if (flags & 0x08) beatEffects();
            if (flags & 0x10) if (const double bpm = mixTable(); bpm > 0 && bar == 0 && at == 0) score.bpm = bpm;
            const auto used = in.u8();
            for (int s = 0; s < strings; ++s)
                if (used & (1 << (6 - s)))
                {
                    int fret = 0;
                    const int vel = note (fret);
                    if (tr.drums && vel > 0 && fret > 0 && fret < 128) tr.hits.push_back ({ bar, at, fret, vel });
                }
            if (major == 5) { const auto f2 = in.i16(); if (f2 & 0x0800) in.u8(); }
            return status == 0 ? 0.0 : q;
        }

        void measures()
        {
            const int voices = major == 5 ? 2 : 1;
            for (int b = 0; b < (int) score.bars.size(); ++b)
                for (size_t t = 0; t < score.tracks.size(); ++t)
                {
                    for (int v = 0; v < voices; ++v)
                    {
                        const int beats = in.i32();
                        if (beats < 0 || beats > 4096) throw Overrun();
                        double at = 0;
                        for (int k = 0; k < beats; ++k) at += beat (score.tracks[t], trackInfo[t].strings, b, at);
                    }
                    if (major == 5) { if (in.pos < in.n) in.u8(); }   // line break
                }
        }

        void song()
        {
            version();
            info();
            if (major == 3) in.boolean();                // triplet feel
            if (major == 4) { in.boolean(); lyrics(); }
            if (major == 5)
            {
                lyrics();
                if (above500()) { in.i32(); in.i32(); in.skip (11); }   // RSE master effect
                in.skip (4 * 2 + 4 * 4 + 4 + 2);         // page setup
                for (int i = 0; i < 10; ++i) in.intByteSizeString();
                in.intByteSizeString();                  // tempo name
            }
            score.bpm = juce::jlimit (20, 400, (int) in.i32());
            if (major == 5) { if (above500()) in.boolean(); in.i8(); in.i32(); }
            else { in.i32(); if (major == 4) in.i8(); }  // key (and octave)
            const auto instr = channels();
            if (major == 5) { in.skip (19 * 2); in.i32(); }   // directions, master reverb
            const int bars = in.i32(), count = in.i32();
            if (bars < 1 || bars > 5000 || count < 1 || count > 128) throw Overrun();
            headers (bars);
            tracks (count, instr);
            measures();
        }
    };
}

std::optional<Score> readBinary (const void* data, size_t size, juce::String& error)
{
    Binary b { In { static_cast<const uint8_t*> (data), size } };
    try { b.song(); }
    catch (const Overrun&) { error = "This Guitar Pro file is damaged or cut short"; return std::nullopt; }
    catch (const std::exception& e) { error = juce::String (e.what()); return std::nullopt; }
    return b.score;
}

// ======================================================================== Guitar Pro 6: .gpx
std::optional<juce::MemoryBlock> unpackGpx (const void* data, size_t size, juce::String& error)
{
    const auto* src = static_cast<const uint8_t*> (data);
    auto get32 = [] (const uint8_t* p) { return (int32_t) ((uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24)); };
    if (size < 8) { error = "This Guitar Pro 6 file is empty"; return std::nullopt; }
    std::vector<uint8_t> fs;
    if (std::memcmp (src, "BCFZ", 4) == 0)
    {
        const int expected = get32 (src + 4);
        if (expected <= 0 || expected > 256 * 1024 * 1024) { error = "This Guitar Pro 6 file is damaged"; return std::nullopt; }
        fs.reserve ((size_t) expected);
        size_t bit = 8 * 8;   // (after the header and the length)
        const size_t bits = size * 8;
        auto readBit = [&] () -> int { if (bit >= bits) throw Overrun(); const int b = (src[bit / 8] >> (7 - (int) (bit % 8))) & 1; ++bit; return b; };
        auto readBits = [&] (int n) { int v = 0; for (int i = 0; i < n; ++i) v = (v << 1) | readBit(); return v; };
        auto readReversed = [&] (int n) { int v = 0; for (int i = 0; i < n; ++i) v |= readBit() << i; return v; };
        try
        {
            while ((int) fs.size() < expected)
            {
                if (readBits (1) == 1)
                {   // a copy of what came `offset` bytes back
                    const int word = readBits (4);
                    const int offset = readReversed (word), len = readReversed (word);
                    if (offset <= 0 || offset > (int) fs.size()) throw Overrun();
                    const size_t from = fs.size() - (size_t) offset;
                    const int n = juce::jmin (offset, len);
                    for (int i = 0; i < n; ++i) fs.push_back (fs[from + (size_t) i]);
                }
                else
                {
                    const int n = readReversed (2);
                    for (int i = 0; i < n; ++i) fs.push_back ((uint8_t) readBits (8));
                }
            }
        }
        catch (const Overrun&) {}   // (the stream may end a few bits early)
        if (fs.size() < 4 || std::memcmp (fs.data(), "BCFS", 4) != 0) { error = "This Guitar Pro 6 file is damaged"; return std::nullopt; }
        fs.erase (fs.begin(), fs.begin() + 4);
    }
    else if (std::memcmp (src, "BCFS", 4) == 0) fs.assign (src + 4, src + size);
    else { error = "This isn't a Guitar Pro 6 file"; return std::nullopt; }

    // the little file system: 4 KB sectors; a file's entry names its sectors
    constexpr size_t sector = 0x1000;
    for (size_t at = sector; at + 0x94 + 4 <= fs.size(); at += sector)
    {
        if (get32 (&fs[at]) != 2) continue;
        juce::String name;
        for (size_t i = 0; i < 127 && fs[at + 4 + i]; ++i) name << juce::String::charToString ((juce::juce_wchar) fs[at + 4 + i]);
        const int fileSize = get32 (&fs[at + 0x8c]);
        if (fileSize < 0 || (size_t) fileSize > fs.size()) { error = "This Guitar Pro 6 file is damaged"; return std::nullopt; }
        juce::MemoryBlock file;
        for (size_t k = 0;; ++k)
        {
            const size_t ptr = at + 0x94 + 4 * k;
            if (ptr + 4 > fs.size()) break;
            const int s = get32 (&fs[ptr]);
            if (s == 0) break;
            const size_t off = (size_t) s * sector;
            if (s < 0 || off >= fs.size()) { error = "This Guitar Pro 6 file is damaged"; return std::nullopt; }
            if (name == "score.gpif" && (int) file.getSize() < fileSize) file.append (&fs[off], juce::jmin (sector, fs.size() - off));
        }
        if (name == "score.gpif") { file.setSize ((size_t) juce::jmin (fileSize, (int) file.getSize())); return file; }
    }
    error = "This Guitar Pro 6 file has no score in it";
    return std::nullopt;
}

// ======================================================================== GP6-8: score.gpif
int gp6DrumNote (int element, int variation)
{
    // elements 0-16 of Guitar Pro 6's drum kit, each with up to 3 variations, as General MIDI
    static const int table[17][3] = {
        { 36, 36, 36 },   // kick
        { 38, 38, 37 },   // snare: hit, rim shot, side stick
        { 56, 56, 56 },   // cowbell low
        { 56, 56, 56 },   // cowbell medium
        { 56, 56, 56 },   // cowbell high
        { 43, 43, 43 },   // tom very low (floor)
        { 45, 45, 45 },   // tom low
        { 47, 47, 47 },   // tom medium
        { 48, 48, 48 },   // tom high
        { 50, 50, 50 },   // tom very high
        { 42, 46, 46 },   // hi-hat: closed, half, open
        { 44, 44, 44 },   // pedal hi-hat
        { 57, 57, 57 },   // crash medium (hit, choke)
        { 49, 49, 49 },   // crash high
        { 55, 55, 55 },   // splash
        { 51, 59, 53 },   // ride: middle, edge, bell
        { 52, 52, 52 } }; // china
    if (element < 0 || element >= 17) return 38;
    return table[element][juce::jlimit (0, 2, variation)];
}

namespace
{
    std::vector<int> ids (const juce::String& s)
    {
        std::vector<int> out;
        for (auto& t : juce::StringArray::fromTokens (s, " \t\r\n", "")) if (t.isNotEmpty()) out.push_back (t.getIntValue());
        return out;
    }
    const juce::XmlElement* child (const juce::XmlElement* e, const char* name) { return e != nullptr ? e->getChildByName (name) : nullptr; }
    juce::String text (const juce::XmlElement* e, const char* name) { auto* c = child (e, name); return c != nullptr ? c->getAllSubText().trim() : juce::String(); }
    // the elements of a list (<Notes><Note id=...>...) by their id
    std::map<int, const juce::XmlElement*> byId (const juce::XmlElement* root, const char* list, const char* item)
    {
        std::map<int, const juce::XmlElement*> m;
        if (auto* l = child (root, list)) for (auto* e : l->getChildWithTagNameIterator (item)) m[e->getIntAttribute ("id", -1)] = e;
        return m;
    }
    const juce::XmlElement* property (const juce::XmlElement* note, const char* name)
    {
        if (auto* ps = child (note, "Properties")) for (auto* p : ps->getChildWithTagNameIterator ("Property")) if (p->getStringAttribute ("name") == name) return p;
        return nullptr;
    }
}

std::optional<Score> readGpif (const juce::String& xml, juce::String& error)
{
    auto doc = juce::parseXML (xml);
    if (doc == nullptr || ! doc->hasTagName ("GPIF")) { error = "The score in this Guitar Pro file can't be read"; return std::nullopt; }
    Score s;
    s.format = "Guitar Pro " + juce::String (text (doc.get(), "GPVersion").upToFirstOccurrenceOf (".", false, false).getIntValue() >= 7 ? "7" : "6");
    auto* score = child (doc.get(), "Score");
    s.title = text (score, "Title");
    s.artist = text (score, "Artist");
    if (auto* autos = child (child (doc.get(), "MasterTrack"), "Automations"))
        for (auto* a : autos->getChildWithTagNameIterator ("Automation"))
            if (text (a, "Type") == "Tempo" && text (a, "Bar").getIntValue() == 0) { s.bpm = juce::jlimit (20.0, 400.0, text (a, "Value").upToFirstOccurrenceOf (" ", false, false).getDoubleValue()); break; }

    // tracks: which are drums, and (GP7-8) the drum kit's articulations in order
    std::vector<std::vector<int>> articulations;
    if (auto* tl = child (doc.get(), "Tracks"))
        for (auto* t : tl->getChildWithTagNameIterator ("Track"))
        {
            Track tr;
            tr.name = text (t, "Name");
            auto* set = child (t, "InstrumentSet");
            std::vector<int> arts;
            if (auto* els = child (set, "Elements"))
                for (auto* el : els->getChildWithTagNameIterator ("Element"))
                    if (auto* al = child (el, "Articulations"))
                        for (auto* ar : al->getChildWithTagNameIterator ("Articulation")) arts.push_back (text (ar, "OutputMidiNumber").getIntValue());
            const auto inst = child (t, "Instrument") != nullptr ? child (t, "Instrument")->getStringAttribute ("ref") : juce::String();
            const auto* gm = child (t, "GeneralMidi");
            tr.drums = text (set, "Type") == "drumKit" || inst == "drmkt" || (gm != nullptr && gm->getStringAttribute ("table") == "Percussion")
                    || text (gm, "PrimaryChannel").getIntValue() == 9;
            s.tracks.push_back (tr);
            articulations.push_back (arts);
        }
    if (s.tracks.empty()) { error = "This Guitar Pro file has no tracks"; return std::nullopt; }

    const auto bars = byId (doc.get(), "Bars", "Bar"), voices = byId (doc.get(), "Voices", "Voice"), beats = byId (doc.get(), "Beats", "Beat"),
               notes = byId (doc.get(), "Notes", "Note"), rhythms = byId (doc.get(), "Rhythms", "Rhythm");
    auto rhythmQuarters = [&] (int id)
    {
        auto it = rhythms.find (id);
        if (it == rhythms.end()) return 1.0;
        static const std::map<juce::String, double> values { { "Whole", 4.0 }, { "Half", 2.0 }, { "Quarter", 1.0 }, { "Eighth", 0.5 }, { "16th", 0.25 },
                                                             { "32nd", 0.125 }, { "64th", 0.0625 }, { "128th", 0.03125 } };
        const auto v = values.find (text (it->second, "NoteValue"));
        double q = v != values.end() ? v->second : 1.0;
        if (auto* dot = child (it->second, "AugmentationDot")) q *= dot->getIntAttribute ("count", 1) >= 2 ? 1.75 : 1.5;
        if (auto* tup = child (it->second, "PrimaryTuplet")) if (const int n = tup->getIntAttribute ("num", 1), d = tup->getIntAttribute ("den", 1); n > 0 && d > 0) q *= (double) d / n;
        return q;
    };
    static const std::map<juce::String, int> dynamics { { "PPP", 15 }, { "PP", 31 }, { "P", 47 }, { "MP", 63 }, { "MF", 79 }, { "F", 95 }, { "FF", 111 }, { "FFF", 127 } };

    int existingAlt = 0;
    if (auto* mbs = child (doc.get(), "MasterBars"))
        for (auto* mb : mbs->getChildWithTagNameIterator ("MasterBar"))
        {
            Bar b;
            const auto time = text (mb, "Time");
            b.numerator = juce::jlimit (1, 32, time.upToFirstOccurrenceOf ("/", false, false).getIntValue());
            b.denominator = juce::jlimit (1, 64, time.fromFirstOccurrenceOf ("/", false, false).getIntValue());
            if (auto* r = child (mb, "Repeat"))
            {
                b.repeatOpen = r->getBoolAttribute ("start");
                if (r->getBoolAttribute ("end")) b.repeats = juce::jmax (1, r->getIntAttribute ("count", 2) - 1);
            }
            if (b.repeatOpen) existingAlt = 0;
            for (int n : ids (text (mb, "AlternateEndings"))) if (n >= 1 && n <= 16) b.alternatives |= 1 << (n - 1);
            juce::ignoreUnused (existingAlt);
            if (auto* sec = child (mb, "Section")) b.marker = text (sec, "Text").isNotEmpty() ? text (sec, "Text") : text (sec, "Letter");
            const int barIndex = (int) s.bars.size();
            const auto perTrack = ids (text (mb, "Bars"));
            for (size_t t = 0; t < s.tracks.size() && t < perTrack.size(); ++t)
            {
                if (! s.tracks[t].drums) continue;
                auto bar = bars.find (perTrack[t]);
                if (bar == bars.end()) continue;
                for (int vid : ids (text (bar->second, "Voices")))
                {
                    auto voice = voices.find (vid);
                    if (vid < 0 || voice == voices.end()) continue;
                    double at = 0;
                    int velocity = 79;
                    for (int bid : ids (text (voice->second, "Beats")))
                    {
                        auto beat = beats.find (bid);
                        if (beat == beats.end()) continue;
                        const auto* be = beat->second;
                        if (auto d = dynamics.find (text (be, "Dynamic")); d != dynamics.end()) velocity = d->second;
                        const bool grace = child (be, "GraceNotes") != nullptr;
                        const double len = grace ? 0.0 : rhythmQuarters (child (be, "Rhythm") != nullptr ? child (be, "Rhythm")->getIntAttribute ("ref") : -1);
                        for (int nid : ids (text (be, "Notes")))
                        {
                            auto note = notes.find (nid);
                            if (note == notes.end()) continue;
                            const auto* ne = note->second;
                            if (auto* tie = child (ne, "Tie"); tie != nullptr && tie->getBoolAttribute ("destination")) continue;
                            int midi = -1;
                            const auto& arts = articulations[t];
                            if (auto* ia = child (ne, "InstrumentArticulation"); ia != nullptr && ! arts.empty())
                            {
                                const int k = ia->getAllSubText().getIntValue();
                                if (k >= 0 && k < (int) arts.size()) midi = arts[(size_t) k];
                            }
                            if (midi < 0)
                                if (auto* el = property (ne, "Element"))
                                    midi = gp6DrumNote (text (el, "Element").getIntValue(), property (ne, "Variation") != nullptr ? text (property (ne, "Variation"), "Variation").getIntValue() : 0);
                            if (midi < 0) if (auto* m = property (ne, "Midi")) midi = text (m, "Number").getIntValue();
                            if (midi <= 0 || midi > 127) continue;
                            int vel = velocity;
                            if (text (ne, "AntiAccent").isNotEmpty()) vel = juce::jmax (1, vel / 2);   // ghost note
                            if (text (ne, "Accent").getIntValue() != 0) vel = juce::jmin (127, vel + 16);
                            s.tracks[t].hits.push_back ({ barIndex, at, midi, vel });
                        }
                        at += len;
                    }
                }
            }
            s.bars.push_back (b);
        }
    if (s.bars.empty()) { error = "This Guitar Pro file has no bars"; return std::nullopt; }
    return s;
}

// ======================================================================== the file, and its drums
std::optional<Score> read (const juce::File& f, juce::String& error)
{
    juce::MemoryBlock data;
    if (! f.existsAsFile() || f.getSize() > 64 * 1024 * 1024 || ! f.loadFileAsData (data) || data.getSize() < 8)
    { error = "Couldn't read " + f.getFileName(); return std::nullopt; }
    const auto* d = static_cast<const char*> (data.getData());
    std::optional<Score> s;
    if (std::memcmp (d, "BCFZ", 4) == 0 || std::memcmp (d, "BCFS", 4) == 0)
    {
        if (auto gpif = unpackGpx (data.getData(), data.getSize(), error)) s = readGpif (gpif->toString(), error);
    }
    else if (d[0] == 'P' && d[1] == 'K')
    {
        juce::MemoryInputStream mis (data, false);
        juce::ZipFile zip (mis);
        const int i = zip.getIndexOfFileName ("Content/score.gpif");
        std::unique_ptr<juce::InputStream> in (i >= 0 ? zip.createStreamForEntry (i) : nullptr);
        if (in == nullptr) { error = f.getFileName() + " has no score in it"; return std::nullopt; }
        s = readGpif (in->readEntireStreamAsString(), error);
    }
    else s = readBinary (data.getData(), data.getSize(), error);
    if (s && s->title.isEmpty()) s->title = f.getFileNameWithoutExtension();
    if (! s && error.isNotEmpty()) error = f.getFileName() + ": " + error;
    return s;
}

std::vector<int> playOrder (const std::vector<Bar>& bars)
{
    std::vector<int> order;
    std::map<int, int> taken;   // repeat ends: times gone back so far
    int start = 0, pass = 0;
    for (int i = 0; i < (int) bars.size() && order.size() < 20000;)
    {
        const auto& b = bars[(size_t) i];
        if (b.repeatOpen && start != i) { start = i; pass = 0; }
        const bool play = b.alternatives == 0 || ((b.alternatives >> juce::jmin (pass, 30)) & 1) != 0;
        if (play) order.push_back (i);
        if (play && b.repeats > 0)
        {
            auto& n = taken[i];
            if (n < b.repeats) { ++n; ++pass; i = start; continue; }
            n = 0; pass = 0; start = i + 1;
        }
        ++i;
    }
    return order;
}

juce::MidiFile drumMidi (const Score& s, int track)
{
    juce::MidiFile mf;
    if (track < 0 || track >= (int) s.tracks.size() || ! s.tracks[(size_t) track].drums) return mf;
    constexpr int tpq = 960;
    mf.setTicksPerQuarterNote (tpq);
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::lround (60000000.0 / juce::jmax (20.0, s.bpm))), 0);
    // the track's hits, bar by bar
    std::vector<std::vector<const Hit*>> inBar (s.bars.size());
    for (auto& h : s.tracks[(size_t) track].hits) if (h.bar >= 0 && h.bar < (int) inBar.size()) inBar[(size_t) h.bar].push_back (&h);
    double at = 0;
    int num = 0, den = 0;
    for (int b : playOrder (s.bars))
    {
        const auto& bar = s.bars[(size_t) b];
        const double tick = at * tpq;
        if (bar.numerator != num || bar.denominator != den)
        {
            num = bar.numerator; den = bar.denominator;
            seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (num, den), tick);
        }
        if (bar.marker.isNotEmpty()) seq.addEvent (juce::MidiMessage::textMetaEvent (6, bar.marker), tick);
        for (auto* h : inBar[(size_t) b])
        {
            if (h->at >= bar.quarters() - 1.0e-6) continue;   // (a voice that runs past the bar line)
            const double t = (at + h->at) * tpq;
            seq.addEvent (juce::MidiMessage::noteOn (10, h->note, (juce::uint8) juce::jlimit (1, 127, h->velocity)), t);
            seq.addEvent (juce::MidiMessage::noteOff (10, h->note), t + tpq / 8);
        }
        at += bar.quarters();
    }
    seq.updateMatchedPairs();
    mf.addTrack (seq);
    return mf;
}
}
