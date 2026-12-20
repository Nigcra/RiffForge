// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "AppState.h"
#include "ToneLibrary.h"
#include "Tone3000.h"

// TONE3000's official logo (for entry points and list headers) and T3K mark (compact places).
namespace T3kBrand
{
    juce::Image logo();
    juce::Image mark();
    // Draws an image to fit inside r, keeping its shape (left-aligned unless centred).
    void draw (juce::Graphics&, const juce::Image&, juce::Rectangle<float> r, bool centred = false);
}

// =====================================================================================
// The "Tones" window (AMP RACK > MY TONES / TONE3000): your tone library (NAM captures and
// cab IRs, your own and downloaded), and TONE3000's catalogue (trending, latest, pedals, by
// genre, a search) plus your TONE3000 favourites, downloads and uploads.
//
// Laid out as a list and its details (2.4.3): the places on the left, the tones in the middle
// (as a list, or as a grid of pictures: LIST | GRID), and the clicked tone's details on the
// right, with what it is, its creator and licence, the riffs that use it, and what to do with it.
// =====================================================================================
class ToneBrowserPanel : public juce::Component, private juce::ChangeListener, private juce::Timer
{
public:
    explicit ToneBrowserPanel (AppState&);
    ~ToneBrowserPanel() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;   // up / down pick a tone, Return uses it

    // "amp", "cab" or "pedal": put this tone into the riff that's showing
    std::function<void (const ToneInfo&, const juce::String& slot)> onUse;
    std::function<void()> onClose;

    void showTab (const juce::String& tabId);
    void showPageForTesting (const T3k::Page&, const juce::String& tabId);   // screenshots: canned TONE3000 results
    void setUserForTesting (const T3k::User& u) { testUser = u; signedInForTesting = true; updateHeader(); }
    void setGridForTesting (bool g) { setGrid (g); }

    struct Item;
    struct TabButton;
    struct Details;
    // Downloads a handful of popular captures and cab IRs (trending on TONE3000) on request.
    static void getStarterTones (AppState&, std::function<void (juce::String progress)> onProgress, std::function<void (int got, juce::String error)> done);

    // Where a tone plays in this song: "Verse · amp", "Bridge · pedal 2" (for the details and tests)
    static juce::StringArray usesInSong (const Project& p, const juce::String& toneId) { return toneUsesInSong (p, toneId); }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;   // the song's tones changed (a tone used, a riff picked): playing, counts, "used in"
    juce::String usesSignature() const;
    juce::String lastUses;
    void load (int page);
    void showLocal();
    void showRemote (const T3k::Page&);
    void updateHeader();
    void layoutItems();
    void addFiles();
    void select (Item*);
    void setGrid (bool);
    void updateCounts();
    void search();
    bool remoteTab() const { return ! tab.startsWith ("my-"); }
    bool signedIn() const { return signedInForTesting || T3k::Session::get().isSignedIn(); }
    juce::String tabTitle() const;
    juce::String tabAbout() const;

    AppState& st;
    juce::String tab = "my-all", query;
    int page = 1, totalPages = 1, requestId = 0;
    juce::String message;          // shown in place of the list (errors, "nothing here")
    bool loading = false, offerPicker = false, grid = false;
    juce::String archFilter = "both", selectedKey;
    bool signedInForTesting = false; T3k::User testUser;

    juce::OwnedArray<TabButton> tabs;
    juce::OwnedArray<Item> items;
    Item* selected = nullptr;
    std::unique_ptr<Details> details;
    juce::Viewport view; juce::Component list;
    juce::TextEditor searchBox;
    // a button with the T3K mark before its text (it opens TONE3000's own picker)
    struct MarkButton : juce::TextButton
    {
        using juce::TextButton::TextButton;
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };
    MarkButton pickerBtn { "MORE ON TONE3000..." };
    juce::TextButton signInBtn { "SIGN IN TO TONE3000" }, codeBtn { "Sign in with a code" }, signOutBtn { "Sign out" },
                     addBtn { "+ ADD FILES..." }, starterBtn { "GET STARTER TONES" }, prevBtn { "<  PREV" }, nextBtn { "NEXT  >" },
                     folderBtn { "OPEN FOLDER" }, closeBtn { "CLOSE" }, splashSignIn { "SIGN IN WITH TONE3000" },
                     listBtn { "LIST" }, gridBtn { "GRID" };
    juce::ComboBox arch;
    juce::HyperlinkButton powered { {}, juce::URL (T3k::siteUrl) };   // "Powered by" + the logo, drawn in paint
    juce::Image avatar;
    juce::String codeShown;        // a sign-in code waiting for approval
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> header, sidebar, footer, middle, splash, titleArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneBrowserPanel)
};
