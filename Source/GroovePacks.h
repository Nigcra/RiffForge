// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>

// =====================================================================================
// Groove packs (2.4.2): more drum patterns to download from VIRTUAL DRUMMER > SESSION >
// Get more grooves...
//
// The catalogue is a small JSON file on RiffForge's GitHub (the "grooves" branch), so packs
// can be added without a new version of RiffForge. Only packs whose licence allows sharing
// them are listed (CC0 or CC BY), each with its credit. A pack is a pattern file like the
// built-in ones, checked against its SHA-256 before it's installed into the pattern library
// (DrumPatterns::installPack).
// =====================================================================================
namespace GroovePacks
{
    struct Pack
    {
        juce::String id, name, description;
        juce::String credit, licence, licenceUrl, homepage;
        juce::String url, sha256, minApp;
        int patterns = 0, version = 1;
        juce::int64 bytes = 0;
    };

    juce::String catalogueUrl();   // RIFFFORGE_GROOVE_CATALOGUE overrides it (for testing a new pack)
    std::vector<Pack> parseCatalogue (const juce::var&);
    // True if this version of RiffForge can install it (a pack can ask for a newer one).
    bool supported (const Pack&, const juce::String& appVersion);

    // Checks the downloaded bytes and installs them. False, with a reason, if they aren't the pack.
    bool install (const Pack&, const juce::MemoryBlock& data, juce::String& error);

    // In the background; the callbacks come on the message thread.
    void fetchCatalogue (std::function<void (std::vector<Pack>, juce::String error)>);
    void download (const Pack&, std::function<void (bool ok, juce::String error)>);
}

// The "More grooves" window: the packs in the catalogue, what's in each and its licence,
// with GET / UPDATE / REMOVE.
class GroovePacksPanel : public juce::Component
{
public:
    GroovePacksPanel();
    ~GroovePacksPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;
    void showForTesting (const std::vector<GroovePacks::Pack>&);   // screenshots: a canned catalogue
    struct Row;
private:
    void refresh();
    void layoutRows();
    std::vector<GroovePacks::Pack> packs;
    juce::String message;
    bool loading = false;
    juce::OwnedArray<Row> rows;
    juce::Viewport view; juce::Component list;
    juce::TextButton closeBtn { "CLOSE" };
    std::shared_ptr<bool> alive = std::make_shared<bool> (true);
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GroovePacksPanel)
};
