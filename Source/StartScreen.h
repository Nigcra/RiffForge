// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Widgets.h"
#include "RecentList.h"
#include "Brand.h"

// The window shown when RiffForge starts: New Project, Open Project..., Import from RiffWorks...,
// and the recent projects (see RecentList).
class StartScreen : public juce::Component
{
public:
    StartScreen (const juce::StringArray& recentPaths, juce::Image icon);

    std::function<void()> onNew, onBrowse, onRiffWorksSong, onRiffWorksFolder;
    std::function<void (const juce::File&)> onOpenRecent;
    std::function<void (const juce::File&)> onRemoveRecent;
    std::function<void()> onUpdateButton;      // "Update available" opens the update window; otherwise checks again

    // The update button in the corner: shows whether a newer RiffForge is out.
    enum class UpdateState { idle, checking, upToDate, available, failed };
    void setUpdateState (UpdateState, const juce::String& version = {});
    UpdateState getUpdateState() const { return updateState; }
    juce::String currentVersion;               // shown under the update button

    void paint (juce::Graphics&) override;
    void resized() override;

    RecentList list;
    int numListed() const { return list.numListed(); }
    void showMissingPromptForTesting (int i) { list.showMissingPromptForTesting (i); }
    int firstMissing() const { return list.firstMissing(); }

private:
    void showRiffWorksMenu();

    juce::Image icon;
    Brand::Icon brandIcon;
    UpdateState updateState = UpdateState::idle;
    juce::String updateVersion;
    juce::TextButton updateBtn;
    juce::TextButton newBtn { "NEW PROJECT" }, openBtn { "OPEN PROJECT..." };
    juce::TextButton riffWorksBtn { "IMPORT FROM RIFFWORKS..." };
};
