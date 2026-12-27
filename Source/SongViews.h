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
    // 2.4.6 (Song lane, mockup B): the full-width lane under the header: a bar ruler, the SONG PARTS row and
    // bigger blocks. Off: the song box in the header, as before.
    void setLaneMode (bool);
    bool laneMode() const { return lane; }
    double playheadSeconds() const { return scrubSec >= 0 ? scrubSec : playSec; }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void resized() override;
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
    void showVersionMenu();     // 2.4.5: SONG VERSIONS
    void askVersionName (const juce::String& title, const juce::String& start, std::function<void (juce::String)> then);
public:
    // The VERSION button: the timeline runs it, the main window shows it at the bottom right, under REF.
    juce::TextButton versionBtn;
private:
    juce::String tipFor;   // the version named in its tooltip

    // ---- 2.4.6: song parts
    struct Run { int first = 0, count = 0; juce::String part; };
    std::vector<Run> partRuns() const;                 // the blocks next to each other in the same part
    juce::Rectangle<float> partsRow() const;           // (empty unless the lane)
    juce::Rectangle<float> runRect (const Run&) const;
    int runAt (juce::Point<float>) const;              // in the parts row; -1: none
    int boundaryNear (float x) const;                  // the block edge nearest x (0..song.size())
    void newPartMenu (int block);
    void partMenu (int run);
    void addPart (int block, const juce::String& name);
    void renamePart (const juce::String& id);
    void movePart (const Run&, int insertAt, bool copy);
    enum class EdgeDrag { none, left, right };
    EdgeDrag edgeDrag = EdgeDrag::none;
    Run dragRun;
    int pressedRun = -1;
    std::vector<SongBlock> songBeforeEdge;
    bool lane = false;

    bool onSeekHandle (juce::Point<float>) const;   // the ruler, or the playhead's marker
    double secondsAt (float x) const;
    AppState& st;
    int selected = -1, insertAt = -1;
    double playSec = -1, scrubSec = -1;   // scrubSec: where the marker's being dragged (-1: it isn't)
    bool dragStarted = false;
    // ---- 2.4.6: blocks move while you drag: the others part at the drop point, the one you lifted leaves an
    // empty slot, and after the drop every block slides to its new place
    struct Anim : juce::Timer { std::function<void()> fn; void timerCallback() override { fn(); } } anim;
    std::vector<float> slide;           // each block's x offset now (pixels)
    int liftFirst = -1, liftCount = 0;  // the blocks being dragged (a block, or a part's run)
    void animate();                     // starts the easing
    float slideTarget (int block) const;
    void slideFromOld (const std::vector<float>& oldX, const std::vector<int>& origin);
public:
    int liftedForTesting() const { return liftFirst; }
    float slideForTesting (int i) const { return i >= 0 && i < (int) slide.size() ? slide[(size_t) i] : 0.0f; }
    void stepAnimationForTesting() { anim.timerCallback(); }
private:
};

// Riff bank: a grid of riff tiles. Click to select, drag onto the song timeline,
// double-click an empty slot to create a riff, right-click for more.
class RiffGrid : public juce::Component, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    // 2.4.4: how many slots show (LOOK > RIFF SLOTS SHOWN): 3 x 2, 4 x 2, 6 x 2 or 6 x 3
    int cols() const { return fixedCols > 0 ? fixedCols : Theme::riffCols(); }
    int rows() const { return fixedRows > 0 ? fixedRows : Theme::riffRows(); }
    int fixedCols = 0, fixedRows = 0;   // 2.4.5: the LAYER EDITOR's bank stands up (2 wide, as many rows as fit)
    explicit RiffGrid (AppState&);
    void setLive (const juce::String& riffId);
    void setRowOffset (int r) { rowOffset = juce::jlimit (0, maxRowOffset(), r); repaint(); }
    int getRowOffset() const { return rowOffset; }
    // There's always room for one more: a full bank gets an empty row (a new page with the arrows)
    int maxRowOffset() const { return juce::jmax (0, (st.project.lastRiffSlot() + 1) / cols() + 1 - rows()); }   // (up to the last riff's slot)
    int numPages() const { return maxRowOffset() / rows() + (maxRowOffset() % rows() != 0 ? 1 : 0) + 1; }
    int currentPage() const { return (rowOffset + rows() - 1) / rows(); }
    void pageBy (int pages) { setRowOffset (pages > 0 ? (currentPage() + pages) * rows() : juce::jmax (0, (currentPage() + pages) * rows())); if (onScrolled) onScrolled(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    // A riff dragged onto another slot moves there; the riffs between shift along, each keeping its colour
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
    std::function<void (const juce::String&)> onPlay;   // a riff was double-clicked
    std::function<void()> onScrolled;                   // the wheel or arrows moved it
    std::function<void()> onCreate;
private:
    juce::Rectangle<float> cellRect (int visibleIndex) const;
    int slotAt (juce::Point<float>) const;   // the bank slot there (free or not), -1 if none
    void showRiffMenu (int idx);
    AppState& st;
    int rowOffset = 0, pressed = -1, pressedSlot = -1;   // (pressed: the riff, pressedSlot: its slot)
    juce::String live;
    bool dragStarted = false;
    int dropAt = -1;   // while a riff is dragged over the bank: the slot it would move to
};

// The riff "tape": bar/beat ruler for the selected riff with a moving playhead.
// 2.4.6 (layout B): it sits right above the lanes, its ruler lined up with the waveforms (setWaveColumn), with
// PUNCH, the punch range in words and CLEAR to its left.
class RiffProgress : public juce::Component, public juce::TooltipClient
{
public:
    explicit RiffProgress (AppState& s);
    void set (double progress, bool recording, bool countIn) { if (progress != prog || recording != rec || countIn != count) { prog = progress; rec = recording; count = countIn; repaint(); } }
    void paint (juce::Graphics&) override;
    void resized() override;
    // Punch-in: drag across the tape to choose the beats to record; drag its edges to resize it or its
    // middle to move it. CLEAR (or PUNCH again) clears it; a click on the tape no longer does.
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    juce::String getTooltip() override;
    // where the lanes' waveforms start and end, in this component's x (left < 0: no lanes to line up with)
    void setWaveColumn (int left, int right) { if (left != waveL || right != waveR) { waveL = left; waveR = right; resized(); repaint(); } }
    void refresh() { punchBtn.setToggleState (st.punch.activeFor (st.selRiff), juce::dontSendNotification); clearBtn.setEnabled (st.punch.activeFor (st.selRiff)); repaint(); }
    juce::String punchText() const;   // "Rhythm L, 2.2 to 2.3"
    // LEAD IN for punch-in: where playing starts (0: the riff's start, 1 or 2: bars before the punch). App setting.
    static int punchLeadIn (AppState&);
private:
    double beatAt (float x, bool roundUp) const;
    juce::Rectangle<float> tapeArea() const;
    float xOf (double beat) const;
    enum class Drag { none, make, from, to, move };
    Drag hitTest (float x) const;
    void punchKey();
    void cleared();
    AppState& st; double prog = -1; bool rec = false, count = false;
    int waveL = -1, waveR = -1;
    juce::TextButton punchBtn { TRANS ("PUNCH") }, clearBtn { TRANS ("CLEAR") };
    juce::ComboBox leadBox;
    juce::Rectangle<int> leadLabel;
    juce::Rectangle<int> readout;
    bool dragging = false; double dragStart = 0;
    Drag drag = Drag::none; double grabFrom = 0, grabTo = 0;
};
