// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "StartScreen.h"

StartScreen::StartScreen (const juce::StringArray& recentPaths, juce::Image ic) : list (recentPaths), icon (ic)
{
    newBtn.getProperties().set ("bold", true);
    newBtn.setToggleState (true, juce::dontSendNotification);   // highlighted as the main action
    newBtn.setTooltip ("Start a new song with one empty riff");
    openBtn.setTooltip ("Browse for a .riffforge project, or a RiffWorks song (.rws) or riff (.rwr)");
    newBtn.onClick = [this] { if (onNew) onNew(); };
    openBtn.onClick = [this] { if (onBrowse) onBrowse(); };
    riffWorksBtn.setTooltip ("Coming from RiffWorks? Open one of your songs (.rws) or riffs (.rwr), or turn a whole folder of songs into RiffForge songs");
    riffWorksBtn.onClick = [this] { showRiffWorksMenu(); };
    updateBtn.setWantsKeyboardFocus (false);
    updateBtn.onClick = [this] { if (onUpdateButton) onUpdateButton(); };
    addAndMakeVisible (updateBtn);
    setUpdateState (UpdateState::idle);
    addAndMakeVisible (newBtn);
    addAndMakeVisible (openBtn);
    riffWorksBtn.getProperties().set ("bold", true);
    addAndMakeVisible (riffWorksBtn);
    addAndMakeVisible (list);
    setSize (620, 230 + 48 + list.preferredHeight() + 40);
}

void StartScreen::showRiffWorksMenu()
{
    juce::PopupMenu m;
    menuLook.refresh();   // pick up the current theme's colours
    m.setLookAndFeel (&menuLook);
    m.addSectionHeader ("IMPORT FROM RIFFWORKS");
    m.addItem (1, "A song or riff... (.rws, .rwr)");
    m.addItem (2, "A folder of songs...  (each becomes a RiffForge song)");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&riffWorksBtn).withMinimumWidth (riffWorksBtn.getWidth())
                                               .withStandardItemHeight (38),
                     [sp = juce::Component::SafePointer<StartScreen> (this)] (int r)
    {
        if (sp == nullptr) return;
        if (r == 1 && sp->onRiffWorksSong) sp->onRiffWorksSong();
        if (r == 2 && sp->onRiffWorksFolder) sp->onRiffWorksFolder();
    });
}

void StartScreen::setUpdateState (UpdateState st, const juce::String& version)
{
    updateState = st;
    updateVersion = version;
    const bool avail = st == UpdateState::available;
    updateBtn.getProperties().set ("bold", avail);
    updateBtn.setToggleState (avail, juce::dontSendNotification);   // highlighted like the main action
    updateBtn.setEnabled (st != UpdateState::checking);
    switch (st)
    {
        case UpdateState::idle:      updateBtn.setButtonText ("CHECK FOR UPDATES");
                                     updateBtn.setTooltip ("See if there's a newer version of RiffForge"); break;
        case UpdateState::checking:  updateBtn.setButtonText ("CHECKING FOR UPDATES...");
                                     updateBtn.setTooltip ({}); break;
        case UpdateState::upToDate:  updateBtn.setButtonText ("UP TO DATE");
                                     updateBtn.setTooltip ("You have the latest RiffForge. Click to check again."); break;
        case UpdateState::available: updateBtn.setButtonText ("UPDATE AVAILABLE  " + version);
                                     updateBtn.setTooltip ("RiffForge " + version + " is out. Click to see what's new and update."); break;
        case UpdateState::failed:    updateBtn.setButtonText ("CHECK FOR UPDATES");
                                     updateBtn.setTooltip ("Couldn't reach GitHub just now. Click to try again."); break;
    }
    repaint();
}

void StartScreen::paint (juce::Graphics& g)
{
    g.fillAll (Theme::modern() ? Theme::bg : juce::Colour (0xff23252e));
    const auto hi = Theme::modern() ? Theme::accent : Theme::lcd;
    auto r = getLocalBounds().reduced (28, 22);
    auto head = r.removeFromTop (96);
    if (icon.isValid())
        brandIcon.draw (g, [this] { return icon; }, head.removeFromLeft (96).toFloat());
    head.removeFromLeft (14);
    g.setColour (Theme::text);
    g.setFont (Theme::soft() ? Skin::ui (28.0f, true) : juce::Font (juce::FontOptions (32.0f, juce::Font::bold | juce::Font::italic)));
    g.drawText ("RiffForge", head.removeFromTop (58).withTrimmedTop (14), juce::Justification::bottomLeft);
    g.setColour (hi);
    g.setFont (Skin::caption (12.0f, 0.3f));
    g.drawText (Theme::label ("RIFF RECORDER"), head.removeFromTop (20), juce::Justification::topLeft);

    // under the update button: which version this is
    if (currentVersion.isNotEmpty())
    {
        g.setColour (Theme::muted);
        g.setFont (Skin::font (11.5f));
        juce::String line = "Version " + currentVersion;
        if (updateState == UpdateState::failed) line << "  " << juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) << "  couldn't check";
        g.drawText (line, updateBtn.getBounds().translated (0, updateBtn.getHeight() + 4).withHeight (16), juce::Justification::centred);
    }
    if (updateState == UpdateState::available)
    {   // a small light on the button, like the tab lights
        const auto b = updateBtn.getBounds().toFloat();
        const juce::Point<float> c (b.getRight() - 3, b.getY() + 3);
        g.setColour (Theme::ok.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (14, 14).withCentre (c));
        g.setColour (Theme::ok); g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre (c));
    }

    g.setColour (Theme::muted);
    g.setFont (Skin::caption (11.0f, 0.15f));
    g.drawText (Theme::label ("RECENT PROJECTS"), list.getX(), list.getY() - 24, 300, 18, juce::Justification::centredLeft);
}

void StartScreen::resized()
{
    auto r = getLocalBounds().reduced (28, 22);
    updateBtn.setBounds (r.withHeight (96).removeFromRight (210).withSizeKeepingCentre (210, 32).translated (0, -6));
    r.removeFromTop (96 + 18);
    auto buttons = r.removeFromTop (40);
    newBtn.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2 - 6));
    buttons.removeFromLeft (12);
    openBtn.setBounds (buttons);
    r.removeFromTop (8);
    riffWorksBtn.setBounds (r.removeFromTop (40));
    r.removeFromTop (40);
    list.setBounds (r);
}
