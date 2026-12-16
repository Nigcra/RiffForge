// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "RecentList.h"

RecentList::RecentList (const juce::StringArray& recentPaths, int maxEntries)
{
    for (auto& p : recentPaths)
        if (juce::File::isAbsolutePath (p) && entries.size() < maxEntries)
            entries.add ({ juce::File (p), juce::File (p).existsAsFile() });

    promptRemove.getProperties().set ("bold", true);
    promptRemove.onClick = [this] { if (asking >= 0) removeEntry (asking); };
    promptKeep.onClick = [this] { asking = -1; layoutPrompt(); repaint(); };
    addChildComponent (promptRemove);
    addChildComponent (promptKeep);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);
}

int RecentList::numMissing() const
{
    int n = 0;
    for (auto& e : entries) if (! e.exists) ++n;
    return n;
}

int RecentList::clearMissing()
{
    int n = 0;
    for (int i = entries.size(); --i >= 0;)
        if (! entries[i].file.existsAsFile())
        {
            const auto f = entries[i].file;
            entries.remove (i);
            ++n;
            if (onRemove) onRemove (f);
        }
    if (n > 0)
    {
        asking = hover = -1; hoverPart = Part::none;
        selected = juce::jmin (selected, entries.size() - 1);
        layoutPrompt();
        if (onChanged) onChanged();
        repaint();
    }
    return n;
}

void RecentList::recheckFiles()
{
    bool changed = false;
    for (auto& e : entries)
    {
        const bool now = e.file.existsAsFile();
        changed |= now != e.exists;
        e.exists = now;
    }
    if (changed) { if (onChanged) onChanged(); repaint(); }
}

std::pair<int, RecentList::Part> RecentList::hitTestRow (juce::Point<int> p) const
{
    for (int i = 0; i < entries.size(); ++i)
        if (rowBounds (i).contains (p))
        {
            if (i == asking) return { i, Part::none };
            if (removeBounds (i).contains (p)) return { i, Part::remove };
            if (entries[i].exists && folderBounds (i).contains (p)) return { i, Part::folder };
            return { i, Part::row };
        }
    return { -1, Part::none };
}

void RecentList::removeEntry (int i)
{
    if (i < 0 || i >= entries.size()) return;
    const auto f = entries[i].file;
    entries.remove (i);
    asking = hover = -1; hoverPart = Part::none;
    if (selected >= entries.size()) selected = entries.size() - 1;
    layoutPrompt();
    if (onRemove) onRemove (f);
    if (onChanged) onChanged();
    repaint();
}

void RecentList::askAbout (int i)
{
    asking = i;
    layoutPrompt();
    repaint();
}

void RecentList::activate (int i)
{
    if (i < 0 || i >= entries.size() || i == asking) return;
    auto& entry = entries.getReference (i);
    const bool was = entry.exists;
    entry.exists = entry.file.existsAsFile();
    if (was != entry.exists && onChanged) onChanged();
    if (! entry.exists) { askAbout (i); return; }      // stay open and offer to remove it
    if (onOpen) onOpen (entry.file);
}

void RecentList::layoutPrompt()
{
    const bool show = asking >= 0 && asking < entries.size();
    promptRemove.setVisible (show);
    promptKeep.setVisible (show);
    if (! show) return;
    auto r = rowBounds (asking).reduced (8, 7);
    promptKeep.setBounds (r.removeFromRight (64));
    r.removeFromRight (6);
    promptRemove.setBounds (r.removeFromRight (148));
}

static void drawFolderIcon (juce::Graphics& g, juce::Rectangle<float> box)
{
    auto r = box.withSizeKeepingCentre (14.0f, 11.0f);
    juce::Path p;
    p.startNewSubPath (r.getX(), r.getBottom());
    p.lineTo (r.getX(), r.getY());
    p.lineTo (r.getX() + 5.0f, r.getY());
    p.lineTo (r.getX() + 6.5f, r.getY() + 2.0f);
    p.lineTo (r.getRight(), r.getY() + 2.0f);
    p.lineTo (r.getRight(), r.getBottom());
    p.closeSubPath();
    g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
}

