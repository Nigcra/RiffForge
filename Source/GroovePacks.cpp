// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "GroovePacks.h"
#include "DrumPatterns.h"
#include "Http.h"
#include "Updater.h"
#include "Widgets.h"

namespace GroovePacks
{
juce::String catalogueUrl()
{
    const auto over = juce::SystemStats::getEnvironmentVariable ("RIFFFORGE_GROOVE_CATALOGUE", {});
    return over.isNotEmpty() ? over : juce::String ("https://raw.githubusercontent.com/WebDevHero2010/RiffForge/grooves/catalog.json");
}

std::vector<Pack> parseCatalogue (const juce::var& v)
{
    std::vector<Pack> out;
    if (auto* a = v["packs"].getArray())
        for (auto& x : *a)
        {
            Pack p;
            p.id = x["id"].toString(); p.name = x["name"].toString(); p.description = x["description"].toString();
            p.credit = x["credit"].toString(); p.licence = x["licence"].toString(); p.licenceUrl = x["licenceUrl"].toString();
            p.homepage = x["homepage"].toString(); p.url = x["url"].toString(); p.sha256 = x["sha256"].toString().toLowerCase();
            p.minApp = x["minApp"].toString();
            p.patterns = (int) x.getProperty ("patterns", 0); p.version = juce::jmax (1, (int) x.getProperty ("version", 1));
            p.bytes = (juce::int64) x.getProperty ("bytes", 0);
            // only what RiffForge can share: a name, a file over https, its checksum and a licence
            if (p.id.isEmpty() || p.name.isEmpty() || ! p.url.startsWith ("https://") || p.sha256.length() != 64 || p.licence.isEmpty()) continue;
            out.push_back (p);
        }
    return out;
}

bool supported (const Pack& p, const juce::String& appVersion)
{
    return p.minApp.isEmpty() || Update::compareVersions (appVersion, p.minApp) >= 0;
}

bool install (const Pack& p, const juce::MemoryBlock& data, juce::String& error)
{
    if (juce::SHA256 (data).toHexString().toLowerCase() != p.sha256)
    {
        error = "The download didn't match the pack (it may have been cut short). Try again.";
        return false;
    }
    DrumPatterns::InstalledPack info;
    info.id = p.id; info.name = p.name; info.credit = p.credit; info.licence = p.licence; info.version = p.version;
    return DrumPatterns::get().installPack (info, data.toString(), error);
}

namespace
{
    juce::ThreadPool& pool() { static juce::ThreadPool p (1); return p; }
}

void fetchCatalogue (std::function<void (std::vector<Pack>, juce::String)> done)
{
    pool().addJob ([done]
    {
        const auto r = Http::send ("GET", catalogueUrl(), {}, {}, 20, 1024 * 1024);
        std::vector<Pack> packs;
        juce::String err;
        if (r.status != 200) err = r.error.isNotEmpty() ? r.error : "The list of packs isn't available right now (" + juce::String (r.status) + ").";
        else packs = parseCatalogue (r.json());
        juce::MessageManager::callAsync ([done, packs, err] { done (packs, err); });
    });
}

void download (const Pack& p, std::function<void (bool, juce::String)> done)
{
    pool().addJob ([p, done]
    {
        const auto r = Http::send ("GET", p.url, {}, {}, 60, 32 * 1024 * 1024);
        juce::MessageManager::callAsync ([p, done, r]
        {
            if (r.status != 200) { done (false, r.error.isNotEmpty() ? r.error : "Couldn't download it (" + juce::String (r.status) + ")."); return; }
            juce::String err;
            const bool ok = install (p, r.body, err);
            done (ok, err);
        });
    });
}
}

