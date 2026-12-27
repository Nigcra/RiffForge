// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Lyrics.h"
#include "LayerIcons.h"
#include "Project.h"
#include "Updater.h"

#if RIFFFORGE_LYRICS
 #include <whisper.h>
 #include <ggml-backend.h>
#endif

namespace Lyrics
{
// ======================================================================== LRC
juce::String timeTag (double t)
{
    const int cs = (int) std::lround (juce::jmax (0.0, t) * 100.0);
    return "[" + juce::String (cs / 6000).paddedLeft ('0', 2) + ":" + juce::String ((cs / 100) % 60).paddedLeft ('0', 2) + "." + juce::String (cs % 100).paddedLeft ('0', 2) + "]";
}

juce::String toLrc (const std::vector<Line>& lines)
{
    juce::String out;
    for (auto& l : lines)
        if (l.text.trim().isNotEmpty()) out << timeTag (l.start) << " " << l.text.trim().replaceCharacters ("\r\n", "  ") << "\n";
    return out;
}

std::vector<Line> fromLrc (const juce::String& text)
{
    std::vector<Line> out;
    for (auto& raw : juce::StringArray::fromLines (text))
    {
        auto s = raw.trim();
        if (s.isEmpty()) continue;
        Line l;
        if (s.startsWithChar ('[') && s.indexOfChar (']') > 0)
        {
            const auto tag = s.substring (1, s.indexOfChar (']'));
            const auto mm = tag.upToFirstOccurrenceOf (":", false, false), rest = tag.fromFirstOccurrenceOf (":", false, false);
            if (mm.containsOnly ("0123456789") && mm.isNotEmpty() && rest.containsOnly ("0123456789.") && rest.isNotEmpty())
            {
                l.start = mm.getIntValue() * 60.0 + rest.getDoubleValue();
                s = s.fromFirstOccurrenceOf ("]", false, false).trim();
            }
            else if (tag.containsChar (':')) continue;   // ([ar:...], [ti:...]: about the song, not a line)
        }
        else if (! out.empty()) l.start = out.back().start;   // (a line without a time: with the one before)
        l.text = s;
        out.push_back (l);
    }
    for (size_t i = 0; i < out.size(); ++i) out[i].end = i + 1 < out.size() ? out[i + 1].start : out[i].start + 4.0;
    return out;
}

// ======================================================================== models
const std::vector<Model>& models()
{
    // whisper.cpp's own converted models. The checksums are the ones its page and README publish.
    static const std::vector<Model> list {
        { "small-q5_1", "Fast", "ggml-small-q5_1.bin", "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small-q5_1.bin",
          "ae85e4a935d7a567bd102fe55afc16bb595bdb618e11b2fc7591bc08120411bb", {}, 190'000'000, false },
        { "large-v3-turbo-q5_0", "Best (recommended)", "ggml-large-v3-turbo-q5_0.bin", "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-large-v3-turbo-q5_0.bin",
          {}, "e050f7970618a659205450ad97eb95a18d69c9ee", 574'000'000, true },
    };
    return list;
}

const Model* findModel (const juce::String& id)
{
    for (auto& m : models()) if (m.id == id) return &m;
    return nullptr;
}

juce::File folder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("RiffForge").getChildFile ("Lyrics models");
}

juce::File fileFor (const Model& m) { return folder().getChildFile (m.file); }

bool installed (const Model& m) { return fileFor (m).existsAsFile() && fileFor (m).getSize() > 1'000'000; }

