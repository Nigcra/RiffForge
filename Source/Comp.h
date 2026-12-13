#pragma once
#include <JuceHeader.h>
#include "Project.h"

// Take comping: a layer's take made of pieces of other takes ("bars 1-2 from take 1, bars 3-4 from
// take 3"). The pieces are rendered into an ordinary take, with short equal-power crossfades where
// one take hands over to the next, so playback, export and re-amping treat it like any other take.
// The pieces are kept (Project::comps) so the comp can be edited again later.
namespace Comp
{
    // Where the take changes, each side fades over this long (10 ms), centred on the join.
    int fadeSamples (double sampleRate);

    // pieces with [from, to) now played by `take`. Pieces stay sorted, don't overlap, and
    // neighbours from the same take are merged.
    std::vector<CompPiece> assign (std::vector<CompPiece> pieces, const juce::String& take, juce::int64 from, juce::int64 to);

    // The take playing at a position (empty if none).
    juce::String takeAt (const std::vector<CompPiece>& pieces, juce::int64 pos);

    // Renders the pieces into a take `length` samples long. Its dry guitar is joined the same way
    // when every take used has one. Takes must share a sample rate. False if a take is missing.
    bool render (const std::map<juce::String, Take>& takes, const std::vector<CompPiece>& pieces, juce::int64 length, Take& out,
                 juce::String& error);
}
