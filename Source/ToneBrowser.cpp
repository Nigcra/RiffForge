// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "ToneBrowser.h"
#include <BinaryData.h>

namespace T3kBrand
{
juce::Image logo() { return juce::ImageCache::getFromMemory (BinaryData::tone3000_logo_png, BinaryData::tone3000_logo_pngSize); }
juce::Image mark() { return juce::ImageCache::getFromMemory (BinaryData::t3k_mark_png, BinaryData::t3k_mark_pngSize); }
void draw (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> r, bool centred)
{
    if (! img.isValid() || r.isEmpty()) return;
    const float scale = juce::jmin (r.getWidth() / (float) img.getWidth(), r.getHeight() / (float) img.getHeight());
    auto dst = juce::Rectangle<float> ((float) img.getWidth() * scale, (float) img.getHeight() * scale);
    dst = centred ? dst.withCentre (r.getCentre()) : dst.withPosition (r.getX(), r.getCentreY() - dst.getHeight() / 2);
    juce::Graphics::ScopedSaveState ss (g);
    g.setOpacity (1.0f);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (img, dst, juce::RectanglePlacement::stretchToFit);
}
}

static constexpr int kRowH = 58, kCardH = 178, kSideW = 184, kDetailsW = 300;

static juce::Colour hi() { return Theme::modern() ? Theme::accent : Theme::lcd; }
static juce::Colour card() { return Theme::modern() ? Theme::panel : juce::Colour (0xff1b1e2b); }
static juce::Colour windowBg() { return Theme::modern() ? Theme::bg : juce::Colour (0xff15171f); }
static juce::Colour sideBg() { return Theme::modern() ? Theme::panel.withAlpha (0.5f) : juce::Colour (0xff181a24); }
static void ghost (juce::Button& b) { b.getProperties().set ("ghost", true); }
static const juce::String dot (juce::CharPointer_UTF8 ("  \xc2\xb7  "));

static juce::String countText (int n)
{
    if (n >= 1000000) return juce::String (n / 1000000.0, 1) + "M";
    if (n >= 10000) return juce::String (n / 1000) + "k";
    if (n >= 1000) return juce::String (n / 1000.0, 1) + "k";
    return juce::String (n);
}

static void drawTag (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour c, bool solid = false)
{
    g.setColour (solid ? c : c.withAlpha (0.16f)); g.fillRoundedRectangle (r, 4);
    g.setColour (solid ? Theme::textOn (c) : c);
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold).withKerningFactor (0.08f));
    g.drawText (text, r, juce::Justification::centred);
}
static float tagWidth (const juce::String& text)
{
    return (float) juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (9.5f, juce::Font::bold).withKerningFactor (0.08f), text) + 12.0f;
}

