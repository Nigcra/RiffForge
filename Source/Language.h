// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>

// 2.4.6: LANGUAGE (groundwork for the 2.5.1 translations). On-screen text goes through TRANS(), and a
// translation is a plain text file in JUCE's format, named riffforge_<code>.txt (riffforge_de.txt):
//
//     language: Deutsch
//     countries: de at ch
//     "NEW" = "NEU"
//     "Drag riffs onto the Song lane" = "Riffs auf die Song-Spur ziehen"
//
// Files are found in the Languages folder next to the program (Resources/Languages on a Mac) and in
// the Languages folder beside RiffForge's settings (for trying out a translation of your own).
// Text that a file doesn't translate stays in English. Languages/template.txt lists every string.
// Letters the interface font doesn't have (accents, Cyrillic, Chinese, Japanese, Korean...) are drawn
// from another installed font that has them (JUCE's font fallback, on for every font RiffForge uses).
namespace Language
{
    struct Info
    {
        juce::String code;   // "en", "de", "pt-br"...
        juce::String name;   // as the language calls itself ("Deutsch")
        juce::File file;     // (none for English)
    };
    // English first, then every translation found, by name
    std::vector<Info> available();
    // the setting: "auto" (the computer's language, if there's a translation for it) or a code
    juce::String chosen (juce::PropertiesFile&);
    void choose (juce::PropertiesFile&, const juce::String& codeOrAuto);
    // Use a language (at start-up: the screens are made with it). Returns the code now in use ("en" when
    // the choice has no translation).
    juce::String apply (const juce::String& codeOrAuto);
    juce::String active();
    // the computer's language as a code ("de", "pt-br"), from the system
    juce::String systemCode();
    // where translation files are looked for (and settingsFolder: where yours go)
    juce::Array<juce::File> folders();
    void setSettingsFolder (const juce::File&);
    // (tests) look in this folder only
    void setFoldersForTesting (const juce::Array<juce::File>&);
}
