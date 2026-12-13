#include "Comp.h"

namespace Comp
{
int fadeSamples (double sampleRate) { return juce::jmax (2, (int) std::lround (sampleRate * 0.010)); }

std::vector<CompPiece> assign (std::vector<CompPiece> pieces, const juce::String& take, juce::int64 from, juce::int64 to)
{
    if (to <= from) return pieces;
    std::vector<CompPiece> out;
    for (auto& p : pieces)
    {
        // keep whatever of p lies outside [from, to)
        if (p.end <= from || p.start >= to) { out.push_back (p); continue; }
        if (p.start < from) out.push_back ({ p.take, p.start, from });
        if (p.end > to) out.push_back ({ p.take, to, p.end });
    }
    out.push_back ({ take, from, to });
    std::sort (out.begin(), out.end(), [] (const CompPiece& a, const CompPiece& b) { return a.start < b.start; });
    std::vector<CompPiece> merged;
    for (auto& p : out)
    {
        if (! merged.empty() && merged.back().take == p.take && merged.back().end == p.start) merged.back().end = p.end;
        else merged.push_back (p);
    }
    return merged;
}

juce::String takeAt (const std::vector<CompPiece>& pieces, juce::int64 pos)
{
    for (auto& p : pieces) if (pos >= p.start && pos < p.end) return p.take;
    return {};
}

bool render (const std::map<juce::String, Take>& takes, const std::vector<CompPiece>& pieces, juce::int64 length, Take& out, juce::String& error)
{
    if (length <= 0) { error = "The riff has no length"; return false; }
    double sr = 0;
    bool allDry = true;
    for (auto& p : pieces)
    {
        auto it = takes.find (p.take);
        if (it == takes.end() || it->second.audio == nullptr) { error = "A take used by the comp is missing"; return false; }
        if (sr == 0) sr = it->second.sampleRate;
        else if (std::abs (it->second.sampleRate - sr) > 0.5) { error = "The takes were recorded at different sample rates"; return false; }
        allDry = allDry && it->second.dry != nullptr;
    }
    if (sr == 0) sr = 48000.0;
    const int len = (int) length, half = fadeSamples (sr) / 2;
    auto wet = std::make_shared<juce::AudioBuffer<float>> (2, len);
    auto dry = allDry && ! pieces.empty() ? std::make_shared<juce::AudioBuffer<float>> (1, len) : nullptr;
    wet->clear();
    if (dry) dry->clear();

    for (size_t k = 0; k < pieces.size(); ++k)
    {
        const auto& p = pieces[k];
        const auto& src = takes.at (p.take);
        // fade in where another take (or silence) comes before, out where one comes after; the
        // riff's own start and end are left alone (that's where it loops)
        const bool fadeIn = p.start > 0, fadeOut = p.end < len;
        const int a = (int) juce::jlimit<juce::int64> (0, len, fadeIn ? p.start - half : p.start);
        const int b = (int) juce::jlimit<juce::int64> (0, len, fadeOut ? p.end + half : p.end);
        for (int i = a; i < b; ++i)
        {
            float g = 1.0f;
            if (fadeIn && i < p.start + half) g = std::sin (juce::MathConstants<float>::halfPi * juce::jlimit (0.0f, 1.0f, (float) (i - (p.start - half)) / (float) (2 * half)));
            if (fadeOut && i >= p.end - half) g *= std::cos (juce::MathConstants<float>::halfPi * juce::jlimit (0.0f, 1.0f, (float) (i - (p.end - half)) / (float) (2 * half)));
            const auto& w = *src.audio;
            if (i < w.getNumSamples())
            {
                wet->addSample (0, i, w.getSample (0, i) * g);
                wet->addSample (1, i, w.getSample (w.getNumChannels() > 1 ? 1 : 0, i) * g);
            }
            if (dry && i < src.dry->getNumSamples()) dry->addSample (0, i, src.dry->getSample (0, i) * g);
        }
    }
    out.audio = wet;
    out.sampleRate = sr;
    out.dry = dry;
    return true;
}
}