static void drawT3kMark (juce::Graphics& g, juce::Rectangle<float> r)
{
    // the T3K mark on pictures of tones that came from TONE3000
    g.setColour (juce::Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (r, 3);
    T3kBrand::draw (g, T3kBrand::mark(), r.reduced (2.0f, 1.5f), true);
}

// A tone's picture, or (none yet) a tile in a colour of its own with what it is on it
static void drawPicture (juce::Graphics& g, juce::Rectangle<float> r, const juce::Image& img, const juce::String& seed, const juce::String& kind, float radius)
{
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path clip; clip.addRoundedRectangle (r, radius); g.reduceClipRegion (clip);
    if (img.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (img, r, juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
        return;
    }
    const auto h = (float) (std::abs (seed.hashCode()) % 360) / 360.0f;
    const auto c1 = juce::Colour::fromHSV (h, 0.55f, 0.55f, 1.0f), c2 = juce::Colour::fromHSV (h, 0.6f, 0.16f, 1.0f);
    g.setGradientFill (juce::ColourGradient (c1, r.getX(), r.getY(), c2, r.getRight(), r.getBottom(), false));
    g.fillRect (r);
    // a simple drawing of what it is
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.42f;
    auto ic = juce::Rectangle<float> (s * (kind == "pedal" ? 0.7f : kind == "cab" ? 1.0f : 1.4f), s).withCentre (r.getCentre());
    if (kind == "pedal")
    {
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillRoundedRectangle (ic, s * 0.12f);
        g.setColour (juce::Colour (0xff111111));
        g.fillEllipse (ic.getX() + ic.getWidth() * 0.15f, ic.getY() + ic.getHeight() * 0.12f, ic.getWidth() * 0.25f, ic.getWidth() * 0.25f);
        g.fillEllipse (ic.getRight() - ic.getWidth() * 0.4f, ic.getY() + ic.getHeight() * 0.12f, ic.getWidth() * 0.25f, ic.getWidth() * 0.25f);
        g.setColour (juce::Colour (0xff8a8781)); g.fillEllipse (ic.getCentreX() - ic.getWidth() * 0.2f, ic.getBottom() - ic.getWidth() * 0.55f, ic.getWidth() * 0.4f, ic.getWidth() * 0.4f);
    }
    else if (kind == "cab")
    {
        g.setColour (juce::Colour (0xff141414)); g.fillRoundedRectangle (ic, s * 0.08f);
        g.setColour (juce::Colours::white.withAlpha (0.3f)); g.drawRoundedRectangle (ic, s * 0.08f, 1.0f);
        g.setColour (juce::Colour (0xff262626)); g.fillEllipse (ic.reduced (s * 0.16f));
        g.setColour (juce::Colour (0xff0a0a0a)); g.fillEllipse (ic.withSizeKeepingCentre (s * 0.24f, s * 0.24f));
    }
    else
    {
        g.setColour (juce::Colour (0xff111111)); g.fillRoundedRectangle (ic, s * 0.1f);
        g.setColour (juce::Colours::white.withAlpha (0.3f)); g.drawRoundedRectangle (ic, s * 0.1f, 1.0f);
        auto panelR = ic.reduced (s * 0.1f).withHeight (s * 0.26f);
        g.setColour (juce::Colours::white.withAlpha (0.22f)); g.fillRoundedRectangle (panelR, 2);
        g.setColour (juce::Colours::white);
        for (int k = 0; k < 4; ++k) g.fillEllipse (panelR.getX() + panelR.getWidth() * (0.14f + 0.22f * (float) k), panelR.getCentreY() - s * 0.05f, s * 0.1f, s * 0.1f);
        g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (ic.reduced (s * 0.1f).withTrimmedTop (s * 0.36f), 2);
    }
}

// ------------------------------------------------------------------ the places on the left
struct ToneBrowserPanel::TabButton : public juce::Button
{
    TabButton (const juce::String& id, const juce::String& label) : juce::Button (label), tabId (id) { setWantsKeyboardFocus (false); }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        auto r = getLocalBounds().toFloat();
        if (selected) { g.setColour (hi().withAlpha (0.16f)); g.fillRoundedRectangle (r, 6); }
        else if (over) { g.setColour (Theme::text.withAlpha (0.06f)); g.fillRoundedRectangle (r, 6); }
        g.setColour (selected ? hi() : Theme::text.withAlpha (0.82f));
        g.setFont (juce::FontOptions (13.0f, selected ? juce::Font::bold : juce::Font::plain));
        g.drawText (getName(), r.withTrimmedLeft (10).withTrimmedRight (30), juce::Justification::centredLeft, true);
        if (count.isNotEmpty())
        {
            g.setColour (tabId == "my-riff" ? Theme::ok : selected ? hi() : Theme::muted);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (count, r.withTrimmedRight (10), juce::Justification::centredRight);
        }
    }
    juce::String tabId, count; bool selected = false;
};

// ------------------------------------------------------------------ one tone, in the list or the grid
struct ToneBrowserPanel::Item : public juce::Component
{
    Item (ToneBrowserPanel& p, const ToneInfo& t) : panel (p), local (t), isLocal (true) { init(); }
    Item (ToneBrowserPanel& p, const T3k::Tone& t) : panel (p), remote (t), isLocal (false) { init(); }

    void init()
    {
        setWantsKeyboardFocus (false);
        juce::Component::SafePointer<Item> safe (this);
        const auto img = isLocal ? local.image : remote.image;
        if (img.isNotEmpty()) T3k::Session::get().image (img, [safe] (juce::Image i) { if (safe) { safe->picture = i; safe->repaint(); if (safe->selected) safe->panel.repaint(); } });
        if (! isLocal && remote.user.avatar.isNotEmpty())
            T3k::Session::get().image (remote.user.avatar, [safe] (juce::Image i) { if (safe) safe->avatar = i; });
        refresh();
    }
    void refresh()
    {
        inLibrary.reset();
        if (! isLocal) for (auto& t : ToneLibrary::get().list()) if (t.t3kTone == remote.id) { inLibrary = t; break; }
        uses = usesInSong (panel.st.project, isLocal ? local.id : inLibrary ? inLibrary->id : juce::String());
        inRiff = false;
        for (auto& u : uses) if (u.startsWith (panel.st.riff().name + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")))) inRiff = true;
    }

    juce::String key() const { return isLocal ? "l:" + local.id : "r:" + remote.id; }
    juce::String slot() const
    {
        const auto fmt = isLocal ? local.type : remote.format;
        const auto gear = isLocal ? local.gear : remote.gear;
        return fmt == "ir" ? "cab" : gear == "pedal" ? "pedal" : "amp";
    }
    static juce::String useText (const juce::String& slot) { return slot == "cab" ? "USE AS CAB" : slot == "pedal" ? "ADD AS PEDAL" : "USE AS AMP"; }
    juce::String title() const { return isLocal ? local.name : remote.title; }
    juce::String archTag() const
    {
        const auto fmt = isLocal ? local.type : remote.format;
        if (fmt == "ir") return "IR";
        if (isLocal) return local.arch == "A2" ? "NAM2" : "NAM";
        return "NAM";
    }
    juce::String kindText() const
    {
        const auto gear = isLocal ? local.gear : remote.gear;
        if ((isLocal ? local.type : remote.format) == "ir") return "Cab IR";
        return gear.isNotEmpty() ? T3k::gearLabel (gear) : juce::String ("Amp");
    }
    juce::String sourceText() const
    {
        if (! isLocal) return remote.user.credit();
        if (local.source == "tone3000") return "TONE3000" + (local.creator.isNotEmpty() ? dot + local.creator : juce::String());
        if (local.source == "example") return "Comes with RiffForge";
        return "Your file" + dot + ToneLibrary::get().getRoot().getChildFile (local.file).getFileName();
    }

    // Use it (getting it from TONE3000 first, if need be). getOnly: just get it.
    void act (bool getOnly = false, juce::String asSlot = {})
    {
        if (asSlot.isEmpty()) asSlot = slot();
        if (isLocal) { if (panel.onUse) panel.onUse (local, asSlot); return; }
        if (inLibrary) { if (! getOnly && panel.onUse) panel.onUse (*inLibrary, asSlot); return; }
        if (downloading || ! (remote.format == "nam" || remote.format == "ir")) return;
        downloading = true;
        panel.select (this);
        juce::Component::SafePointer<Item> safe (this);
        juce::Component::SafePointer<ToneBrowserPanel> sp (&panel);
        AppState* s = &panel.st;
        const auto t = remote.title;
        T3k::Session::get().download (remote, [safe, sp, s, t, getOnly, asSlot] (juce::String id, juce::String err)
        {
            if (err.isNotEmpty()) s->toast ("Couldn't get " + t + ": " + err, {}, {});
            else if (id.isNotEmpty())
            {
                if (! getOnly && sp != nullptr && sp->onUse) { if (auto info = ToneLibrary::get().find (id)) sp->onUse (*info, asSlot); }
                else s->say ("Added " + t + " to your tones");
            }
            if (safe) { safe->downloading = false; safe->refresh(); safe->repaint(); }
            if (sp) sp->select (sp->selected);
        }, panel.archFilter != "1");
    }

    void mouseDown (const juce::MouseEvent&) override { panel.select (this); }
    void mouseDoubleClick (const juce::MouseEvent&) override { act(); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool over = isMouseOver (true);
        g.setColour (selected ? hi().withAlpha (0.14f) : over ? card().brighter (0.06f) : card());
        g.fillRoundedRectangle (b, 8);
        g.setColour (selected ? hi() : inRiff ? Theme::ok.withAlpha (0.6f) : Theme::line);
        g.drawRoundedRectangle (b, 8, selected ? 1.5f : 1.0f);
        const bool fromT3k = ! isLocal || local.source == "tone3000";
        if (gridMode)
        {
            auto pic = b.reduced (6).withHeight (b.getHeight() * 0.52f);
            drawPicture (g, pic, picture, title(), slot(), 6);
            drawTag (g, { pic.getX() + 6, pic.getY() + 6, tagWidth (archTag()), 16 }, archTag(), hi(), false);
            if (inRiff) drawTag (g, { pic.getX() + 6, pic.getBottom() - 22, tagWidth ("PLAYING"), 16 }, "PLAYING", Theme::ok, true);
            if (fromT3k) drawT3kMark (g, { pic.getRight() - 34, pic.getBottom() - 17, 30, 13 });
            auto t = b.reduced (10, 0).withTrimmedTop (pic.getBottom() + 4);
            g.setColour (Theme::text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawFittedText (title(), t.removeFromTop (34).toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
            g.setColour (Theme::muted);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (kindText() + dot + sourceText(), t.removeFromTop (16), juce::Justification::centredLeft, true);
            if (! isLocal)
            {
                g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x93 ")) + countText (remote.downloads), t.removeFromTop (16), juce::Justification::centredLeft);
                if (inLibrary || downloading)
                {
                    g.setColour (downloading ? hi() : Theme::ok);
                    g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                    g.drawText (downloading ? "GETTING..." : juce::String (juce::CharPointer_UTF8 ("IN MY TONES \xe2\x9c\x93")), b.reduced (10, 6), juce::Justification::bottomRight);
                }
            }
            return;
        }
        auto pic = juce::Rectangle<float> (8, 7, b.getHeight() - 14, b.getHeight() - 14);
        drawPicture (g, pic, picture, title(), slot(), 6);
        if (fromT3k) drawT3kMark (g, { pic.getRight() - 24, pic.getBottom() - 11, 22, 10 });
        auto r = b.withTrimmedLeft (pic.getRight() + 10).reduced (0, 8);
        // the tags on the right: playing, what it is, NAM2 / NAM / IR, downloads
        auto right = r.removeFromRight (r.getWidth() * 0.42f);
        float x = right.getRight() - 10;
        auto tagAt = [&] (const juce::String& text, juce::Colour c, bool solid)
        {
            const float w = tagWidth (text);
            drawTag (g, { x - w, right.getCentreY() - 8, w, 16 }, text, c, solid);
            x -= w + 6;
        };
        if (! isLocal)
        {
            g.setColour (inLibrary ? Theme::ok : Theme::muted);
            g.setFont (juce::FontOptions (11.0f));
            const auto txt = downloading ? juce::String ("getting...") : (inLibrary ? juce::String (juce::CharPointer_UTF8 ("\xe2\x9c\x93  ")) : juce::String())
                                                                         + juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x93 ")) + countText (remote.downloads);
            const float w = (float) juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (11.0f), txt) + 18;   // room for fallback-font arrows
            g.drawText (txt, juce::Rectangle<float> (x - w, right.getY(), w, right.getHeight()), juce::Justification::centredRight);
            x -= w + 10;
        }
        tagAt (archTag(), hi(), false);
        tagAt (kindText().toUpperCase(), Theme::muted, false);
        if (inRiff) tagAt ("PLAYING", Theme::ok, false);
        g.setColour (Theme::text);
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        auto textArea = r.withRight ((int) x - 6);
        g.drawText (title(), textArea.removeFromTop (textArea.getHeight() / 2 + 1), juce::Justification::bottomLeft, true);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (sourceText(), textArea.withTrimmedTop (2), juce::Justification::topLeft, true);
    }

    ToneBrowserPanel& panel;
    ToneInfo local; T3k::Tone remote;
    bool isLocal, downloading = false, selected = false, gridMode = false, inRiff = false;
    std::optional<ToneInfo> inLibrary;
    juce::StringArray uses;
    juce::Image picture, avatar;
};

// ------------------------------------------------------------------ the clicked tone's details
struct ToneBrowserPanel::Details : public juce::Component
{
    explicit Details (ToneBrowserPanel& p) : panel (p)
    {
        for (auto* b : { &primary, &secondary, &showFile, &removeBtn }) { b->setWantsKeyboardFocus (false); addChildComponent (b); }
        primary.getProperties().set ("bold", true);
        ghost (showFile); ghost (removeBtn);
        removeBtn.setColour (juce::TextButton::textColourOffId, juce::Colour (0xffff8a80));
        for (auto* h : { &creator, &lic, &pageLink })
        {
            h->setColour (juce::HyperlinkButton::textColourId, hi());
            h->setFont (juce::FontOptions (12.0f), false, juce::Justification::centredLeft);
            addChildComponent (h);
        }
        pageLink.setFont (juce::FontOptions (12.0f), false, juce::Justification::centred);
        // the creator's description can be long (links, settings, mics...): it scrolls in the room that's left
        about.setMultiLine (true, true);
        about.setReadOnly (true);
        about.setCaretVisible (false);
        about.setScrollbarsShown (true);
        about.setWantsKeyboardFocus (false);
        about.setPopupMenuEnabled (true);
        about.setFont (juce::FontOptions (12.0f));
        about.setIndents (0, 0);
        about.setBorder ({});
        for (auto id : { juce::TextEditor::backgroundColourId, juce::TextEditor::outlineColourId, juce::TextEditor::focusedOutlineColourId, juce::TextEditor::shadowColourId })
            about.setColour (id, juce::Colours::transparentBlack);
        addChildComponent (about);
    }

    void show (Item* it)
    {
        item = it;
        for (auto* c : getChildren()) c->setVisible (false);
        if (item == nullptr) { repaint(); return; }
        auto& I = *item;
        const auto slot = I.slot();
        if (I.isLocal)
        {
            primary.setButtonText (Item::useText (slot));
            primary.onClick = [this] { if (item) item->act(); };
            primary.setVisible (true);
            const juce::String other = slot == "amp" ? "pedal" : slot == "pedal" ? "amp" : juce::String();
            secondary.setVisible (other.isNotEmpty());
            secondary.setButtonText (Item::useText (other));
            secondary.onClick = [this, other] { if (item) item->act (false, other); };
            showFile.setButtonText ("SHOW FILE");
            showFile.onClick = [f = ToneLibrary::get().getRoot().getChildFile (I.local.file)] { f.revealToUser(); };
            showFile.setVisible (true);
            removeBtn.setButtonText ("REMOVE...");
            removeBtn.setVisible (I.local.source != "example");
            removeBtn.onClick = [this]
            {
                if (item == nullptr) return;
                const auto id = item->local.id, name = item->local.name, sl = item->slot();
                const auto uses = item->uses;
                juce::Component::SafePointer<ToneBrowserPanel> safe (&panel);
                juce::String why = sl == "pedal" ? juce::String ("It's deleted from your tone library. Songs that use it skip that pedal until you add it again.")
                                                 : "It's deleted from your tone library. Songs that use it play the classic " + juce::String (sl == "cab" ? "cab" : "amp") + " until you add it again.";
                if (! uses.isEmpty()) why = "This song uses it (" + uses.joinIntoString (", ") + ").\n\n" + why;
                juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Remove \"" + name + "\"?", why, "REMOVE", "KEEP", &panel,
                    juce::ModalCallbackFunction::create ([safe, id, name] (int r)
                    {
                        if (r != 1 || safe == nullptr) return;
                        juce::String err;
                        if (ToneLibrary::get().remove (id, err)) safe->st.say ("Removed " + name);
                        else if (err.isNotEmpty()) juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't remove it", err);
                    }));
            };
        }
        else
        {
            const bool playable = I.remote.format == "nam" || I.remote.format == "ir";
            primary.setVisible (true);
            primary.setEnabled (playable && ! I.downloading);
            primary.setButtonText (! playable ? juce::String ("NOT A NAM / IR") : I.downloading ? juce::String ("GETTING...")
                                   : I.inLibrary ? Item::useText (slot) : "GET AND " + Item::useText (slot));
            primary.onClick = [this] { if (item) item->act(); };
            secondary.setVisible (playable && ! I.inLibrary);
            secondary.setEnabled (! I.downloading);
            secondary.setButtonText ("GET ONLY");
            secondary.onClick = [this] { if (item) item->act (true); };
            if (I.remote.user.url.isNotEmpty()) { creator.setButtonText (I.remote.user.credit()); creator.setURL (juce::URL (I.remote.user.url)); creator.setVisible (true); }
            if (I.remote.description.trim().isNotEmpty())
            {
                about.setColour (juce::TextEditor::textColourId, Theme::text.withAlpha (0.8f));
                about.setText (I.remote.description.trim(), false);
                about.moveCaretToTop (false);
                about.setVisible (true);
            }
            if (I.remote.url.isNotEmpty())
            {
                pageLink.setButtonText (juce::String (juce::CharPointer_UTF8 ("Open on TONE3000 \xe2\x86\x97")));
                pageLink.setURL (juce::URL (I.remote.url));
                pageLink.setVisible (true);
            }
        }
        const auto licCode = I.isLocal ? I.local.license : I.remote.license;
        if (licCode.isNotEmpty())
        {
            lic.setButtonText (I.isLocal && I.local.source != "tone3000" ? licCode : T3k::licenseLabel (licCode));
            lic.setURL (juce::URL (licCode.startsWith ("cc-") ? "https://creativecommons.org/licenses/" + licCode.substring (3) + "/4.0/"
                                   : licCode == "cco" || licCode == "cc0" ? juce::String ("https://creativecommons.org/publicdomain/zero/1.0/")
                                   : I.isLocal && I.local.source == "example" ? I.local.url : juce::String (T3k::siteUrl) + "/terms"));
            lic.setVisible (true);
        }
        resized();
        repaint();
    }

    // where the creator's name and the licence go (as paint() lays the details out)
    void computeLinks()
    {
        if (item == nullptr) return;
        auto& I = *item;
        auto r = getLocalBounds().reduced (16);
        r.removeFromTop (150 + 12);
        const auto t = I.title();
        const int lines = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (17.0f, juce::Font::bold), t) > r.getWidth() ? 2 : 1;
        r.removeFromTop (lines * 22);
        creatorY = r.getY() + 1;
        r.removeFromTop (20 + 8);
        const int cw = (r.getWidth() - 8) / 2;
        licArea = juce::Rectangle<int> (r.getX() + cw + 8, r.getY() + 46, cw, 40).reduced (6, 4).withTrimmedTop (15);
        r.removeFromTop (2 * 46 + 4);
        if (! I.uses.isEmpty()) r.removeFromTop (16 + 2 + usesRows (r.getWidth()) * 22 + 6);
        aboutTop = r.getY();
    }

    // how many rows the "Used in this song" chips take (as paint() wraps them; at most 3)
    int usesRows (int width) const
    {
        if (item == nullptr || item->uses.isEmpty()) return 0;
        int rows = 1; float x = 0;
        for (auto& u : item->uses)
        {
            const float w = juce::jmin ((float) width, tagWidth (u.toUpperCase()));
            if (x > 0 && x + w > (float) width) { ++rows; x = 0; }
            x += w + 6;
        }
        return juce::jmin (rows, 3);
    }

    void resized() override
    {
        computeLinks();
        auto r = getLocalBounds().reduced (16);
        auto bottom = r.removeFromBottom (item != nullptr && item->isLocal ? 30 + 8 + 36 : (pageLink.isVisible() ? 22 + 8 : 0) + 36 + (secondary.isVisible() ? 8 + 30 : 0));
        if (item == nullptr) return;
        const int buttonsTop = bottom.getY();
        if (item->isLocal)
        {
            auto row1 = bottom.removeFromTop (36);
            if (secondary.isVisible()) { primary.setBounds (row1.removeFromLeft (row1.getWidth() / 2 - 4)); row1.removeFromLeft (8); secondary.setBounds (row1); }
            else primary.setBounds (row1);
            bottom.removeFromTop (8);
            auto row2 = bottom.removeFromTop (30);
            if (removeBtn.isVisible()) { showFile.setBounds (row2.removeFromLeft (row2.getWidth() / 2 - 4)); row2.removeFromLeft (8); removeBtn.setBounds (row2); }
            else showFile.setBounds (row2);
        }
        else
        {
            primary.setBounds (bottom.removeFromTop (36));
            if (secondary.isVisible()) { bottom.removeFromTop (8); secondary.setBounds (bottom.removeFromTop (30)); }
            if (pageLink.isVisible()) { bottom.removeFromTop (8); pageLink.setBounds (bottom.removeFromTop (22)); }
        }
        // the creator's name and the licence sit where paint() leaves room for them
        creator.setBounds (16 + 22, creatorY, getWidth() - 54, 18);
        lic.setBounds (licArea);
        // the description: under an "About" label, down to the buttons
        auto ab = juce::Rectangle<int> (r.getX(), aboutTop + 18, r.getWidth(), buttonsTop - 10 - (aboutTop + 18));
        aboutRoom = ab.getHeight() >= 40;
        about.setBounds (aboutRoom ? ab : juce::Rectangle<int>());

    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (sideBg());
        g.setColour (Theme::line); g.fillRect (0, 0, 1, getHeight());
        auto r = getLocalBounds().reduced (16);
        if (item == nullptr)
        {
            g.setColour (Theme::muted);
            g.setFont (juce::FontOptions (13.0f));
            g.drawFittedText ("Click a tone to see what it is, who made it, and the riffs that use it.\n\nDouble-click a tone to use it.", r.reduced (10, 80), juce::Justification::centredTop, 6, 0.9f);
            return;
        }
        auto& I = *item;
        auto pic = r.removeFromTop (150).toFloat();
        drawPicture (g, pic, I.picture, I.title(), I.slot(), 10);
        drawTag (g, { pic.getX() + 10, pic.getY() + 10, tagWidth (I.archTag()), 18 }, I.archTag(), hi(), false);
        if (I.inRiff) drawTag (g, { pic.getX() + 10, pic.getBottom() - 28, tagWidth ("PLAYING IN " + panel.st.riff().name.toUpperCase()), 18 },
                               "PLAYING IN " + panel.st.riff().name.toUpperCase(), Theme::ok, true);
        if (! I.isLocal || I.local.source == "tone3000") drawT3kMark (g, { pic.getRight() - 40, pic.getBottom() - 20, 34, 15 });
        r.removeFromTop (12);
        g.setColour (Theme::text);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        const auto t = I.title();
        const int lines = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (17.0f, juce::Font::bold), t) > r.getWidth() ? 2 : 1;
        g.drawFittedText (t, r.removeFromTop (lines * 22).toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
        // by: the creator (a link for TONE3000 tones) or where it came from
        auto by = r.removeFromTop (20);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (12.0f));
        if (! I.isLocal)
        {
            g.drawText ("by", by, juce::Justification::centredLeft);
            if (! creator.isVisible()) g.drawText (I.remote.user.credit(), by.withTrimmedLeft (22), juce::Justification::centredLeft);
        }
        else g.drawText (I.isLocal && I.local.source == "tone3000" ? "from TONE3000" + (I.local.creator.isNotEmpty() ? juce::String (" by ") + I.local.creator : juce::String())
                                                                  : I.sourceText(), by, juce::Justification::centredLeft, true);
        r.removeFromTop (8);
        // the facts, two by two
        juce::StringArray names, values;
        names.add ("Kind"); values.add (I.kindText() + (I.archTag() != "IR" ? juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + I.archTag() : juce::String()));
        if (I.isLocal)
        {
            names.add ("Source"); values.add (I.local.source == "tone3000" ? juce::String ("TONE3000") : I.local.source == "example" ? juce::String ("RiffForge") : juce::String ("Your file"));
            names.add ("Size"); values.add (I.local.size.isNotEmpty() ? I.local.size.substring (0, 1).toUpperCase() + I.local.size.substring (1) : juce::String ("Standard"));
        }
        else
        {
            names.add ("Downloads"); values.add (countText (I.remote.downloads));
            names.add ("Favorites"); values.add (countText (I.remote.favorites));
        }
        names.add ("Licence"); values.add (lic.isVisible() ? juce::String() : juce::String ("Not given"));
        const int cw = (r.getWidth() - 8) / 2;
        for (int i = 0; i < names.size(); ++i)
        {
            auto cell = juce::Rectangle<int> (r.getX() + (i % 2) * (cw + 8), r.getY() + (i / 2) * 46, cw, 40);
            g.setColour (Theme::panel2.withAlpha (0.6f)); g.fillRoundedRectangle (cell.toFloat(), 6);
            g.setColour (Theme::muted); g.setFont (juce::FontOptions (10.5f));
            g.drawText (names[i], cell.reduced (8, 4).removeFromTop (14), juce::Justification::centredLeft);
            g.setColour (Theme::text); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (values[i], cell.reduced (8, 4).withTrimmedTop (15), juce::Justification::centredLeft, true);
        }
        r.removeFromTop (((names.size() + 1) / 2) * 46 + 4);
        // where this song uses it
        if (! I.uses.isEmpty())
        {
            g.setColour (Theme::muted); g.setFont (juce::FontOptions (10.5f));
            g.drawText ("Used in this song", r.removeFromTop (16), juce::Justification::centredLeft);
            float x = (float) r.getX(), y = (float) r.getY() + 2;
            for (auto& u : I.uses)
            {
                const float w = juce::jmin ((float) r.getWidth(), tagWidth (u.toUpperCase()));
                if (x > (float) r.getX() && x + w > (float) r.getRight()) { x = (float) r.getX(); y += 22; }
                if (y >= (float) r.getY() + 2 + 3 * 22) break;
                drawTag (g, { x, y, w, 18 }, u.toUpperCase(), u.startsWith (panel.st.riff().name + " ") ? hi() : Theme::muted);
                x += w + 6;
            }
        }
        if (about.isVisible() && aboutRoom)
        {
            g.setColour (Theme::muted); g.setFont (juce::FontOptions (10.5f));
            g.drawText ("About", juce::Rectangle<int> (16, aboutTop, getWidth() - 32, 16), juce::Justification::centredLeft);
        }
    }

    ToneBrowserPanel& panel;
    Item* item = nullptr;
    juce::TextButton primary, secondary, showFile, removeBtn;
    juce::HyperlinkButton creator, lic, pageLink;
    juce::TextEditor about;
    int creatorY = 0, aboutTop = 0;
    bool aboutRoom = false;
    juce::Rectangle<int> licArea;
};

// ------------------------------------------------------------------ panel
ToneBrowserPanel::ToneBrowserPanel (AppState& s) : st (s)
{
    auto addTab = [this] (const juce::String& id, const juce::String& label)
    {
        auto* b = tabs.add (new TabButton (id, label));
        b->onClick = [this, id] { showTab (id); };
        addAndMakeVisible (b);
    };
    addTab ("my-all", "All my tones");
    addTab ("my-nam", "Amps");
    addTab ("my-pedal", "Pedals");
    addTab ("my-ir", "Cabs (IR)");
    addTab ("my-riff", "In this riff");
    addTab ("t3k-trending", "Trending");
    addTab ("t3k-latest", "Latest");
    addTab ("t3k-pedals", "Pedals");
    if (T3k::genreBrowsing)
        for (auto& g : T3k::genres()) addTab ("genre-" + g, g);
    addTab ("t3k-fav", "Favorites");
    addTab ("t3k-dl", "Downloads");
    addTab ("t3k-created", "Uploads");

    details = std::make_unique<Details> (*this);
    addAndMakeVisible (*details);

    for (juce::TextButton* b : std::initializer_list<juce::TextButton*> { &signInBtn, &codeBtn, &signOutBtn, &addBtn, &starterBtn, &prevBtn, &nextBtn, &pickerBtn, &folderBtn, &closeBtn, &splashSignIn, &listBtn, &gridBtn })
    { b->setWantsKeyboardFocus (false); addChildComponent (b); }
    for (juce::TextButton* b : std::initializer_list<juce::TextButton*> { &codeBtn, &signOutBtn, &prevBtn, &nextBtn, &folderBtn }) ghost (*b);
    addBtn.getProperties().set ("bold", true);
    addAndMakeVisible (view);
    view.setViewedComponent (&list, false);
    view.setScrollBarsShown (true, false);
    powered.setTooltip (T3k::siteUrl);
    powered.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    addAndMakeVisible (powered);

    // the search: your tones as you type; TONE3000 when you press Return
    addAndMakeVisible (searchBox);
    searchBox.setTextToShowWhenEmpty ("Search your tones and TONE3000", Theme::muted);
    searchBox.setFont (juce::FontOptions (13.0f));
    searchBox.setIndents (30, 8);
    searchBox.setColour (juce::TextEditor::backgroundColourId, Theme::modern() ? Theme::screen : juce::Colour (0xff07080c));
    searchBox.setColour (juce::TextEditor::textColourId, Theme::text);
    searchBox.setColour (juce::TextEditor::outlineColourId, Theme::line);
    searchBox.setColour (juce::TextEditor::focusedOutlineColourId, hi());
    searchBox.onTextChange = [this] { if (! remoteTab()) { query = searchBox.getText().trim(); load (1); } };
    searchBox.onReturnKey = [this] { search(); };
    searchBox.setTooltip ("Type to find your tones. Press Return to search TONE3000 too.");

    // LIST | GRID
    listBtn.setClickingTogglesState (false); gridBtn.setClickingTogglesState (false);
    listBtn.setConnectedEdges (juce::Button::ConnectedOnRight); gridBtn.setConnectedEdges (juce::Button::ConnectedOnLeft);
    listBtn.onClick = [this] { setGrid (false); };
    gridBtn.onClick = [this] { setGrid (true); };
    listBtn.setTooltip ("The tones as a list"); gridBtn.setTooltip ("The tones as a grid of pictures");
    listBtn.setVisible (true); gridBtn.setVisible (true);
    grid = st.props.getUserSettings()->getValue ("toneView") == "grid";

    arch.addItem ("NAM2 + NAM", 1); arch.addItem ("NAM2 (A2) only", 2); arch.addItem ("NAM (A1) only", 3);
    arch.setSelectedId (1, juce::dontSendNotification);
    arch.setTooltip ("NAM2 (A2) captures are newer and lighter on your computer; NAM (A1) is the original format. RiffForge plays both.");
    arch.onChange = [this] { archFilter = arch.getSelectedId() == 2 ? "2" : arch.getSelectedId() == 3 ? "1" : "both"; load (1); };
    addChildComponent (arch);

    signInBtn.onClick = splashSignIn.onClick = [] { T3k::Session::get().signIn(); };
    signInBtn.setTooltip ("Opens TONE3000 in your browser. Approve RiffForge there and you'll come straight back.");
    codeBtn.setTooltip ("Use this if your browser doesn't bring you back to RiffForge after signing in");
    codeBtn.onClick = [this]
    {
        juce::Component::SafePointer<ToneBrowserPanel> safe (this);
        T3k::Session::get().signInWithCode (
            [safe] (juce::String code, juce::String url)
            {
                if (safe == nullptr) return;
                safe->codeShown = code;
                juce::URL (url).launchInDefaultBrowser();
                safe->repaint();
            },
            [safe] (juce::String err)
            {
                if (safe == nullptr) return;
                safe->codeShown = {};
                if (err.isNotEmpty()) safe->st.toast (err, {}, {});
                safe->repaint();
            });
    };
    signOutBtn.onClick = [] { T3k::Session::get().signOut(); };
    addBtn.onClick = [this] { addFiles(); };
    addBtn.setTooltip ("Add your own .nam captures (NAM and NAM2) and .wav cab impulse responses");
    starterBtn.setTooltip ("Downloads a few of TONE3000's trending amp captures and cab IRs, so you can start playing");
    starterBtn.onClick = [this]
    {
        if (! signedIn()) { st.say ("Sign in to TONE3000 first (it's free)"); showTab ("t3k-trending"); return; }
        starterBtn.setEnabled (false);
        juce::Component::SafePointer<ToneBrowserPanel> safe (this);
        AppState* s = &st;
        getStarterTones (st, [safe] (juce::String p) { if (safe) safe->starterBtn.setButtonText (p); },
            [safe, s] (int got, juce::String err)
            {
                if (err.isNotEmpty()) s->toast ("Starter tones: " + err, {}, {});
                else s->say ("Added " + juce::String (got) + " starter tones. Pick one with USE AS AMP");
                if (safe) { safe->starterBtn.setEnabled (true); safe->starterBtn.setButtonText ("GET STARTER TONES"); safe->showTab ("my-all"); }
            });
    };
    prevBtn.onClick = [this] { if (page > 1) load (page - 1); };
    nextBtn.onClick = [this] { if (page < totalPages) load (page + 1); };
    pickerBtn.setTooltip ("Opens TONE3000's full catalogue in your browser. Pick a tone there and it comes back to RiffForge");
    pickerBtn.onClick = [this] { if (! signedIn()) T3k::Session::get().signIn(); else T3k::Session::get().openPicker(); };
    folderBtn.onClick = [] { auto f = ToneLibrary::get().getRoot(); f.createDirectory(); f.startAsProcess(); };
    folderBtn.setTooltip ("Show where your captures and IRs are kept");
    closeBtn.onClick = [this] { if (onClose) onClose(); };

    setWantsKeyboardFocus (true);
    lastUses = usesSignature();
    startTimer (400);
    ToneLibrary::get().addChangeListener (this);
    T3k::Session::get().addChangeListener (this);
    setSize (980, 720);
    updateHeader();
    setGrid (grid);
    showTab ("my-all");
}

ToneBrowserPanel::~ToneBrowserPanel()
{
    T3k::Session::get().cancelCodeSignIn();
    ToneLibrary::get().removeChangeListener (this);
    T3k::Session::get().removeChangeListener (this);
    selected = nullptr;
    details = nullptr;
}

void ToneBrowserPanel::changeListenerCallback (juce::ChangeBroadcaster* b)
{
    if (b == &T3k::Session::get())
    {
        const bool was = signInBtn.isVisible();
        updateHeader();
        if (was && signedIn() && remoteTab()) load (1);   // just signed in
        else if (! signedIn() && remoteTab()) load (1);    // just signed out: back to the splash
        if (auto e = T3k::Session::get().lastError(); e.isNotEmpty() && ! signedIn()) message = e;
        repaint();
        return;
    }
    // the library changed
    updateCounts();
    if (remoteTab()) { for (auto* it : items) { it->refresh(); it->repaint(); } select (selected); }
    else load (1);
}

juce::String ToneBrowserPanel::usesSignature() const
{
    juce::String s = st.selRiff;
    for (auto& r : st.project.riffs)
    {
        const auto& R = r.rack;
        s << "|" << r.id << ":" << R.amp.source << R.amp.nam << R.cab.source << R.cab.ir << R.amp2.nam << R.cab2.ir << R.order.joinIntoString (",");
        for (auto& p : R.pedals) s << p.nam;
    }
    return s;
}

void ToneBrowserPanel::timerCallback()
{
    const auto now = usesSignature();
    if (now == lastUses) return;
    lastUses = now;
    updateCounts();
    if (tab == "my-riff") { load (1); return; }
    for (auto* it : items) { it->refresh(); it->repaint(); }
    details->show (selected);
    repaint();
}

void ToneBrowserPanel::updateHeader()
{
    const bool in = signedIn();
    signInBtn.setVisible (! in);
    signOutBtn.setVisible (in);
    codeBtn.setVisible (! in && codeShown.isEmpty());
    avatar = {};
    if (in)
    {
        const auto u = signedInForTesting ? testUser : T3k::Session::get().getUser();
        juce::Component::SafePointer<ToneBrowserPanel> safe (this);
        if (u.avatar.isNotEmpty()) T3k::Session::get().image (u.avatar, [safe] (juce::Image i) { if (safe) { safe->avatar = i; safe->repaint(); } });
    }
    resized();
    repaint();
}

void ToneBrowserPanel::updateCounts()
{
    const auto all = ToneLibrary::get().list();
    int nam = 0, pedal = 0, ir = 0, riff = 0;
    for (auto& t : all)
    {
        if (t.type == "ir") ++ir; else if (t.gear == "pedal") ++pedal; else ++nam;
        if (! usesInSong (st.project, t.id).isEmpty())
            for (auto& u : usesInSong (st.project, t.id)) if (u.startsWith (st.riff().name + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")))) { ++riff; break; }
    }
    for (auto* t : tabs)
    {
        t->count = t->tabId == "my-all" ? juce::String ((int) all.size()) : t->tabId == "my-nam" ? juce::String (nam) : t->tabId == "my-pedal" ? juce::String (pedal)
                 : t->tabId == "my-ir" ? juce::String (ir) : t->tabId == "my-riff" ? juce::String (riff) : juce::String();
        t->repaint();
    }
}

void ToneBrowserPanel::showTab (const juce::String& id)
{
    tab = id;
    if (id != "t3k-search" && remoteTab()) query = {};
    for (auto* t : tabs) { t->selected = t->tabId == id; t->repaint(); }
    arch.setVisible (id.startsWith ("genre-") || id == "t3k-pedals" || id == "t3k-search");
    selectedKey = {};
    updateCounts();
    load (1);
}

void ToneBrowserPanel::search()
{
    const auto q = searchBox.getText().trim();
    if (q.isEmpty()) return;
    if (! signedIn()) { st.say ("Sign in to TONE3000 to search it (it's free)"); showTab ("t3k-trending"); return; }
    query = q;
    tab = "t3k-search";
    for (auto* t : tabs) { t->selected = false; t->repaint(); }
    arch.setVisible (true);
    selectedKey = {};
    load (1);
}

void ToneBrowserPanel::setGrid (bool g)
{
    grid = g;
    st.props.getUserSettings()->setValue ("toneView", g ? "grid" : "list");
    listBtn.setToggleState (! g, juce::dontSendNotification);
    gridBtn.setToggleState (g, juce::dontSendNotification);
    listBtn.getProperties().set ("ghost", g); gridBtn.getProperties().set ("ghost", ! g);
    listBtn.repaint(); gridBtn.repaint();
    for (auto* it : items) it->gridMode = g;
    layoutItems();
}

void ToneBrowserPanel::select (Item* it)
{
    if (it != nullptr && items.indexOf (it) < 0) it = nullptr;
    for (auto* x : items) if (x->selected != (x == it)) { x->selected = x == it; x->repaint(); }
    selected = it;
    selectedKey = it != nullptr ? it->key() : juce::String();
    details->show (it);
    if (it != nullptr) view.setViewPosition (view.getViewPositionX(), juce::jlimit (it->getBottom() - view.getHeight(), it->getY(), view.getViewPositionY()));
}

bool ToneBrowserPanel::keyPressed (const juce::KeyPress& k)
{
    if (items.isEmpty()) return false;
    const int i = selected != nullptr ? items.indexOf (selected) : -1;
    const int cols = grid ? juce::jmax (1, list.getWidth() / 170) : 1;
    if (k == juce::KeyPress::downKey || (grid && k == juce::KeyPress::rightKey)) { select (items[juce::jmin (items.size() - 1, i < 0 ? 0 : i + (k == juce::KeyPress::downKey ? cols : 1))]); return true; }
    if (k == juce::KeyPress::upKey || (grid && k == juce::KeyPress::leftKey)) { select (items[juce::jmax (0, i < 0 ? 0 : i - (k == juce::KeyPress::upKey ? cols : 1))]); return true; }
    if (k == juce::KeyPress::returnKey && selected != nullptr) { selected->act(); return true; }
    return false;
}

void ToneBrowserPanel::showLocal()
{
    items.clear();
    selected = nullptr;
    const auto type = tab == "my-nam" || tab == "my-pedal" ? juce::String ("nam") : tab == "my-ir" ? juce::String ("ir") : juce::String();
    for (auto& t : ToneLibrary::get().list (type))
    {
        // (TONE3000 says which captures are pedals; the rest count as amps)
        if (tab == "my-pedal" && t.gear != "pedal") continue;
        if (tab == "my-nam" && t.gear == "pedal") continue;
        if (query.isNotEmpty() && ! (t.name.containsIgnoreCase (query) || t.creator.containsIgnoreCase (query) || t.gear.containsIgnoreCase (query))) continue;
        auto* it = new Item (*this, t);
        if (tab == "my-riff" && ! it->inRiff) { delete it; continue; }
        it->gridMode = grid;
        list.addAndMakeVisible (items.add (it));
    }
    totalPages = 1;
    if (items.isEmpty()) message = query.isNotEmpty() ? "None of your tones match \"" + query + "\". Press Return to search TONE3000."
                                 : tab == "my-riff" ? juce::String ("This riff plays only built-in amps, cabs and pedals. Pick a capture or IR here and USE it.")
                                 : type == "ir" ? juce::String ("No cab IRs yet. Add your own .wav impulse responses, or get some from TONE3000.")
                                 : tab == "my-pedal" ? juce::String ("No pedal captures yet. Get some from TONE3000 (Pedals, on the left), or pick any capture straight from a pedal in the AMP RACK.")
                                                     : juce::String ("No tones yet. Add your own .nam files, or get some from TONE3000.");
    layoutItems();
}

void ToneBrowserPanel::showRemote (const T3k::Page& p)
{
    items.clear();
    selected = nullptr;
    for (auto& t : p.tones)
        if (t.format == "nam" || t.format == "ir")   // what RiffForge can play
        {
            auto* it = new Item (*this, t);
            it->gridMode = grid;
            list.addAndMakeVisible (items.add (it));
        }
    page = p.page; totalPages = p.totalPages;
    if (items.isEmpty() && message.isEmpty()) message = tab == "t3k-search" ? "Nothing on TONE3000 matches \"" + query + "\" that RiffForge can play." : juce::String ("Nothing here yet.");
    layoutItems();
}

void ToneBrowserPanel::showPageForTesting (const T3k::Page& p, const juce::String& tabId)
{
    tab = tabId;
    for (auto* t : tabs) { t->selected = t->tabId == tabId; t->repaint(); }
    arch.setVisible (tabId.startsWith ("genre-") || tabId == "t3k-pedals");
    message = {}; loading = false;
    showRemote (p);
    if (! items.isEmpty()) select (items[juce::jmin (2, items.size() - 1)]);
    repaint();
}

void ToneBrowserPanel::load (int newPage)
{
    page = newPage;
    items.clear();
    selected = nullptr;
    details->show (nullptr);
    message = {};
    offerPicker = false;
    loading = false;
    const int req = ++requestId;
    if (! remoteTab())
    {
        showLocal();
        // keep the clicked tone, or show the first
        Item* keep = nullptr;
        for (auto* it : items) if (it->key() == selectedKey) keep = it;
        select (keep != nullptr ? keep : items.isEmpty() ? nullptr : items[0]);
        repaint();
        return;
    }
    if (! signedIn()) { layoutItems(); repaint(); return; }   // the splash shows instead

    juce::String path; juce::StringPairArray params;
    const bool paged = tab == "t3k-fav" || tab == "t3k-dl" || tab == "t3k-created";
    if (tab == "t3k-trending") path = "/tones/trending";
    else if (tab == "t3k-latest") path = "/tones/latest";
    else if (tab == "t3k-fav") path = "/tones/favorited";
    else if (tab == "t3k-dl") path = "/tones/downloaded";
    else if (tab == "t3k-created") path = "/tones/created";
    if (paged) { params.set ("page", juce::String (page)); params.set ("page_size", "24"); }
    if (tab == "t3k-pedals" || tab == "t3k-search")
    {
        // the most downloaded pedal captures, or what matches the search (NAM, A1 or A2, and IRs)
        path = "/tones/search";
        params = T3k::searchParams ({}, archFilter, page);
        params.remove ("tags");
        if (tab == "t3k-pedals") params.set ("gears", "pedal");
        else { params.set ("query", query); params.set ("gears", "amp_amp-cab_pedal_cab"); params.remove ("format"); params.set ("sort", "best-match"); }
    }
    juce::String genre;
    if (tab.startsWith ("genre-"))
    {
        genre = tab.fromFirstOccurrenceOf ("genre-", false, false);
        path = "/tones/search";
        params = T3k::searchParams (genre, archFilter, page);
    }
    loading = true;
    layoutItems(); repaint();
    juce::Component::SafePointer<ToneBrowserPanel> safe (this);
    std::shared_ptr<std::function<void (juce::var, juce::String)>> handle = std::make_shared<std::function<void (juce::var, juce::String)>>();
    auto triedQuery = std::make_shared<bool> (false);
    *handle = [safe, req, genre, params, triedQuery, handle] (juce::var json, juce::String err)
    {
        if (safe == nullptr || safe->requestId != req) return;
        auto& self = *safe;
        auto p = T3k::parsePage (json);
        // a genre with no tag of that name: search for the word instead
        if (err.isEmpty() && genre.isNotEmpty() && p.tones.empty() && ! *triedQuery)
        {
            *triedQuery = true;
            auto q = params; q.remove ("tags"); q.set ("query", genre);
            T3k::Session::get().search (q, *handle);
            return;
        }
        self.loading = false;
        if (err.isNotEmpty())
        {
            self.message = err;
            if (genre.isNotEmpty())
            {
                self.message << "\n\nBrowsing by genre needs TONE3000's go-ahead, which RiffForge has asked for. Until then, "
                                "MORE ON TONE3000... opens their full catalogue to pick from.";
                self.offerPicker = true;
            }
            self.items.clear(); self.selected = nullptr; self.layoutItems(); self.repaint();
            return;
        }
        self.showRemote (p);
        self.select (self.items.isEmpty() ? nullptr : self.items[0]);
        self.repaint();
    };
    if (path == "/tones/search") T3k::Session::get().search (params, *handle);
    else T3k::Session::get().request (path, params, *handle);
}

void ToneBrowserPanel::addFiles()
{
    chooser = std::make_unique<juce::FileChooser> ("Add NAM captures and cab IRs", juce::File::getSpecialLocation (juce::File::userHomeDirectory), "*.nam;*.wav;*.aif;*.aiff;*.flac");
    juce::Component::SafePointer<ToneBrowserPanel> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
        [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            int added = 0; juce::StringArray problems;
            for (auto& f : fc.getResults())
            {
                juce::String err;
                if (ToneLibrary::get().importFile (f, err).isNotEmpty()) ++added;
                else problems.add (f.getFileName() + ": " + err);
            }
            if (added > 0) safe->st.say ("Added " + juce::String (added) + (added == 1 ? " tone" : " tones"));
            if (! problems.isEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Some files weren't added", problems.joinIntoString ("\n"));
        });
}

void ToneBrowserPanel::layoutItems()
{
    const int w = juce::jmax (100, view.getWidth() - view.getScrollBarThickness() - 4);
    int y = 0;
    if (grid)
    {
        const int cols = juce::jmax (2, w / 170), gap = 10;
        const int cw = (w - gap * (cols - 1)) / cols;
        for (int i = 0; i < items.size(); ++i)
        {
            items[i]->setBounds ((i % cols) * (cw + gap), (i / cols) * (kCardH + gap), cw, kCardH);
            y = items[i]->getBottom() + gap;
        }
    }
    else
        for (auto* it : items) { it->setBounds (0, y, w, kRowH); y += kRowH + 6; }
    list.setSize (w, juce::jmax (y, 10));
    const bool splashOn = remoteTab() && ! signedIn();
    view.setVisible (! splashOn && message.isEmpty() && ! loading);
    details->setVisible (! splashOn);
    listBtn.setVisible (! splashOn); gridBtn.setVisible (! splashOn);
    splashSignIn.setVisible (splashOn);
    prevBtn.setVisible (remoteTab() && ! splashOn && totalPages > 1);
    nextBtn.setVisible (prevBtn.isVisible());
    prevBtn.setEnabled (page > 1); nextBtn.setEnabled (page < totalPages);
    folderBtn.setVisible (! remoteTab());
    starterBtn.setVisible (true);
    pickerBtn.setVisible (true);
    closeBtn.setVisible (true);
    addBtn.setVisible (true);
    if (splashOn)
    {
        auto c = splash.withSizeKeepingCentre (juce::jmin (520, splash.getWidth()), 300);
        splashSignIn.setBounds (c.getCentreX() - 130, c.getBottom() - 92, 260, 34);
        codeBtn.setBounds (c.getCentreX() - 100, c.getBottom() - 48, 200, 24);
        codeBtn.setVisible (codeShown.isEmpty());
    }
}

juce::String ToneBrowserPanel::tabTitle() const
{
    if (tab == "t3k-search") return "\"" + query + "\"";
    for (auto* b : tabs) if (b->selected) return tab.startsWith ("genre-") ? b->getName() + " tones" : tab == "t3k-pedals" ? juce::String ("Pedals") : b->getName();
    return {};
}

juce::String ToneBrowserPanel::tabAbout() const
{
    if (tab == "my-all") return "on this computer";
    if (tab == "my-nam") return "amp and full-rig captures";
    if (tab == "my-pedal") return "captures TONE3000 marks as pedals";
    if (tab == "my-ir") return "cab impulse responses";
    if (tab == "my-riff") return "the captures and IRs " + st.riff().name + " plays";
    if (tab == "t3k-trending") return "popular on TONE3000 right now";
    if (tab == "t3k-latest") return "just added to TONE3000";
    if (tab == "t3k-pedals") return "the most downloaded pedal captures";
    if (tab == "t3k-search") return "on TONE3000";
    if (tab == "t3k-fav") return "tones you favorited";
    if (tab == "t3k-dl") return "tones you downloaded";
    if (tab == "t3k-created") return "tones you uploaded";
    return {};
}

void ToneBrowserPanel::resized()
{
    auto r = getLocalBounds();
    header = r.removeFromTop (60).reduced (20, 12);
    footer = r.removeFromBottom (52).reduced (20, 11);
    sidebar = r.removeFromLeft (kSideW);
    auto detailsArea = r.removeFromRight (juce::jlimit (kDetailsW, 400, getWidth() / 5));
    details->setBounds (detailsArea);
    middle = r.reduced (14, 0);

    // header: Tones | the search | + ADD FILES, the account
    auto h = header;
    h.removeFromLeft (90);
    auto right = h.removeFromRight (360);
    addBtn.setBounds (right.removeFromLeft (124).withSizeKeepingCentre (124, 32));
    right.removeFromLeft (12);
    if (signedIn()) signOutBtn.setBounds (right.removeFromRight (70).withSizeKeepingCentre (70, 24));
    else signInBtn.setBounds (right.removeFromRight (190).withSizeKeepingCentre (190, 30));
    if (! signedIn() && codeShown.isEmpty() && ! (remoteTab() && ! signedIn())) codeBtn.setBounds (header.removeFromBottom (0));
    h.removeFromRight (14);
    searchBox.setBounds (h.withSizeKeepingCentre (h.getWidth(), 34));

    // the places
    auto s = sidebar.reduced (10, 4);
    s.removeFromTop (22);   // "MY TONES"
    for (auto* t : tabs)
    {
        if (t->tabId == "t3k-trending") s.removeFromTop (12 + 22);   // TONE3000
        if (t->tabId == "genre-" + T3k::genres()[0]) s.removeFromTop (8 + 18);   // "GENRES"
        if (t->tabId == "t3k-fav") s.removeFromTop (8 + 18);   // "YOUR TONE3000"
        t->setBounds (s.removeFromTop (28));
    }
    powered.setBounds (footer.getX(), footer.getY(), 180, footer.getHeight());

    // the middle: its title, the controls, the tones
    auto m = middle;
    titleArea = m.removeFromTop (46);
    auto tr = titleArea.withSizeKeepingCentre (titleArea.getWidth(), 28);
    gridBtn.setBounds (tr.removeFromRight (54));
    listBtn.setBounds (tr.removeFromRight (50));
    tr.removeFromRight (10);
    arch.setBounds (tr.removeFromRight (140));
    view.setBounds (m.withTrimmedBottom (8));
    splash = middle.getUnion (detailsArea.reduced (0, 0)).withTrimmedTop (46);

    // footer: Powered by TONE3000 | pages | GET STARTER TONES, MORE ON TONE3000, OPEN FOLDER, CLOSE
    auto f = footer;
    closeBtn.setBounds (f.removeFromRight (90).withSizeKeepingCentre (90, 30));
    f.removeFromRight (8);
    pickerBtn.setBounds (f.removeFromRight (210).withSizeKeepingCentre (210, 30));
    f.removeFromRight (8);
    starterBtn.setBounds (f.removeFromRight (160).withSizeKeepingCentre (160, 30));
    f.removeFromRight (8);
    folderBtn.setBounds (f.withLeft (f.getRight() - 112).withSizeKeepingCentre (112, 30));
    // the pages (TONE3000 lists), between "Powered by" and the buttons
    auto pager = f.withTrimmedLeft (190);
    pager = pager.withSizeKeepingCentre (juce::jmin (pager.getWidth(), 250), pager.getHeight());
    prevBtn.setBounds (pager.removeFromLeft (72).withSizeKeepingCentre (72, 26));
    nextBtn.setBounds (pager.removeFromRight (72).withSizeKeepingCentre (72, 26));
    layoutItems();
}

void ToneBrowserPanel::paintOverChildren (juce::Graphics& g)
{
    // the search's magnifier
    auto sb = searchBox.getBounds().toFloat();
    auto c = juce::Point<float> (sb.getX() + 15, sb.getCentreY() - 1);
    g.setColour (Theme::muted);
    g.drawEllipse (c.x - 5, c.y - 5, 10, 10, 1.6f);
    g.drawLine (c.x + 3.5f, c.y + 3.5f, c.x + 7, c.y + 7, 1.6f);
}

void ToneBrowserPanel::paint (juce::Graphics& g)
{
    g.fillAll (windowBg());
    g.setColour (sideBg()); g.fillRect (sidebar);
    g.setColour (Theme::line);
    g.fillRect (sidebar.getRight() - 1, sidebar.getY(), 1, sidebar.getHeight());
    g.fillRect (0, header.getBottom() + 11, getWidth(), 1);
    g.fillRect (0, footer.getY() - 11, getWidth(), 1);

    g.setColour (Theme::text);
    g.setFont (juce::FontOptions (21.0f, juce::Font::bold));
    g.drawText ("Tones", header.withWidth (90), juce::Justification::centredLeft);

    if (signedIn())
    {
        const auto u = signedInForTesting ? testUser : T3k::Session::get().getUser();
        auto right = header.withTrimmedRight (78).removeFromRight (220);
        auto av = right.removeFromRight (30).withSizeKeepingCentre (30, 30).toFloat();
        if (avatar.isValid())
        {
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path p; p.addEllipse (av); g.reduceClipRegion (p);
            g.setOpacity (1.0f);
            g.drawImage (avatar, av, juce::RectanglePlacement::fillDestination);
        }
        else { g.setColour (hi().withAlpha (0.3f)); g.fillEllipse (av); g.setColour (Theme::text); g.setFont (juce::FontOptions (13.0f, juce::Font::bold)); g.drawText (u.credit().substring (0, 1).toUpperCase(), av, juce::Justification::centred); }
        right.removeFromRight (8);
        g.setColour (Theme::text);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText (u.credit().isNotEmpty() ? u.credit() : juce::String ("Signed in"), right.removeFromTop (right.getHeight() / 2 + 2), juce::Justification::bottomRight, true);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("TONE3000", right, juce::Justification::topRight);
    }
    if (codeShown.isNotEmpty())
    {
        auto c = splash.withHeight (40).translated (0, splash.getHeight() / 2 + 40);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Enter this code on TONE3000:", c.removeFromTop (16), juce::Justification::centred);
        g.setColour (hi());
        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 18.0f, juce::Font::bold));
        g.drawText (codeShown, c, juce::Justification::centred);
    }

    // the places' headings (TONE3000's section starts with their logo)
    auto heading = [&] (juce::Rectangle<int> a, const juce::String& t)
    {
        g.setColour (hi());
        g.setFont (juce::FontOptions (10.5f, juce::Font::bold).withKerningFactor (0.16f));
        g.drawText (t, a, juce::Justification::bottomLeft);
    };
    heading (sidebar.reduced (20, 4).withHeight (20), "MY TONES");
    for (auto* t : tabs)
    {
        if (t->tabId == "t3k-trending") T3kBrand::draw (g, T3kBrand::logo(), t->getBounds().translated (10, -24).withHeight (16).withWidth (104).toFloat());
        if (t->tabId == "genre-" + T3k::genres()[0]) heading (t->getBounds().translated (10, -20).withHeight (18), "GENRES");
        if (t->tabId == "t3k-fav") heading (t->getBounds().translated (10, -20).withHeight (18), "YOUR TONE3000");
    }

    // the middle's title
    {
        auto t = titleArea.withTrimmedRight (titleArea.getWidth() - arch.getX() + titleArea.getX() + (arch.isVisible() ? 10 : -150));
        if (! arch.isVisible()) t = titleArea.withRight (listBtn.getX() - 10);
        g.setColour (Theme::text);
        g.setFont (juce::FontOptions (15.5f, juce::Font::bold));
        const auto title = tabTitle();
        const int tw = juce::jmin (t.getWidth(), juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (15.5f, juce::Font::bold), title) + 4);
        g.drawText (title, t.removeFromLeft (tw), juce::Justification::centredLeft, true);
        t.removeFromLeft (8);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (tabAbout(), t, juce::Justification::centredLeft, true);
    }

    // "Powered by" + the logo, linking to tone3000.com
    {
        auto pr = powered.getBounds();
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (11.5f));
        const int w = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (11.5f), "Powered by") + 6;
        g.drawText ("Powered by", pr.removeFromLeft (w), juce::Justification::centredLeft);
        T3kBrand::draw (g, T3kBrand::logo(), pr.withSizeKeepingCentre (pr.getWidth(), 14).toFloat());
    }

    if (remoteTab() && ! signedIn())
    {
        // the partnership splash before sign-in
        auto c = splash.withSizeKeepingCentre (juce::jmin (520, splash.getWidth()), 300).toFloat();
        g.setColour (card()); g.fillRoundedRectangle (c, 12);
        g.setColour (hi().withAlpha (0.5f)); g.drawRoundedRectangle (c.reduced (0.5f), 12, 1.2f);
        auto in = c.reduced (28, 24);
        {
            // RiffForge  x  [TONE3000 logo]
            auto row = in.removeFromTop (34);
            const juce::FontOptions f (22.0f, juce::Font::bold);
            const juce::String left = juce::String (juce::CharPointer_UTF8 ("RiffForge  \xc3\x97  "));
            const float tw = (float) juce::GlyphArrangement::getStringWidthInt (f, left), lw = 170.0f;
            const float x0 = row.getCentreX() - (tw + lw) / 2;
            g.setColour (Theme::text);
            g.setFont (f);
            g.drawText (left, juce::Rectangle<float> (x0, row.getY(), tw, row.getHeight()), juce::Justification::centredLeft);
            T3kBrand::draw (g, T3kBrand::logo(), juce::Rectangle<float> (x0 + tw, row.getY() + 5, lw, row.getHeight() - 10));
        }
        in.removeFromTop (8);
        g.setColour (Theme::text.withAlpha (0.85f));
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText ("TONE3000 is a free community library of amp captures and cab impulse responses, made by players and creators. "
                          "Sign in with your TONE3000 account to browse tones and download the ones you like straight into RiffForge.",
                          in.removeFromTop (76).toNearestInt(), juce::Justification::centredTop, 4, 0.9f);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText ("No account? You can make one on the sign-in page. Every download keeps its creator's name and licence.",
                          in.removeFromTop (34).toNearestInt(), juce::Justification::centredTop, 2, 0.9f);
        return;
    }
    if (loading || message.isNotEmpty())
    {
        g.setColour (message.isNotEmpty() ? Theme::text.withAlpha (0.85f) : Theme::muted);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (loading ? juce::String ("Loading from TONE3000...") : message, view.getBounds().reduced (30, 50), juce::Justification::centredTop, 8, 0.9f);
    }
    if (prevBtn.isVisible())
    {
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Page " + juce::String (page) + " of " + juce::String (totalPages),
                    juce::Rectangle<int> (prevBtn.getRight(), prevBtn.getY(), nextBtn.getX() - prevBtn.getRight(), prevBtn.getHeight()), juce::Justification::centred);
    }
}

