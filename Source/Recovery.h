// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include <optional>
#include "Project.h"

// Crash recovery (2.4.0). While a song has unsaved changes, a copy of it is saved in the background
// every minute to a recovery folder. Saving the song, opening or starting another one, or quitting
// normally clears it. So a copy that's still there when RiffForge starts means it didn't close
// properly, and RiffForge offers to bring the work back.
namespace Recovery
{
    // Where copies go: the folder chosen in SETTINGS > Folders, or <app data>/RiffForge/Recovery when
    // none is chosen, or it can't be found (an unplugged drive). A copy left in either is offered.
    juce::File folder();
    void setChosenFolder (const juce::File&);     // {} = the default
    void setFolderForTesting (const juce::File&); // {} = the real one

    struct Info
    {
        juce::File copy;          // the saved copy (a .riffforge file)
        juce::String name;        // the song's name
        juce::File original;      // where the song was saved (none if it never was)
        juce::Time savedAt;
    };
    std::optional<Info> pending();   // a copy left behind by a session that didn't close properly

    // Saves the copy (on any thread). Returns false if it couldn't, or if clear() was called meanwhile
    // (the work was saved or discarded while this ran), in which case nothing is left behind.
    bool save (const Project&, const juce::File& original, juce::String& error);
    void clear();                    // the work is saved, or was let go: no copy to offer
}
