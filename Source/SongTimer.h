// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "AppState.h"

// 2.4.6 (Song lane, mockup B): the header box. A digital timer (nine looks: LCD, red LED, blue VFD, nixie
// tubes, bars and beats, big count-down, and in the theme's colours: flip clock, tape counter, song map), what's playing now and next, and HIDE / SHOW SONG LANE.
// Right-click it (or LOOK > SONG BOX) for the timer's look.
class SongTimer : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Style { lcd, led, vfd, nixie, barsBeats, countdown, flip, tape, songMap, numStyles };   // flip, tape, songMap follow the theme's colours (the first six keep their own)
    static juce::StringArray styleNames();
    explicit SongTimer (AppState&);
    void setTime (double songSeconds);   // < 0: stopped (shows where the song would start)
    void setStyle (int);
    int style() const { return look; }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::TextButton hideBtn { TRANS ("HIDE SONG LANE") };
    std::function<void()> onHideToggle;
    std::function<void (int)> onStyleChosen;
    void setLaneShown (bool shown) { hideBtn.setButtonText (shown ? "HIDE SONG LANE" : "SHOW SONG LANE"); }
    // seven-segment digits (and : . - and a space), as in the LCD, LED and VFD looks
    static void drawSegments (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, juce::Colour on, juce::Colour off, float glow);
private:
    void drawDisplay (juce::Graphics&, juce::Rectangle<float>, const SongPosition&);
    AppState& st;
    int look = lcd;
    double sec = -1;
    bool showLeft = true;   // count-down: time left (or played)
    juce::Rectangle<float> displayArea;
};
