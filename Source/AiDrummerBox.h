// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "AppState.h"
#include "AiDrummer.h"

// The AI DRUMMER pop-up in the Virtual Drummer tab: the one-time download, then which layers
// to listen to, how adventurous to be, and WRITE DRUMS / TRY ANOTHER.
// 2.4.6: STYLE, LENGTH, METAL, LOCK lanes, FEEL FROM MY PLAYING, 3 IDEAS to pick from (with a
// play key), WHOLE SONG, and two optional models: 4-bar phrases and AI HUMANIZE.
class AiDrummerBox : public juce::Component
{
public:
    explicit AiDrummerBox (AppState&);
    ~AiDrummerBox() override;
    std::function<void()> onWritten;   // the riff's drums changed
    void resized() override;
    void paint (juce::Graphics&) override;

    // Writes drums for the current riff (background thread; the result lands on the message thread).
    void write();
    // 2.4.6
    void writeIdeas();       // 3 parts to pick from
    void writeSong();        // every riff in the song
    void humanize();         // AI HUMANIZE the riff's part
    void pickIdea (int i);
    // tests and screenshots: ideas as if written
    void setIdeasForTesting (std::vector<DrumPart> p) { ideaParts = std::move (p); ideaRiff = st.riff().id; picked = 0; update(); }

private:
    struct Job { juce::String riffId; int beats = 4, bars = 1, spb = 4; std::vector<int> groups; double stepSeconds = 0;
                 std::vector<std::pair<std::shared_ptr<const juce::AudioBuffer<float>>, double>> audio; DrumPart old; juce::String section; };
    Job jobFor (const Riff&, int layer) const;
    AiDrummer::Options options() const;
    void apply (Riff&, const DrumPart&);   // the player's own settings stay
    void update();
    void fillLayers();
    void download (int which);
    AppState& st;
    juce::Label title, info, status, listenLabel, variationLabel, steady, wild, styleTitle, lengthLabel, metalLabel, lockLabel, modelsLabel, phraseInfo, humanInfo;
    juce::TextButton downloadBtn, writeBtn { "WRITE DRUMS" }, ideasBtn, songBtn, playBtn, phraseBtn, humanBtn, feelBtn;
    juce::TextButton ideaBtn[3];
    juce::TextButton lockBtn[Lane::mixCount];
    juce::ComboBox listen, style, length, metal;
    juce::Slider variation;
    juce::HyperlinkButton credit;
    bool busy = false, wroteOnce = false;
    juce::int64 seed;
    std::vector<DrumPart> ideaParts;
    juce::String ideaRiff;
    int picked = -1;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
};
