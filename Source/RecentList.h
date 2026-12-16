// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Widgets.h"

// The list of recent projects, used by the start window and the Recent Projects window.
// Each row shows the song's name, its folder and when it was last saved, with a "show in folder"
// button and a remove (x) button. Entries whose file has gone missing stay listed ("File not found");
// clicking one offers to remove it. Keys: up/down to choose, Enter to open, Delete to remove.
class RecentList : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr int rowHeight = 46;

    explicit RecentList (const juce::StringArray& recentPaths, int maxEntries = 10);

    std::function<void (const juce::File&)> onOpen;      // a project that exists was chosen
    std::function<void (const juce::File&)> onRemove;    // removed from the list (x, Delete, or the prompt)
    std::function<void()> onChanged;                     // entries removed: e.g. to update a "clear missing" button

    int numListed() const { return entries.size(); }
    int numMissing() const;
    int firstMissing() const { for (int i = 0; i < entries.size(); ++i) if (! entries[i].exists) return i; return -1; }
    int clearMissing();                                  // removes every missing entry; returns how many
    void recheckFiles();                                 // e.g. when the window comes back to the front
    int preferredHeight() const { return juce::jmax (1, entries.size()) * rowHeight; }

    void showMissingPromptForTesting (int i) { askAbout (i); }
    void selectForTesting (int i) { selected = i; repaint(); }

    void paint (juce::Graphics&) override;
    void resized() override { layoutPrompt(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

private:
    struct Entry { juce::File file; bool exists; };
    enum class Part { none, row, folder, remove };
    juce::Rectangle<int> rowBounds (int i) const { return { 0, i * rowHeight, getWidth(), rowHeight - 4 }; }
    juce::Rectangle<int> removeBounds (int i) const { return rowBounds (i).removeFromRight (40).withSizeKeepingCentre (26, 26); }
    juce::Rectangle<int> folderBounds (int i) const { return removeBounds (i).translated (-32, 0); }
    std::pair<int, Part> hitTestRow (juce::Point<int>) const;
    void activate (int i);
    void removeEntry (int i);
    void askAbout (int i);
    void layoutPrompt();

    juce::Array<Entry> entries;
    juce::TextButton promptRemove { "REMOVE FROM LIST" }, promptKeep { "KEEP" };
    int hover = -1, asking = -1, selected = -1;
    Part hoverPart = Part::none;
};

// The Recent Projects window (the RECENTS button): the list on its own, with CLEAR MISSING,
// OPEN OTHER... and CLOSE underneath.
class RecentsScreen : public juce::Component
{
public:
    explicit RecentsScreen (const juce::StringArray& recentPaths);

    std::function<void()> onBrowse, onClose;

    RecentList list;
    void paint (juce::Graphics&) override;
    void resized() override;
    void focusList();                                    // call once its window is open
    bool keyPressed (const juce::KeyPress&) override;

private:
    void updateButtons();
    juce::TextButton clearBtn { "CLEAR MISSING" }, browseBtn { "OPEN OTHER..." }, closeBtn { "CLOSE" };
};
