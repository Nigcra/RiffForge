// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioImport.h"
#include "velociloops.h"
#include "TimeStretch.h"

namespace AudioImport
{
namespace
{
    constexpr juce::int64 kMaxLoopBytes = 64 * 1024 * 1024;   // real loops are a few MB at most
    constexpr double kTicksPerQuarter = 15360.0;              // REX PPQ: 15360 ticks per quarter note
    constexpr int kMaxSliceFrames = 1 << 24;                  // (any one slice: ~6 minutes at 44.1k)

    juce::String vlReason (VLError e)
    {
        switch (e)
        {
            case VL_ERROR_FILE_TOO_NEW:     return "it was made by a newer version of ReCycle than RiffForge can read";
            case VL_ERROR_ZERO_LOOP_LENGTH: return "it doesn't say how long the loop is";
            case VL_ERROR_OUT_OF_MEMORY:    return "there isn't enough memory for it";
            default:                        return "it's damaged or not a REX loop (" + juce::String (vl_error_string (e)) + ")";
        }
    }

    // A VelociLoops handle that's always closed
    struct Handle
    {
        VLFile f = nullptr;
        ~Handle() { if (f != nullptr) vl_close (f); }
    };
}

bool isLoopFile (const juce::File& f) { return f.hasFileExtension ("rx2;rex;rcy"); }
bool isAudioFile (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;rx2;rex;rcy"); }

std::unique_ptr<Loop> readLoop (const juce::File& file, juce::String& error)
{
    if (! file.existsAsFile()) { error = file.getFileName() + " can't be found."; return nullptr; }
    if (file.getSize() > kMaxLoopBytes) { error = file.getFileName() + " is too big to be a loop (over 64 MB)."; return nullptr; }
    juce::MemoryBlock mb;
    if (! file.loadFileAsData (mb)) { error = "Couldn't read " + file.getFileName() + "."; return nullptr; }
    auto loop = readLoop (mb.getData(), mb.getSize(), error);
    if (loop == nullptr) error = "Couldn't open " + file.getFileName() + ": " + error + ".";
    return loop;
}

std::unique_ptr<Loop> readLoop (const void* data, size_t size, juce::String& error)
{
    if (data == nullptr || size == 0 || size > (size_t) kMaxLoopBytes) { error = "it's empty or too big"; return nullptr; }
    try
    {
        Handle h;
        VLError e = VL_OK;
        h.f = vl_open_from_memory (data, size, &e);
        if (h.f == nullptr) { error = vlReason (e); return nullptr; }
        VLFileInfo info {};
        if ((e = vl_get_info (h.f, &info)) != VL_OK) { error = vlReason (e); return nullptr; }
        if (info.sample_rate < 8000 || info.sample_rate > 192000 || info.tempo <= 0 || info.ppq_length <= 0 || info.slice_count <= 0)
        {
            error = info.slice_count <= 0 ? "it has no slices to play" : "it has no tempo or length";
            return nullptr;
        }
        auto loop = std::make_unique<Loop>();
        loop->sampleRate = info.sample_rate;
        loop->bpm = info.tempo / 1000.0;
        loop->beatsPerBar = juce::jlimit (1, 32, info.time_sig_num > 0 ? info.time_sig_num : 4);
        loop->beatUnit = info.time_sig_den == 8 || info.time_sig_den == 2 || info.time_sig_den == 16 ? info.time_sig_den : 4;
        loop->lengthQuarters = info.ppq_length / kTicksPerQuarter;
        std::vector<float> l, r;
        for (int i = 0; i < info.slice_count; ++i)
        {
            VLSliceInfo si {};
            if (vl_get_slice_info (h.f, i, &si) != VL_OK) continue;
            if ((si.flags & VL_SLICE_FLAG_MUTED) != 0) continue;   // muted in ReCycle: not played
            const int frames = vl_get_slice_frame_count (h.f, i);
            if (frames <= 0 || frames > kMaxSliceFrames) continue;
            l.assign ((size_t) frames, 0.0f); r.assign ((size_t) frames, 0.0f);
            int32_t got = 0;
            if (vl_decode_slice (h.f, i, l.data(), r.data(), 0, frames, &got) != VL_OK || got <= 0) continue;
            Slice s;
            s.quarters = si.ppq_pos / kTicksPerQuarter;
            s.audio.setSize (2, got);
            s.audio.copyFrom (0, 0, l.data(), got);
            s.audio.copyFrom (1, 0, info.channels == 2 ? r.data() : l.data(), got);
            loop->slices.push_back (std::move (s));
        }
        if (loop->slices.empty()) { error = "none of its slices could be read"; return nullptr; }
        std::sort (loop->slices.begin(), loop->slices.end(), [] (const Slice& a, const Slice& b) { return a.quarters < b.quarters; });
        return loop;
    }
    catch (const std::exception&) { error = "there isn't enough memory for it"; }
    catch (...) { error = "it couldn't be read"; }
    return nullptr;
}

juce::AudioBuffer<float> render (const Loop& loop, double bpm, double seconds)
{
    if (bpm <= 0) bpm = loop.bpm;
    const double sr = loop.sampleRate;
    const double samplesPerQuarter = sr * 60.0 / bpm;
    const double passLen = loop.lengthQuarters * samplesPerQuarter;
    const int total = (int) std::ceil (seconds > 0 ? seconds * sr : passLen);
    juce::AudioBuffer<float> out (2, juce::jmax (1, total));
    out.clear();
    if (total <= 0 || passLen < 1) return out;
    const int fade = juce::jmax (1, (int) (sr * 0.004));   // 4 ms where a slice is cut short
    const int passes = (int) std::ceil ((double) total / passLen) + 1;
    for (int p = 0; p < passes; ++p)
        for (size_t i = 0; i < loop.slices.size(); ++i)
        {
            const auto& s = loop.slices[i];
            const double start = p * passLen + s.quarters * samplesPerQuarter;
            const double nextQ = i + 1 < loop.slices.size() ? loop.slices[i + 1].quarters : loop.lengthQuarters + loop.slices.front().quarters;
            const double end = p * passLen + nextQ * samplesPerQuarter;
            const int at = (int) std::lround (start);
            if (at >= total) continue;
            const int room = juce::jmax (0, (int) std::lround (end) - at);   // up to the next slice
            const int len = juce::jmin (s.audio.getNumSamples(), room, total - at);
            if (len <= 0 || at < 0) continue;
            const bool cut = len < s.audio.getNumSamples();
            for (int c = 0; c < 2; ++c)
            {
                out.addFrom (c, at, s.audio, c, 0, len);
                if (cut) out.applyGainRamp (c, at + juce::jmax (0, len - fade), juce::jmin (fade, len), 1.0f, 0.0f);
            }
        }
    return out;
}

TempoInfo tempoFromName (const juce::String& fileName)
{
    TempoInfo t;
    // "96bpm", "96 BPM", "96_bpm", "bpm96", "bpm_96" (in tempo range)
    const auto s = fileName.toLowerCase();
    for (int at = s.indexOf ("bpm"); at >= 0; at = s.indexOf (at + 3, "bpm"))
    {
        auto digitsBefore = [&]
        {
            int e = at - 1;
            while (e >= 0 && (s[e] == ' ' || s[e] == '_' || s[e] == '-')) --e;
            int b = e;
            while (b >= 0 && (juce::CharacterFunctions::isDigit (s[b]) || s[b] == '.')) --b;
            return e > b ? s.substring (b + 1, e + 1) : juce::String();
        };
        auto digitsAfter = [&]
        {
            int b = at + 3;
            while (b < s.length() && (s[b] == ' ' || s[b] == '_' || s[b] == '-')) ++b;
            int e = b;
            while (e < s.length() && (juce::CharacterFunctions::isDigit (s[e]) || s[e] == '.')) ++e;
            return e > b ? s.substring (b, e) : juce::String();
        };
        for (auto n : { digitsBefore(), digitsAfter() })
            if (const double v = n.getDoubleValue(); v >= 40 && v <= 300) { t.bpm = v; t.from = "its name"; return t; }
    }
    return t;
}

TempoInfo tempoFromMetadata (const juce::StringPairArray& m, double seconds)
{
    TempoInfo t;
    auto num = [&] (const char* k) { return m.getValue (k, {}).getDoubleValue(); };
    if (m.containsKey (juce::WavAudioFormat::acidBeats) || m.containsKey (juce::WavAudioFormat::acidTempo))
    {
        t.from = "ACID";
        t.oneShot = m.getValue (juce::WavAudioFormat::acidOneShot, "0").getIntValue() != 0;
        t.beats = (int) num (juce::WavAudioFormat::acidBeats);
        t.numerator = (int) num (juce::WavAudioFormat::acidNumerator);
        t.denominator = (int) num (juce::WavAudioFormat::acidDenominator);
        t.bpm = num (juce::WavAudioFormat::acidTempo);
        if ((t.bpm < 20 || t.bpm > 400) && t.beats > 0 && seconds > 0) t.bpm = t.beats * 60.0 / seconds;   // (some loops only say their beats)
    }
    else if (m.containsKey (juce::AiffAudioFormat::appleBeats))
    {
        t.from = "Apple Loops";
        t.oneShot = m.getValue (juce::AiffAudioFormat::appleOneShot, "0").getIntValue() != 0;
        t.beats = (int) num (juce::AiffAudioFormat::appleBeats);
        t.numerator = (int) num (juce::AiffAudioFormat::appleNumerator);
        t.denominator = (int) num (juce::AiffAudioFormat::appleDenominator);
        if (t.beats > 0 && seconds > 0) t.bpm = t.beats * 60.0 / seconds;
    }
    if (t.oneShot || t.bpm < 20 || t.bpm > 400) t.bpm = 0;
    t.bpm = std::round (t.bpm * 100.0) / 100.0;
    return t;
}

TempoInfo tempoInfo (const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    if (std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file)); r != nullptr && r->sampleRate > 0)
    {
        auto t = tempoFromMetadata (r->metadataValues, (double) r->lengthInSamples / r->sampleRate);
        if (t.bpm > 0 || t.oneShot) return t;
    }
    return tempoFromName (file.getFileNameWithoutExtension());
}