void RecentList::paint (juce::Graphics& g)
{
    const auto hi = Theme::modern() ? Theme::accent : Theme::lcd;
    if (entries.isEmpty())
    {
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (14.0f));
        g.drawText ("No recent projects yet - your saved songs will show up here.", getLocalBounds().withHeight (rowHeight), juce::Justification::centredLeft);
        return;
    }
    const bool keys = hasKeyboardFocus (false);
    for (int i = 0; i < entries.size(); ++i)
    {
        const auto& e = entries[i];
        auto row = rowBounds (i).toFloat();
        const bool isAsking = i == asking, isHover = i == hover && ! isAsking, isSel = i == selected && keys && ! isAsking;
        g.setColour (isAsking ? Theme::rec.withAlpha (0.12f) : (isHover || isSel) ? Theme::panel2.brighter (0.08f) : Theme::panel);
        g.fillRoundedRectangle (row, 8);
        g.setColour (isAsking ? Theme::rec : (isHover || isSel) ? hi : Theme::line);
        g.drawRoundedRectangle (row.reduced (0.5f), 8, isSel ? 2.0f : 1.0f);

        auto tr = row.reduced (14, 4).toNearestInt();
        tr.removeFromRight (34 + 32);   // folder + remove buttons
        if (isAsking)
        {
            g.setColour (Theme::text);
            g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
            g.drawText ("\"" + e.file.getFileNameWithoutExtension() + "\" wasn't found.", tr.removeFromTop (tr.getHeight() / 2 + 2), juce::Justification::bottomLeft, true);
            g.setColour (Theme::muted);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText ("It may have been moved, renamed or deleted.", tr, juce::Justification::topLeft, true);
            continue;
        }
        auto when = tr.removeFromRight (110);
        g.setColour (e.exists ? Theme::text : Theme::muted);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawText (e.file.getFileNameWithoutExtension(), tr.removeFromTop (tr.getHeight() / 2 + 2), juce::Justification::bottomLeft, true);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (e.file.getParentDirectory().getFullPathName(), tr, juce::Justification::topLeft, true);
        if (e.exists)
            g.drawText (e.file.getLastModificationTime().formatted ("%b %d, %Y"), when, juce::Justification::centredRight);
        else
        {
            g.setColour (Theme::rec);
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawText ("File not found", when, juce::Justification::centredRight);
        }
        const bool showButtons = isHover || isSel;
        // show in folder
        if (e.exists)
        {
            auto fb = folderBounds (i).toFloat();
            const bool over = i == hover && hoverPart == Part::folder;
            if (over) { g.setColour (hi.withAlpha (0.18f)); g.fillEllipse (fb); }
            g.setColour (over ? hi : Theme::muted.withAlpha (showButtons ? 1.0f : 0.55f));
            drawFolderIcon (g, fb);
        }
        // remove (x)
        auto x = removeBounds (i).toFloat();
        const bool overX = i == hover && hoverPart == Part::remove;
        if (overX) { g.setColour (Theme::rec.withAlpha (0.18f)); g.fillEllipse (x); }
        g.setColour (overX ? Theme::rec : Theme::muted.withAlpha (showButtons ? 1.0f : 0.55f));
        const auto c = x.getCentre(); const float k = 4.5f;
        g.drawLine (c.x - k, c.y - k, c.x + k, c.y + k, 1.8f);
        g.drawLine (c.x - k, c.y + k, c.x + k, c.y - k, 1.8f);
    }
}

