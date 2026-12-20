// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AudioImport.h"
#include "velociloops.h"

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
    out->audio.setSize (2, (int) n);
    out->audio.clear();
    r->read (&out->audio, 0, (int) n, 0, true, true);   // (a mono file fills both sides)
    return out;
}
}