std::unique_ptr<Audio> read (const juce::File& file, double bpm, double seconds, juce::String& error)
{
    if (! file.existsAsFile()) { error = file.getFileName() + " can't be found."; return nullptr; }
    auto out = std::make_unique<Audio>();
    if (isLoopFile (file))
    {
        auto loop = readLoop (file, error);
        if (loop == nullptr) return nullptr;
        out->sampleRate = loop->sampleRate;
        out->loopBpm = loop->bpm;
        out->loopBars = loop->bars();
        out->audio = render (*loop, bpm > 0 ? bpm : loop->bpm, seconds);
        return out;
    }
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file));
    if (r == nullptr) { error = "Couldn't read " + file.getFileName() + " as audio (WAV, AIFF, FLAC, OGG, MP3 or a REX loop)."; return nullptr; }
    const auto maxLen = (juce::int64) (r->sampleRate * 60 * 20);
    if (r->sampleRate < 8000 || r->lengthInSamples <= 0 || r->lengthInSamples > maxLen) { error = file.getFileName() + " is empty or longer than 20 minutes."; return nullptr; }
    juce::int64 n = r->lengthInSamples;
    if (seconds > 0) n = juce::jmin (n, (juce::int64) std::ceil (seconds * r->sampleRate));
    out->sampleRate = r->sampleRate;
    // 2.4.6: a loop that says its tempo in the file follows the riff's: time-stretched, then repeated
    const auto info = tempoFromMetadata (r->metadataValues, (double) r->lengthInSamples / r->sampleRate);
    if (bpm > 0 && info.bpm > 0 && r->lengthInSamples < (juce::int64) (r->sampleRate * 120))
    {
        juce::AudioBuffer<float> loop (2, (int) r->lengthInSamples);
        loop.clear();
        r->read (&loop, 0, loop.getNumSamples(), 0, true, true);
        if (std::abs (info.bpm / bpm - 1.0) > 0.0005)
        {
            const int outLen = (int) std::lround (loop.getNumSamples() * info.bpm / bpm);
            auto st = TimeStretch::stretch ({ loop.getReadPointer (0), loop.getReadPointer (1) }, loop.getNumSamples(), outLen, r->sampleRate, true);
            if (st.size() == 2)
            {
                loop.setSize (2, outLen, false, false, true);
                for (int c = 0; c < 2; ++c) loop.copyFrom (c, 0, st[(size_t) c].data(), outLen);
            }
        }
        const int total = seconds > 0 ? (int) std::ceil (seconds * r->sampleRate) : loop.getNumSamples();
        out->audio.setSize (2, total);
        out->audio.clear();
        for (int at = 0; at < total && loop.getNumSamples() > 0; at += loop.getNumSamples())
            for (int c = 0; c < 2; ++c) out->audio.copyFrom (c, at, loop, c, 0, juce::jmin (loop.getNumSamples(), total - at));
        out->loopBpm = info.bpm;
        out->stretched = true;
        if (info.beats > 0 && info.numerator > 0) out->loopBars = juce::jmax (1, info.beats / info.numerator);
        return out;
    }
    out->audio.setSize (2, (int) n);
    out->audio.clear();
    r->read (&out->audio, 0, (int) n, 0, true, true);   // (a mono file fills both sides)
    return out;
}
}