// ================================================================ the window
struct GroovePacksPanel::Row : juce::Component
{
    Row (GroovePacksPanel& o, const GroovePacks::Pack& p) : owner (o), pack (p)
    {
        for (auto* b : { &action, &remove }) addAndMakeVisible (b);
        remove.getProperties().set ("ghost", true);
        licence.setButtonText (pack.licence);
        licence.setURL (juce::URL (pack.licenceUrl.isNotEmpty() ? pack.licenceUrl : pack.homepage));
        licence.setFont (juce::FontOptions (12.0f, juce::Font::bold), false, juce::Justification::centredLeft);
        licence.setColour (juce::HyperlinkButton::textColourId, Theme::accent);
        addAndMakeVisible (licence);
        action.onClick = [this] { get(); };
        remove.onClick = [this]
        {
            if (DrumPatterns::get().removePack (pack.id)) status = "Removed. Riffs that play its patterns keep them.";
            update();
        };
        update();
    }
    std::optional<DrumPatterns::InstalledPack> installed() const
    {
        for (auto& i : DrumPatterns::get().installedPacks()) if (i.id == pack.id) return i;
        return std::nullopt;
    }
    void update()
    {
        const auto have = installed();
        const bool canInstall = GroovePacks::supported (pack, ProjectInfo::versionString);
        action.setEnabled (! busy && canInstall && (! have || have->version < pack.version));
        action.setButtonText (busy ? "GETTING..." : ! canInstall ? "NEEDS " + pack.minApp
                              : have ? (have->version < pack.version ? "UPDATE" : "INSTALLED") : "GET");
        remove.setVisible (have.has_value() && ! busy);
        repaint();
    }
    void get()
    {
        busy = true; status = {}; update();
        juce::Component::SafePointer<Row> safe (this);
        GroovePacks::download (pack, [safe] (bool ok, juce::String err)
        {
            if (safe == nullptr) return;
            safe->busy = false;
            safe->status = ok ? "Installed: find them under SESSION, in " + safe->pack.name + "." : err;
            safe->update();
        });
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().reduced (14, 10);
        g.setColour (Theme::panel2.withAlpha (0.6f));
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2), 8);
        r.removeFromRight (140);
        g.setColour (Theme::text);
        g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
        g.drawText (pack.name, r.removeFromTop (22), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (13.0f));
        g.setColour (Theme::text.withAlpha (0.85f));
        g.drawFittedText (pack.description, r.removeFromTop (36), juce::Justification::topLeft, 2, 1.0f);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (12.0f));
        juce::StringArray bits;
        if (pack.patterns > 0) bits.add (juce::String (pack.patterns) + " patterns");
        if (pack.bytes > 0) bits.add (juce::File::descriptionOfSizeInBytes (pack.bytes));
        bits.add (pack.credit);
        auto meta = r.removeFromTop (18);
        meta.removeFromLeft (licence.getWidth() + 8);
        g.drawText (bits.joinIntoString ("  -  "), meta, juce::Justification::centredLeft, true);
        if (status.isNotEmpty())
        {
            g.setColour (status.startsWith ("Installed") || status.startsWith ("Removed") ? juce::Colour (0xff57e36c) : juce::Colour (0xfff5a623));
            g.drawText (status, r.removeFromTop (18), juce::Justification::centredLeft, true);
        }
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (14, 10);
        auto right = r.removeFromRight (128);
        action.setBounds (right.removeFromTop (30));
        right.removeFromTop (6);
        remove.setBounds (right.removeFromTop (24));
        r.removeFromRight (12);
        const int lw = juce::GlyphArrangement::getStringWidthInt (juce::FontOptions (12.0f, juce::Font::bold), pack.licence) + 6;
        licence.setBounds (r.getX(), r.getY() + 58, lw, 18);
    }
    GroovePacksPanel& owner;
    GroovePacks::Pack pack;
    juce::TextButton action { "GET" }, remove { "REMOVE" };
    juce::HyperlinkButton licence;
    juce::String status;
    bool busy = false;
};

GroovePacksPanel::GroovePacksPanel()
{
    view.setViewedComponent (&list, false);
    view.setScrollBarsShown (true, false);
    addAndMakeVisible (view);
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeBtn);
    setSize (680, 470);
    refresh();
}

GroovePacksPanel::~GroovePacksPanel() { *alive = false; }

void GroovePacksPanel::refresh()
{
    loading = true; message = {};
    std::weak_ptr<bool> weak = alive;
    GroovePacks::fetchCatalogue ([this, weak] (std::vector<GroovePacks::Pack> p, juce::String err)
    {
        if (weak.expired()) return;
        loading = false;
        if (err.isNotEmpty()) message = "Couldn't get the list of packs: " + err + "\n\nCheck your internet connection, then open this window again.";
        else if (p.empty()) message = "There are no packs to get right now.";
        showForTesting (p);
    });
    repaint();
}

void GroovePacksPanel::showForTesting (const std::vector<GroovePacks::Pack>& p)
{
    loading = false;
    packs = p;
    rows.clear();
    for (auto& pk : packs) list.addAndMakeVisible (rows.add (new Row (*this, pk)));
    layoutRows();
    repaint();
}

void GroovePacksPanel::layoutRows()
{
    const int w = view.getWidth() - view.getScrollBarThickness();
    int y = 0;
    for (auto* r : rows) { r->setBounds (0, y, w, 108); y += 114; }
    list.setSize (juce::jmax (1, w), juce::jmax (1, y));
}

void GroovePacksPanel::paint (juce::Graphics& g)
{
    g.fillAll (Theme::modern() ? Theme::bg : juce::Colour (0xff23252e));
    auto r = getLocalBounds().reduced (20, 16);
    g.setColour (Theme::accent);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold).withKerningFactor (0.16f));
    g.drawText ("MORE GROOVES", r.removeFromTop (16), juce::Justification::centredLeft);
    g.setColour (Theme::text);
    g.setFont (juce::FontOptions (13.0f));
    g.drawFittedText ("Free packs of drum patterns to download. Each is under a licence that lets RiffForge share it, and says who made it. "
                      "They appear under SESSION in a menu of their own.", r.removeFromTop (40), juce::Justification::topLeft, 2, 1.0f);
    if (loading || message.isNotEmpty())
    {
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (loading ? juce::String ("Looking for packs...") : message, view.getBounds().reduced (20), juce::Justification::centredTop, 6, 1.0f);
    }
}

void GroovePacksPanel::resized()
{
    auto r = getLocalBounds().reduced (20, 16);
    r.removeFromTop (64);
    closeBtn.setBounds (r.removeFromBottom (30).removeFromRight (100));
    r.removeFromBottom (10);
    view.setBounds (r);
    layoutRows();
}
