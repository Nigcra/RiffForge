#pragma once
#include <JuceHeader.h>

// Diagnostic log: a plain text file on the user's Desktop that helps track down device and setup
// problems they report. Off unless the user switches it on in SETTINGS (and stays on across
// restarts until they switch it off). It never records audio, projects, file names or typed text,
// and nothing is sent anywhere.
namespace Diagnostics
{
    bool isOn();
    // Turns logging on or off and remembers the choice. Turning it on writes a header with the
    // system report straight away.
    void setOn (bool on, juce::PropertiesFile* settings);
    // At startup: picks up the saved choice.
    void restore (juce::PropertiesFile* settings);
    juce::File logFile();
    void setFolderForTesting (const juce::File&);

    // Adds a timestamped line (or block). Does nothing while logging is off.
    void log (const juce::String& text);

    // A watchdog for freezes: the window calls uiBeat() from its timer and says what it's busy with
    // (a fixed text, e.g. "drawing the window"). While logging is on, a background thread notes in the
    // log when the window stops answering for a few seconds, what it was doing, and when it answers again.
    void uiBeat();
    void uiDoing (const char* what);
    void startWatchdog();
    void stopWatchdog();

    // What logging collects, for the explanation shown before turning it on.
    juce::String whatItCollects();

    // Reports (also usable when logging is off)
    juce::String systemReport();
    juce::String audioReport (juce::AudioDeviceManager&);
    // What the device boxes on the SETTINGS page show: their text, the selected item, and
    // whether it would be ticked in the drop-down.
    juce::String settingsPageReport (juce::Component& deviceSelector);
}
