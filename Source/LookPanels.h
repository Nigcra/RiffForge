// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Widgets.h"

// 2.4.4: the windows behind the header's LOOK and GLOW buttons. Both are call-outs: every change shows
// at once behind them, and is remembered when they close.
namespace LookPanels
{
    // A row of buttons where one is chosen (radio)
    struct Choice : juce::Component, juce::SettableTooltipClient
    {
        std::function<void (int)> onPick;
        Choice (const juce::StringArray& names, int selected, int group)
        {
            for (int i = 0; i < names.size(); ++i)
            {
                auto* b = buttons.add (new juce::TextButton (names[i]));
                b->setRadioGroupId (group);
                b->setClickingTogglesState (true);
                b->setToggleState (i == selected, juce::dontSendNotification);
                b->onClick = [this, i] { if (onPick) onPick (i); };
                addAndMakeVisible (b);
            }
        }
        void select (int i) { if (i >= 0 && i < buttons.size()) buttons[i]->setToggleState (true, juce::dontSendNotification); }
        void resized() override
        {
            auto r = getLocalBounds();
            const int gap = 6, w = (r.getWidth() - gap * (buttons.size() - 1)) / juce::jmax (1, buttons.size());
            for (auto* b : buttons) { b->setBounds (r.removeFromLeft (w)); r.removeFromLeft (gap); }
        }
        juce::OwnedArray<juce::TextButton> buttons;
    };

    inline void heading (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text)
    {
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawText (text, r, juce::Justification::centredLeft, true);
    }

    // ------------------------------------------------------------------------------------------- GLOW
    // Stage scenes: the glow's colours, what glows, and how much.
    class GlowPanel : public juce::Component
    {
    public:
        std::function<void()> onChange;   // after Theme's glow settings changed (save and repaint)

