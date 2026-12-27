// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Language.h"

namespace
{
    juce::File settingsDir;
    juce::Array<juce::File> testFolders;
    bool testing = false;
    juce::String activeCode = "en";

    juce::String codeOf (const juce::File& f)
    {
        return f.getFileNameWithoutExtension().fromFirstOccurrenceOf ("riffforge_", false, true).toLowerCase().replaceCharacter ('_', '-');
    }

    juce::String nameIn (const juce::File& f)
    {
        juce::StringArray lines;
        f.readLines (lines);
        for (auto& l : lines)
            if (l.trim().startsWithIgnoreCase ("language:")) return l.fromFirstOccurrenceOf (":", false, false).trim();
        return codeOf (f);
    }
}

juce::Array<juce::File> Language::folders()
{
    if (testing) return testFolders;
    juce::Array<juce::File> out;
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
   #if JUCE_MAC
    out.add (exe.getParentDirectory().getParentDirectory().getChildFile ("Resources").getChildFile ("Languages"));
   #else
    out.add (exe.getParentDirectory().getChildFile ("Languages"));
   #endif
    if (settingsDir != juce::File()) out.add (settingsDir.getChildFile ("Languages"));
    return out;
}

void Language::setSettingsFolder (const juce::File& f) { settingsDir = f; }
void Language::setFoldersForTesting (const juce::Array<juce::File>& f) { testFolders = f; testing = true; }

std::vector<Language::Info> Language::available()
{
    std::vector<Info> out { { "en", "English", {} } };
    for (auto& dir : folders())
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "riffforge_*.txt"))
        {
            const auto code = codeOf (f);
            if (code.isEmpty() || code == "en") continue;
            auto it = std::find_if (out.begin(), out.end(), [&] (auto& i) { return i.code == code; });
            if (it != out.end()) it->file = f;   // (yours, in the settings folder, wins over the one that came with RiffForge)
            else out.push_back ({ code, nameIn (f), f });
        }
    std::sort (out.begin() + 1, out.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
    return out;
}

juce::String Language::chosen (juce::PropertiesFile& s) { return s.getValue ("language", "auto"); }
void Language::choose (juce::PropertiesFile& s, const juce::String& c) { s.setValue ("language", c.isEmpty() ? juce::String ("auto") : c); }

juce::String Language::systemCode()
{
    // "de", or "pt-br" when the region matters (a file for pt-br is used before one for pt)
    const auto lang = juce::SystemStats::getUserLanguage().toLowerCase(), region = juce::SystemStats::getUserRegion().toLowerCase();
    return region.isNotEmpty() ? lang + "-" + region : lang;
}

juce::String Language::apply (const juce::String& choice)
{
    const auto langs = available();
    auto find = [&] (const juce::String& code) -> const Info*
    {
        for (auto& i : langs) if (i.code == code) return &i;
        return nullptr;
    };
    const Info* pick = nullptr;
    if (choice.isEmpty() || choice == "auto")
    {
        const auto sys = systemCode();
        pick = find (sys);
        if (pick == nullptr) pick = find (sys.upToFirstOccurrenceOf ("-", false, false));
    }
    else pick = find (choice.toLowerCase());
    if (pick == nullptr || pick->file == juce::File())
    {
        juce::LocalisedStrings::setCurrentMappings (nullptr);
        activeCode = "en";
        return activeCode;
    }
    juce::LocalisedStrings::setCurrentMappings (new juce::LocalisedStrings (pick->file, true));
    activeCode = pick->code;
    return activeCode;
}

juce::String Language::active() { return activeCode; }