void ToneBrowserPanel::MarkButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto& lf = getLookAndFeel();
    lf.drawButtonBackground (g, *this, findColour (getToggleState() ? buttonOnColourId : buttonColourId), over, down);
    auto r = getLocalBounds().reduced (12, 0);
    auto markArea = r.removeFromLeft (38).toFloat().withSizeKeepingCentre (38, 14);
    T3kBrand::draw (g, T3kBrand::mark(), markArea, true);
    r.removeFromLeft (6);
    // the text, in the look-and-feel's button font, fitted into the space after the mark
    g.setFont (lf.getTextButtonFont (*this, getHeight()));
    g.setColour (findColour (getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId).withMultipliedAlpha (isEnabled() ? 1.0f : 0.5f));
    g.drawFittedText (getButtonText(), r, juce::Justification::centred, 1, 0.8f);
}

// ------------------------------------------------------------------ starter tones
void ToneBrowserPanel::getStarterTones (AppState&, std::function<void (juce::String)> onProgress, std::function<void (int, juce::String)> done)
{
    // what to fetch: a few trending full-rig captures and cab IRs (trending changes, so these are always popular ones)
    struct Job { std::vector<T3k::Tone> todo; int got = 0; juce::String lastErr; std::function<void()> next; };
    auto job = std::make_shared<Job>();
    auto& s = T3k::Session::get();
    onProgress ("FINDING TONES...");
    juce::StringPairArray amps; amps.set ("gear", "amp-cab");
    s.request ("/tones/trending", amps, [job, onProgress, done] (juce::var json, juce::String err)
    {
        if (err.isNotEmpty()) { done (0, err); return; }
        int n = 0;
        for (auto& t : T3k::parsePage (json).tones) if (t.format == "nam" && n < 4) { job->todo.push_back (t); ++n; }
        juce::StringPairArray cabs; cabs.set ("gear", "cab");
        T3k::Session::get().request ("/tones/trending", cabs, [job, onProgress, done] (juce::var json2, juce::String err2)
        {
            int m = 0;
            if (err2.isEmpty()) for (auto& t : T3k::parsePage (json2).tones) if (t.format == "ir" && m < 2) { job->todo.push_back (t); ++m; }
            if (job->todo.empty()) { done (0, err2.isNotEmpty() ? err2 : "TONE3000 didn't list any trending captures right now."); return; }
            const int total = (int) job->todo.size();
            job->next = [job, onProgress, done, total]
            {
                if (job->todo.empty()) { auto d = done; auto got = job->got; auto e = got == 0 ? job->lastErr : juce::String(); job->next = nullptr; d (got, e); return; }
                auto t = job->todo.front(); job->todo.erase (job->todo.begin());
                onProgress ("GETTING " + juce::String (total - (int) job->todo.size()) + " OF " + juce::String (total) + "...");
                T3k::Session::get().download (t, [job] (juce::String id, juce::String e)
                {
                    if (id.isNotEmpty()) ++job->got; else job->lastErr = e;
                    if (job->next) job->next();
                });
            };
            job->next();
        });
    });
}