void RecentList::mouseMove (const juce::MouseEvent& e)
{
    const auto [h, part] = hitTestRow (e.getPosition());
    if (h != hover || part != hoverPart)
    {
        hover = h; hoverPart = part;
        setMouseCursor (part != Part::none ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (part == Part::folder) setTooltip ("Show in folder");
        else if (part == Part::remove) setTooltip ("Remove from this list (the file stays where it is)");
        else setTooltip ({});
        repaint();
    }
}

void RecentList::mouseExit (const juce::MouseEvent&) { hover = -1; hoverPart = Part::none; repaint(); }

void RecentList::mouseUp (const juce::MouseEvent& e)
{
    const auto [i, part] = hitTestRow (e.getPosition());
    if (i < 0 || part == Part::none) return;
    selected = i;
    if (part == Part::remove) { removeEntry (i); return; }
    if (part == Part::folder) { entries[i].file.revealToUser(); return; }
    activate (i);
}

bool RecentList::keyPressed (const juce::KeyPress& k)
{
    if (entries.isEmpty()) return false;
    if (asking >= 0)
    {
        if (k == juce::KeyPress::returnKey) { removeEntry (asking); return true; }
        if (k == juce::KeyPress::escapeKey) { asking = -1; layoutPrompt(); repaint(); return true; }
    }
    if (k == juce::KeyPress::downKey) { selected = juce::jmin (entries.size() - 1, selected + 1); repaint(); return true; }
    if (k == juce::KeyPress::upKey)   { selected = juce::jmax (0, selected < 0 ? 0 : selected - 1); repaint(); return true; }
    if (k == juce::KeyPress::homeKey) { selected = 0; repaint(); return true; }
    if (k == juce::KeyPress::endKey)  { selected = entries.size() - 1; repaint(); return true; }
    if (k == juce::KeyPress::returnKey && selected >= 0) { activate (selected); return true; }
    if ((k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey) && selected >= 0) { removeEntry (selected); return true; }
    return false;
}

// ============================================================ Recent Projects window
RecentsScreen::RecentsScreen (const juce::StringArray& recentPaths) : list (recentPaths)
{
    list.onChanged = [this] { updateButtons(); repaint(); };
    clearBtn.setTooltip ("Remove every song that wasn't found from this list (nothing is deleted)");
    browseBtn.setTooltip ("Browse for a .riffforge project, or a RiffWorks song (.rws) or riff (.rwr)");
    clearBtn.onClick = [this] { list.clearMissing(); };
    browseBtn.onClick = [this] { if (onBrowse) onBrowse(); };
    closeBtn.onClick = [this] { if (onClose) onClose(); };
    for (auto* b : { &clearBtn, &browseBtn, &closeBtn }) { b->setWantsKeyboardFocus (false); addAndMakeVisible (b); }
    addAndMakeVisible (list);
    updateButtons();
    setSize (620, 22 + 52 + list.preferredHeight() + 18 + 36 + 22);
}

void RecentsScreen::updateButtons()
{
    const int missing = list.numMissing();
    clearBtn.setEnabled (missing > 0);
    clearBtn.setButtonText (missing > 0 ? "CLEAR MISSING (" + juce::String (missing) + ")" : juce::String ("CLEAR MISSING"));
}

void RecentsScreen::focusList()
{
    // once the window is on screen (a moment after it opens), the list takes the keys
    juce::Timer::callAfterDelay (120, [sp = juce::Component::SafePointer<RecentsScreen> (this)]
    {
        if (sp != nullptr && sp->list.isShowing()) sp->list.grabKeyboardFocus();
    });
}

bool RecentsScreen::keyPressed (const juce::KeyPress& k)
{
    if (list.keyPressed (k)) return true;   // (if the keys arrive here instead of at the list)
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    return false;
}

void RecentsScreen::paint (juce::Graphics& g)
{
    g.fillAll (Theme::modern() ? Theme::bg : juce::Colour (0xff23252e));
    auto r = getLocalBounds().reduced (28, 22).removeFromTop (44);
    g.setColour (Theme::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("Recent Projects", r.removeFromTop (26), juce::Justification::centredLeft);
    g.setColour (Theme::muted);
    g.setFont (juce::FontOptions (11.5f));
    const int n = list.numListed();
    g.drawText (n == 0 ? juce::String ("Songs you save show up here.")
                       : juce::String (n) + (n == 1 ? " song" : " songs") + "  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7"))
                         + "  arrow keys and Enter to open, Delete to remove",
                r, juce::Justification::centredLeft);
}

void RecentsScreen::resized()
{
    auto r = getLocalBounds().reduced (28, 22);
    r.removeFromTop (52);
    auto bottom = r.removeFromBottom (36);
    r.removeFromBottom (18);
    list.setBounds (r);
    closeBtn.setBounds (bottom.removeFromRight (96));
    bottom.removeFromRight (10);
    browseBtn.setBounds (bottom.removeFromRight (150));
    clearBtn.setBounds (bottom.removeFromLeft (190));
}