namespace
{
    // SHA-1 (FIPS 180-4), only to check a download against a published checksum
    struct Sha1
    {
        uint32_t h[5] { 0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u };
        uint8_t block[64] {};
        size_t used = 0;
        uint64_t total = 0;
        static uint32_t rol (uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }
        void compress()
        {
            uint32_t w[80];
            for (int i = 0; i < 16; ++i) w[i] = (uint32_t) block[i * 4] << 24 | (uint32_t) block[i * 4 + 1] << 16 | (uint32_t) block[i * 4 + 2] << 8 | block[i * 4 + 3];
            for (int i = 16; i < 80; ++i) w[i] = rol (w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
            uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
            for (int i = 0; i < 80; ++i)
            {
                uint32_t f, k;
                if (i < 20)      { f = (b & c) | (~b & d);           k = 0x5A827999u; }
                else if (i < 40) { f = b ^ c ^ d;                    k = 0x6ED9EBA1u; }
                else if (i < 60) { f = (b & c) | (b & d) | (c & d);  k = 0x8F1BBCDCu; }
                else             { f = b ^ c ^ d;                    k = 0xCA62C1D6u; }
                const uint32_t t = rol (a, 5) + f + e + k + w[i];
                e = d; d = c; c = rol (b, 30); b = a; a = t;
            }
            h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
        }
        void add (const uint8_t* p, size_t n)
        {
            total += n;
            while (n > 0)
            {
                const size_t k = std::min (n, 64 - used);
                std::memcpy (block + used, p, k);
                used += k; p += k; n -= k;
                if (used == 64) { compress(); used = 0; }
            }
        }
        juce::String finish()
        {
            const uint64_t bits = total * 8;
            const uint8_t one = 0x80, zero = 0;
            add (&one, 1);
            while (used != 56) add (&zero, 1);
            uint8_t len[8];
            for (int i = 0; i < 8; ++i) len[i] = (uint8_t) (bits >> (56 - 8 * i));
            add (len, 8);
            juce::String s;
            for (auto v : h) s << juce::String::toHexString ((juce::int64) v).paddedLeft ('0', 8);
            return s;
        }
    };
}

juce::String sha1 (const void* data, size_t size)
{
    Sha1 s;
    s.add (static_cast<const uint8_t*> (data), size);
    return s.finish();
}

juce::String sha1 (const juce::File& f)
{
    juce::FileInputStream in (f);
    if (! in.openedOk()) return {};
    Sha1 s;
    juce::HeapBlock<uint8_t> buf (1 << 20);
    for (;;)
    {
        const int n = in.read (buf.get(), 1 << 20);
        if (n <= 0) break;
        s.add (buf.get(), (size_t) n);
    }
    return s.finish();
}

bool checksumMatches (const Model& m, const juce::File& f)
{
    if (m.sha256.isNotEmpty()) return Update::sha256Of (f).equalsIgnoreCase (m.sha256);
    if (m.sha1.isNotEmpty()) return sha1 (f).equalsIgnoreCase (m.sha1);
    return false;
}

bool download (const Model& m, const std::function<bool (double)>& progress, juce::String& error)
{
    folder().createDirectory();
    const auto dest = fileFor (m), temp = dest.getSiblingFile (m.file + ".download");
    temp.deleteFile();
    if (folder().getBytesFreeOnVolume() > 0 && folder().getBytesFreeOnVolume() < m.bytes + 50'000'000)
    { error = "There isn't room for it: it needs about " + juce::String (m.bytes / 1'000'000) + " MB free."; return false; }
    juce::String err;
    const bool ok = Update::download (m.url, temp, m.bytes, [&] (juce::int64 done, juce::int64 total)
    {
        const auto t = total > 0 ? total : m.bytes;
        return progress == nullptr || progress (0.97 * juce::jlimit (0.0, 1.0, (double) done / (double) t));
    }, err, 3 * 3600);
    if (! ok) { temp.deleteFile(); error = err.isNotEmpty() ? err : juce::String ("The download stopped."); return false; }
    if (progress != nullptr) progress (0.98);
    if (! checksumMatches (m, temp)) { temp.deleteFile(); error = "The download doesn't match whisper.cpp's checksum, so it wasn't kept. Try again."; return false; }
    dest.deleteFile();
    if (! temp.moveFileTo (dest)) { temp.deleteFile(); error = "Couldn't save it in " + folder().getFullPathName(); return false; }
    if (progress != nullptr) progress (1.0);
    return true;
}

// ======================================================================== this computer
bool available (juce::String& why)
{
   #if ! RIFFFORGE_LYRICS
    why = "This copy of RiffForge was built without Transcribe lyrics.";
    return false;
   #else
    #if (JUCE_INTEL && ! JUCE_MAC)
    if (! juce::SystemStats::hasAVX2() || ! juce::SystemStats::hasFMA3())
    { why = "Transcribe lyrics needs a processor from 2013 or later (one with AVX2)."; return false; }
    #endif
    why.clear();
    return true;
   #endif
}

juce::StringArray guessVocals (const Project& p)
{
    juce::StringArray out;
    const auto names = p.layerNamesInSong();
    for (auto& id : p.songSegments())
        if (auto* r = p.findRiff (id))
            for (int i = 0; i < r->numLayers(); ++i)
            {
                const auto& name = r->names[(size_t) i];
                const auto icon = LayerIcons::shown (i < (int) r->mix.size() ? r->mix[(size_t) i].icon : juce::String(), name);
                const auto n = name.toLowerCase();
                if (icon == "mic" || n.contains ("vocal") || n.contains ("vox") || n.contains ("voice") || n.contains ("sing") || n.contains ("lead vo")
                    || n.contains ("harmony") || n.contains ("choir") || n.contains ("scream") || n.contains ("growl"))
                    out.addIfNotAlreadyThere (name);
            }
    juce::StringArray ordered;   // (in the song's order)
    for (auto& n : names) if (out.contains (n)) ordered.add (n);
    return ordered;
}

// ======================================================================== listening
std::vector<std::pair<double, double>> sungParts (const float* x, int n, double sr, double thresholdDb, double joinGap, double maxLength)
{
    std::vector<std::pair<double, double>> parts;
    if (x == nullptr || n <= 0 || sr <= 0) return parts;
    const int hop = juce::jmax (1, (int) (sr * 0.05));
    const float thr = juce::Decibels::decibelsToGain ((float) thresholdDb);
    double from = -1, last = -1;
    for (int at = 0; at < n; at += hop)
    {
        const int len = juce::jmin (hop, n - at);
        double sum = 0;
        for (int i = 0; i < len; ++i) sum += (double) x[at + i] * x[at + i];
        const bool loud = std::sqrt (sum / len) >= thr;
        const double t = at / sr;
        if (loud)
        {
            if (from < 0) from = t;
            else if (t - last > joinGap) { parts.push_back ({ from, last + hop / sr }); from = t; }
            last = t;
        }
    }
    if (from >= 0) parts.push_back ({ from, last + hop / sr });
    // padded (so a word's first consonant isn't cut), then split into whisper-sized pieces
    const double total = n / sr;
    std::vector<std::pair<double, double>> out;
    for (auto [a, b] : parts)
    {
        if (b - a < 0.2) continue;   // (a click, a breath)
        a = juce::jmax (0.0, a - 0.25);
        b = juce::jmin (total, b + 0.35);
        const int pieces = (int) std::ceil ((b - a) / maxLength);
        const double each = (b - a) / pieces;
        for (int k = 0; k < pieces; ++k) out.push_back ({ a + k * each, a + (k + 1) * each });
    }
    // pieces that now overlap after padding become one
    std::vector<std::pair<double, double>> merged;
    for (auto& p : out)
        if (! merged.empty() && p.first <= merged.back().second && p.second - merged.back().first <= maxLength) merged.back().second = p.second;
        else merged.push_back (p);
    return merged;
}

bool notWords (const juce::String& raw)
{
    auto s = raw.trim();
    if (s.isEmpty()) return true;
    if ((s.startsWithChar ('[') && s.endsWithChar (']')) || (s.startsWithChar ('(') && s.endsWithChar (')')) || (s.startsWithChar ('*') && s.endsWithChar ('*'))) return true;
    // (only notes and punctuation: whisper's way of writing "there's music here")
    const juce::String notes (juce::CharPointer_UTF8 ("\xe2\x99\xaa\xe2\x99\xab\xe2\x99\xac .,!?-~"));
    if (s.containsOnly (notes)) return true;
    const auto l = s.toLowerCase().removeCharacters (".,!?'");
    if (l == "music" || l == "instrumental" || l == "silence") return true;
    for (auto* made : { "thanks for watching", "thank you for watching", "please subscribe", "subtitles by", "like and subscribe", "see you next time", "amaraorg" })
        if (l.startsWith (made)) return true;
    return false;
}

const Languages& languages()
{
    static const Languages l {
        { "auto", "en", "es", "pt", "fr", "de", "it", "nl", "sv", "no", "da", "fi", "pl", "cs", "ru", "uk", "tr", "el", "ja", "ko", "zh", "id" },
        { "Find it by itself", "English", "Spanish", "Portuguese", "French", "German", "Italian", "Dutch", "Swedish", "Norwegian", "Danish", "Finnish",
          "Polish", "Czech", "Russian", "Ukrainian", "Turkish", "Greek", "Japanese", "Korean", "Chinese", "Indonesian" } };
    return l;
}

#if RIFFFORGE_LYRICS
namespace
{
    std::vector<float> to16kMono (const juce::AudioBuffer<float>& in, double sr)
    {
        const int n = in.getNumSamples(), ch = in.getNumChannels();
        std::vector<float> mono ((size_t) n, 0.0f);
        for (int c = 0; c < ch; ++c)
        {
            auto* p = in.getReadPointer (c);
            for (int i = 0; i < n; ++i) mono[(size_t) i] += p[i] / (float) ch;
        }
        if (std::abs (sr - 16000.0) < 1.0) return mono;
        const double ratio = sr / 16000.0;
        std::vector<float> out ((size_t) std::floor (n / ratio));
        // (a gentle low-pass first, so nothing above 8 kHz folds down)
        juce::IIRFilter lp;
        lp.setCoefficients (juce::IIRCoefficients::makeLowPass (sr, 7000.0));
        lp.processSamples (mono.data(), n);
        juce::LagrangeInterpolator interp;
        interp.process (ratio, mono.data(), out.data(), (int) out.size());
        return out;
    }

