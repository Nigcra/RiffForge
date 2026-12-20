// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "AppState.h"

// Big chrome transport button.
class RoundButton : public juce::Button
{
public:
    enum Icon { play, pause, stop, record, rewind, forward };
    RoundButton (Icon i, juce::Colour ring = Theme::ok) : juce::Button ("transport"), icon (i), ringColour (ring) {}
    void setIcon (Icon i) { icon = i; repaint(); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    Icon icon; juce::Colour ringColour;
};

// Song timeline: a ruler plus the song as a row of riff blocks. Drop riffs from the grid
// to add them, drag blocks to reorder, right-click for repeats/remove, double-click to play.
class SongTimeline : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    explicit SongTimeline (AppState&);
    void setPlayhead (double songSeconds);   // < 0 hides
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    // The playhead, moved by clicking or dragging along the time ruler or by dragging the marker
    // (2.4.5): song seconds; done = the mouse was let go (playback jumps there then)
    std::function<void (double seconds, bool done)> onSeek;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

private:
    juce::Rectangle<float> trackArea() const;
    std::vector<juce::Rectangle<float>> blockRects() const;
    double pixelsPerSecond() const;
    int blockAt (juce::Point<float>) const;
    int insertIndexFor (float x) const;
    void showBlockMenu (int idx);

    bool onSeekHandle (juce::Point<float>) const;   // the ruler, or the playhead's marker
    double secondsAt (float x) const;
    AppState& st;
    int selected = -1, insertAt = -1;
    double playSec = -1, scrubSec = -1;   // scrubSec: where the marker's being dragged (-1: it isn't)
    bool dragStarted = false;
};

// Riff bank: a grid of riff tiles. Click to select, drag onto the song timeline,
// double-click an empty slot to create a riff, right-click for more.
class RiffGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int cols = 6, rows = 3;
    explicit RiffGrid (AppState&);
    void setLive (const juce::String& riffId);
    void setRowOffset (int r) { rowOffset = juce::jlimit (0, maxRowOffset(), r); repaint(); }
    int maxRowOffset() const { return juce::jmax (0, ((int) st.project.riffs.size()) / cols + 1 - rows); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    std::function<void()> onCreate;
private:
    juce::Rectangle<float> cellRect (int visibleIndex) const;
    int indexAt (juce::Point<float>) const;   // riff index (may be >= riffs.size() for empty cells), -1 if none
    void showRiffMenu (int idx);
    AppState& st;
    int rowOffset = 0, pressed = -1;
    juce::String live;
    bool dragStarted = false;
};

// The riff "tape": bar/beat ruler for the selected riff with a moving playhead.
class RiffProgress : public juce::Component, public juce::TooltipClient
{
public:
    explicit RiffProgress (AppState& s) : st (s) {}
    void set (double progress, bool recording, bool countIn) { if (progress != prog || recording != rec || countIn != count) { prog = progress; rec = recording; count = countIn; repaint(); } }
    void paint (juce::Graphics&) override;
    // Punch-in: drag across the tape to choose the beats to record; click it to clear them.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
private:
    double beatAt (float x, bool roundUp) const;
    juce::Rectangle<float> tapeArea() const { return getLocalBounds().toFloat().reduced (6, 5); }
    AppState& st; double prog = -1; bool rec = false, count = false;
    bool dragging = false; double dragStart = 0;
};