        GlowPanel()
            : scenes ({ "Theme", "Tube Amp", "Neon Club", "Arena", "Midnight" }, (int) Theme::glowScene, 93)
        {
            scenes.onPick = [this] (int i) { Theme::glowScene = (Theme::GlowScene) i; changed(); };
            addAndMakeVisible (scenes);
            const char* zoneNames[] = { "Riff bank", "VU meters", "Input", "Monitor", "Levels" };
            for (int i = 0; i < 5; ++i)
            {
                auto* t = zones.add (new juce::ToggleButton (zoneNames[i]));
                t->setToggleState ((Theme::glowZones & (1 << i)) != 0, juce::dontSendNotification);
                t->onClick = [this, i, t]
                {
                    Theme::glowZones = t->getToggleState() ? (Theme::glowZones | (1 << i)) : (Theme::glowZones & ~(1 << i));
                    changed();
                };
                addAndMakeVisible (t);
            }
            intensity.setSliderStyle (juce::Slider::LinearHorizontal);
            intensity.setRange (1, 10, 1);
            intensity.setValue (Theme::glowLevel, juce::dontSendNotification);
            intensity.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 22);
            intensity.setTooltip ("Glow intensity, 1 (faint) to 10 (brightest)");
            intensity.onValueChange = [this] { Theme::glowLevel = (int) intensity.getValue(); changed(); };
            addAndMakeVisible (intensity);
            setSize (560, 250);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (Theme::panel);
            auto r = getLocalBounds().reduced (16, 10);
            g.setColour (Theme::text);
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.drawText ("GLOW: STAGE SCENES", r.removeFromTop (22), juce::Justification::centredLeft, true);
            heading (g, sceneHead, "SCENE");
            heading (g, zoneHead, "WHAT GLOWS");
            heading (g, levelHead, "INTENSITY");
            // each scene's colour, under its button
            for (int i = 1; i < scenes.buttons.size(); ++i)
                if (auto c = Theme::sceneColours ((Theme::GlowScene) i))
                {
                    auto b = scenes.buttons[i]->getBounds().translated (scenes.getX(), scenes.getY());
                    g.setColour (c->first);
                    g.fillRoundedRectangle (b.getCentreX() - 14.0f, (float) b.getBottom() + 3.0f, 28.0f, 4.0f, 2.0f);
                }
        }
        void resized() override
        {
            auto r = getLocalBounds().reduced (16, 10);
            r.removeFromTop (30);
            sceneHead = r.removeFromTop (16);
            scenes.setBounds (r.removeFromTop (34));
            r.removeFromTop (14);
            zoneHead = r.removeFromTop (16);
            auto zr = r.removeFromTop (28);
            const int zw = zr.getWidth() / zones.size();
            for (auto* z : zones) z->setBounds (zr.removeFromLeft (zw));
            r.removeFromTop (12);
            levelHead = r.removeFromTop (16);
            intensity.setBounds (r.removeFromTop (28));
        }
    private:
        void changed() { if (onChange) onChange(); repaint(); }
        Choice scenes;
        juce::OwnedArray<juce::ToggleButton> zones;
        juce::Slider intensity;
        juce::Rectangle<int> sceneHead, zoneHead, levelHead;
    };

    // ------------------------------------------------------------------------------------------- LOOK
    // Theme, panels, corners and the riff bank.
    class LookPanel : public juce::Component
    {
    public:
        std::function<void (Theme::Style)> onTheme;
        std::function<void (Theme::PanelStyle)> onPanels;
        std::function<void()> onChange;   // corners or the riff bank changed (save, lay out, repaint)

        LookPanel()
            : panels ({ "Solid", "Glass", "Frosted" }, (int) Theme::panelStyle, 94),
              slots ({ "6", "8", "12", "18" }, slotIndex(), 95),
              corners ({ "Squared", "Soft", "Rounded", "Pill" }, (int) Theme::corners, 96),
              fill ({ "Stripe", "Outline", "Full fill" }, (int) Theme::riffFill, 97),
              label ({ "Name", "Name + bars", "Name + time" }, (int) Theme::riffLabel, 98),
              scrolling ({ "Dial (smooth scroll)", "Arrows (page by page)" }, Theme::riffArrows ? 1 : 0, 99)
        {
            for (auto s : Theme::allStyles()) theme.addItem (Theme::nameOf (s), (int) s);
            theme.setSelectedId ((int) Theme::style, juce::dontSendNotification);
            theme.onChange = [this] { if (onTheme) onTheme ((Theme::Style) theme.getSelectedId()); refreshEnabled(); };
            addAndMakeVisible (theme);
            panels.onPick = [this] (int i) { if (onPanels) onPanels ((Theme::PanelStyle) i); };
            slots.onPick = [this] (int i) { const int n[] = { 6, 8, 12, 18 }; Theme::riffSlots = n[i]; changed(); };
            corners.onPick = [this] (int i) { Theme::corners = (Theme::Corners) i; changed(); };
            fill.onPick = [this] (int i) { Theme::riffFill = (Theme::RiffFill) i; changed(); };
            label.onPick = [this] (int i) { Theme::riffLabel = (Theme::RiffLabel) i; changed(); };
            scrolling.onPick = [this] (int i) { Theme::riffArrows = i == 1; changed(); };
            for (auto* c : std::initializer_list<juce::Component*> { &panels, &slots, &corners, &fill, &label, &scrolling }) addAndMakeVisible (c);
            refreshEnabled();
            setSize (620, 470);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (Theme::panel);
            auto r = getLocalBounds().reduced (16, 10);
            g.setColour (Theme::text);
            g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
            g.drawText ("LOOK", r.removeFromTop (22), juce::Justification::centredLeft, true);
            for (auto& [box, text] : heads) heading (g, box, text);
        }
        void resized() override
        {
            heads.clear();
            auto r = getLocalBounds().reduced (16, 10);
            r.removeFromTop (30);
            auto row = [&] (const char* text, juce::Component& c, int h = 32)
            {
                heads.push_back ({ r.removeFromTop (16), text });
                c.setBounds (r.removeFromTop (h));
                r.removeFromTop (10);
            };
            row ("THEME", theme, 28);
            row ("PANELS", panels);
            row ("CORNERS (BUTTONS, RIFFS AND PANELS)", corners);
            row ("RIFF SLOTS SHOWN", slots);
            row ("RIFF COLOUR", fill);
            row ("RIFF LABEL", label);
            row ("RIFF SCROLLING", scrolling);
        }
    private:
        static int slotIndex() { return Theme::riffSlots == 6 ? 0 : Theme::riffSlots == 8 ? 1 : Theme::riffSlots == 12 ? 2 : 3; }
        void changed() { if (onChange) onChange(); repaint(); }
        void refreshEnabled()
        {
            panels.setEnabled (Theme::modern());
            panels.setAlpha (Theme::modern() ? 1.0f : 0.5f);
            panels.setTooltip (Theme::modern() ? "Panel style: solid, glass or frosted glass"
                                               : "THE OG THEME is modelled on real hardware, so its panels stay solid. Glass works with every other theme.");
            panels.select ((int) Theme::panelStyle);
        }
        juce::ComboBox theme;
        Choice panels, slots, corners, fill, label, scrolling;
        std::vector<std::pair<juce::Rectangle<int>, juce::String>> heads;
    };
}