    void quiet (ggml_log_level, const char*, void*) {}
}

Result transcribe (const juce::AudioBuffer<float>& buf, double sr, const juce::File& model, const juce::String& language,
                   const std::function<bool (double)>& progress, bool allowGpu)
{
    Result r;
    juce::String why;
    if (! available (why)) { r.error = why; return r; }
    if (! model.existsAsFile()) { r.error = "Download a lyrics model first."; return r; }
    auto pcm = to16kMono (buf, sr);
    // turned up so quiet takes are heard like loud ones (whisper expects about -20 dB speech)
    float peak = 0;
    for (auto v : pcm) peak = juce::jmax (peak, std::abs (v));
    if (peak < 1.0e-4f) { r.error = "The vocal layers are silent."; return r; }
    const float gain = juce::jmin (20.0f, 0.7f / peak);
    for (auto& v : pcm) v *= gain;
    const auto parts = sungParts (pcm.data(), (int) pcm.size(), 16000.0);
    if (parts.empty()) { r.error = "No singing found in the vocal layers."; return r; }

    whisper_log_set (quiet, nullptr);
    auto cp = whisper_context_default_params();
    cp.use_gpu = allowGpu;
    cp.flash_attn = allowGpu;
    whisper_context* ctx = whisper_init_from_file_with_params (model.getFullPathName().toRawUTF8(), cp);
    if (ctx == nullptr && allowGpu)   // (the GPU wouldn't take it: the CPU always can)
    {
        cp.use_gpu = false; cp.flash_attn = false;
        ctx = whisper_init_from_file_with_params (model.getFullPathName().toRawUTF8(), cp);
    }
    if (ctx == nullptr) { r.error = "The lyrics model wouldn't load. Delete it and download it again."; return r; }
    const int threads = juce::jlimit (1, 8, juce::SystemStats::getNumPhysicalCpus());
    if (cp.use_gpu)
        for (size_t i = 0; i < ggml_backend_dev_count(); ++i)
        {
            auto* dev = ggml_backend_dev_get (i);
            const auto type = ggml_backend_dev_type (dev);
            if (type == GGML_BACKEND_DEVICE_TYPE_GPU || type == GGML_BACKEND_DEVICE_TYPE_IGPU)
            {
                r.gpu = true;
                r.device = juce::String (ggml_backend_dev_description (dev)) + " (" + ggml_backend_dev_name (dev) + ")";
                break;
            }
        }
    if (! r.gpu) r.device = "CPU, " + juce::String (threads) + " threads";

    struct Cancel { const std::function<bool (double)>* progress; double base, span; std::atomic<bool> stop { false }; };
    Cancel c { &progress, 0.0, 0.0 };
    double done = 0, total = 0;
    for (auto& p : parts) total += p.second - p.first;
    const juce::String lang = language.isEmpty() ? juce::String ("auto") : language;
    for (auto& [a, b] : parts)
    {
        c.base = done / total; c.span = (b - a) / total;
        if (progress != nullptr && ! progress (c.base)) { c.stop = true; break; }
        const int from = (int) (a * 16000.0), to = juce::jmin ((int) pcm.size(), (int) (b * 16000.0));
        std::vector<float> piece (pcm.begin() + from, pcm.begin() + to);
        if (piece.size() < 16000 + 1600) piece.resize (16000 + 1600, 0.0f);   // (at least a second and a bit)
        auto wp = whisper_full_default_params (WHISPER_SAMPLING_BEAM_SEARCH);
        wp.beam_search.beam_size = r.gpu ? 5 : 3;
        wp.n_threads = threads;
        wp.language = lang.toRawUTF8();
        wp.translate = false;
        wp.no_context = true;        // (each piece on its own: no loops carried from one to the next)
        wp.suppress_nst = true;
        wp.print_progress = false; wp.print_realtime = false; wp.print_special = false; wp.print_timestamps = false;
        wp.abort_callback = [] (void* u) { auto* cc = static_cast<Cancel*> (u); return cc->stop.load(); };
        wp.abort_callback_user_data = &c;
        wp.progress_callback = [] (whisper_context*, whisper_state*, int pct, void* u)
        {
            auto* cc = static_cast<Cancel*> (u);
            if (*cc->progress != nullptr && ! (*cc->progress) (cc->base + cc->span * pct / 100.0)) cc->stop = true;
        };
        wp.progress_callback_user_data = &c;
        if (whisper_full (ctx, wp, piece.data(), (int) piece.size()) != 0)
        {
            if (c.stop) break;
            r.error = "The lyrics model stopped partway.";
            break;
        }
        for (int s = 0; s < whisper_full_n_segments (ctx); ++s)
        {
            if (whisper_full_get_segment_no_speech_prob (ctx, s) > 0.8f) continue;
            const auto text = juce::String::fromUTF8 (whisper_full_get_segment_text (ctx, s)).trim();
            if (notWords (text)) continue;
            Line l;
            l.start = a + whisper_full_get_segment_t0 (ctx, s) / 100.0;
            l.end = juce::jmin (b, a + whisper_full_get_segment_t1 (ctx, s) / 100.0);
            l.text = text;
            if (! r.lines.empty() && r.lines.back().text == l.text && l.start - r.lines.back().end < 1.0) continue;   // (a repeat whisper made)
            r.lines.push_back (l);
        }
        done += b - a;
    }
    whisper_free (ctx);
    if (c.stop) { r.lines.clear(); r.error = "Cancelled."; return r; }
    if (r.error.isEmpty() && progress != nullptr) progress (1.0);
    if (r.error.isEmpty() && r.lines.empty()) r.error = "No words were found in the vocal layers.";
    return r;
}
#else
Result transcribe (const juce::AudioBuffer<float>&, double, const juce::File&, const juce::String&, const std::function<bool (double)>&, bool)
{
    Result r;
    available (r.error);
    return r;
}
#endif
}
