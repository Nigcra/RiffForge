#pragma once
#include <JuceHeader.h>

// =====================================================================================
// Importing more than one RiffWorks file at once (2.4.2), shown with pictures rather than only words:
//   - RiffImportChoice: several .rwr riffs - one song with all of them, or a song for each?
//     Two big cards, each with a drawing of what happens (riffs flowing into one song strip,
//     or each riff becoming its own song), and the riffs' files as chips.
//     onChoice: 1 one song, 2 a song each, 0 cancel.
//   - RiffImportResults: what a batch import made - a row per RiffForge song, with an icon for
//     what it came from (a song, riffs put together, a riff) and a tick or a cross.
//     onDone: 1 Show folder, 2 Save import log, 0 Close.
// =====================================================================================
class RiffImportChoice : public juce::Component
{
public:
    RiffImportChoice (juce::StringArray riffFiles, const juce::String& songName, bool songOpens, int otherSongs);
    ~RiffImportChoice() override;
    std::function<void (int)> onChoice;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // The drawings on the cards (also used by the results window)
    static void drawRiffChip (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
    static void drawTogether (juce::Graphics&, juce::Rectangle<float>, int riffs);
    static void drawEach (juce::Graphics&, juce::Rectangle<float>, int riffs);

private:
    struct Card;
    void finish (int);
    juce::StringArray files;
    juce::String song;
    std::unique_ptr<Card> together, each;
    juce::TextButton cancel { "Cancel" };
    juce::Rectangle<int> chipsArea;
    int songsToo = 0;
};

class RiffImportResults : public juce::Component
{
public:
    struct Row
    {
        enum class Kind { song, riffsTogether, riff };
        Kind kind = Kind::song;
        juce::String name, detail;
        bool ok = true;
        int riffs = 1;
    };
    RiffImportResults (std::vector<Row>, const juce::String& savedIn, bool stopped);
    std::function<void (int)> onDone;

    void paint (juce::Graphics&) override;
    void resized() override;

    static void drawKind (juce::Graphics&, juce::Rectangle<float>, Row::Kind, int riffs);
    static void drawStatus (juce::Graphics&, juce::Rectangle<float>, bool ok);

private:
    std::vector<Row> rows;
    juce::String folder;
    bool wasStopped;
    juce::Viewport view;
    struct List;
    std::unique_ptr<List> list;
    juce::TextButton showFolder { "Show folder" }, saveLog { "Save import log" }, close { "Close" };
};
