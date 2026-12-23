#pragma once
#include <JuceHeader.h>
#include "AppState.h"
#include "Comp.h"

// COMP TAKES: build one layer's take from the best parts of several takes (Comp.h). The takes are
// stacked; click or drag across one to use it there, snapped to bars, beats or 8ths. The comp is
// heard straight away on the layer (PLAY loops the riff), KEEP keeps it (with Undo), CANCEL puts the
// layer back as it was. Clicking outside keeps it too.
class CompEditor : public juce::Component, private juce::Timer
{
public:
    CompEditor (AppState&, const juce::String& riffId, int layer);
    ~CompEditor() override;

    // The takes a layer could be comped from: its own (or its comp's) and the other takes in the riff
    // with the same length and rate. Fewer than 2 means there's nothing to comp.
    static int candidateCount (const AppState&, const juce::String& riffId, int layer);
    // Takes of its own to comp: loop takes ("<layer> Take 2"...) or a comp already. (The COMP button
    // and C show for these; any layer can still be comped from the right-click menu.)
    static bool hasTakes (const AppState&, const juce::String& riffId, int layer);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void parentHierarchyChanged() override;

    // for tests: use `source` (index into the stacked takes) for [from, to) seconds, as a drag would
    void chooseForTesting (int source, double fromSeconds, double toSeconds);
    juce::String compText() const;   // for tests: which source plays in each cell ("0 0 1 1 2 ...")
    void keepForTesting() { keep(); }
    void cancelForTesting() { cancel(); }
    int numSources() const { return (int) sources.size(); }
    // for tests: listen to one take on its own (-1 = the comp), and what the layer plays now
    void listenForTesting (int source) { listen (source); }
    int listeningTo() const { return listening; }
    juce::String layerTakeForTesting() const;

private:
    struct Source { juce::String takeId, label; std::vector<std::pair<float, float>> peaks; };
    static std::vector<Source> findSources (const AppState&, const juce::String& riffId, int layer, juce::int64& length, double& sampleRate);
    void apply();       // renders the comp onto the layer
    void keep();
    void cancel();
    void close();
    // hear one take on its own instead of the comp (-1 = back to the comp). Editing the comp, KEEP
    // and CANCEL go back to the comp first.
    void listen (int source);
    void backToComp();
    juce::Rectangle<int> listenButton (int row) const;   // the play button in a lane's head (-1 = the comp)
    void timerCallback() override;
    juce::Rectangle<int> laneArea() const;
    juce::Rectangle<int> laneBounds (int row) const;   // row -1 = the comp, 0.. = the takes
    juce::int64 cellSamples() const;
    juce::int64 xToSample (int x) const;
    int sampleToX (juce::int64 s) const;
    void paintListen (juce::Graphics&, int row, bool on, juce::Colour) const;
    void paintWave (juce::Graphics&, juce::Rectangle<int>, const std::vector<std::pair<float, float>>&, juce::Colour) const;
    static std::vector<std::pair<float, float>> peaksOf (const juce::AudioBuffer<float>&);

    AppState& st;
    juce::String riffId, layerName, original, working;
    int layer;
    juce::int64 length = 0;
    double sr = 48000.0;
    int bars = 4, beatsPerBar = 4;
    std::vector<Source> sources;
    std::vector<CompPiece> pieces;
    std::vector<std::pair<float, float>> compPeaks;
    juce::Label title, hint;
    juce::TextButton playBtn { "PLAY" }, keepBtn { "KEEP" }, cancelBtn { "CANCEL" };
    juce::ComboBox snap;
    int dragRow = -1;
    int listening = -1;   // the take heard on its own, or -1 for the comp
    // the keyboard cursor: the cells [cursorFrom, cursorTo) that the arrow and number keys act on;
    // anchor is where a Shift+arrow stretch started
    juce::int64 cursorFrom = 0, cursorTo = 0, anchor = 0, head = 0;   // anchor/head: the first cells of the stretch's two ends
    void setCursor (juce::int64 from, juce::int64 to);
    void useSource (int source);       // the take at the cursor becomes `source`
    int sourceAt (juce::int64 sample) const;
    juce::int64 dragFrom = 0, dragTo = 0;
    double playhead = -1;
    History::Hold hold;       // the whole visit is one step for undo, made once this box is gone
    bool done = false;
};
