// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Recovery.h"
#include "Folders.h"

namespace Recovery
{
namespace
{
    juce::File& testFolder() { static juce::File f; return f; }
    juce::File& chosenFolder() { static juce::File f; return f; }
    std::atomic<int> generation { 0 };   // bumped by clear(): a save that started before it is dropped
    juce::CriticalSection lock;          // one save or clear at a time
    juce::File copyFile() { return folder().getChildFile ("Unsaved work.riffforge"); }
    juce::File infoFile() { return folder().getChildFile ("Unsaved work.json"); }
}

juce::File folder()
{
    if (testFolder() != juce::File()) return testFolder();
    const auto c = chosenFolder();
    if (c != juce::File() && c.isDirectory()) return c.getChildFile ("RiffForge Recovery");
    return Folders::defaultRecovery();
}

void setChosenFolder (const juce::File& f) { const juce::ScopedLock sl (lock); chosenFolder() = f; }
void setFolderForTesting (const juce::File& f) { testFolder() = f; }

std::optional<Info> pending()
{
    auto copy = copyFile();
    auto info = infoFile();
    // (a copy left in the default folder from before a folder was chosen, or while it was missing)
    if (! copy.existsAsFile() && testFolder() == juce::File() && folder() != Folders::defaultRecovery())
    {
        copy = Folders::defaultRecovery().getChildFile (copy.getFileName());
        info = Folders::defaultRecovery().getChildFile (info.getFileName());
    }
    if (! copy.existsAsFile()) return std::nullopt;
    Info i;
    i.copy = copy;
    i.savedAt = copy.getLastModificationTime();
    const auto v = juce::JSON::parse (info);
    i.name = v.getProperty ("name", "Untitled Song").toString();
    if (const auto o = v.getProperty ("original", "").toString(); o.isNotEmpty() && juce::File::isAbsolutePath (o)) i.original = juce::File (o);
    return i;
}

bool save (const Project& p, const juce::File& original, juce::String& error)
{
    const int gen = generation.load();
    if (! folder().createDirectory()) { error = "Can't create " + folder().getFullPathName(); return false; }
    // written next to it first, so a crash while saving leaves the last good copy
    const auto tmp = folder().getChildFile ("Unsaved work (saving).riffforge");
    if (! saveProjectFile (p, tmp, error)) { tmp.deleteFile(); return false; }
    const juce::ScopedLock sl (lock);
    if (gen != generation.load()) { tmp.deleteFile(); return false; }   // saved or let go meanwhile
    auto* o = new juce::DynamicObject();
    o->setProperty ("name", p.name);
    o->setProperty ("original", original.getFullPathName());
    o->setProperty ("savedAt", juce::Time::getCurrentTime().toISO8601 (true));
    infoFile().replaceWithText (juce::JSON::toString (juce::var (o)));
    if (! tmp.moveFileTo (copyFile())) { error = "Can't write " + copyFile().getFullPathName(); tmp.deleteFile(); return false; }
    return true;
}

void clear()
{
    const juce::ScopedLock sl (lock);
    ++generation;
    copyFile().deleteFile();
    infoFile().deleteFile();
    if (testFolder() == juce::File())
        for (auto* n : { "Unsaved work.riffforge", "Unsaved work.json" }) Folders::defaultRecovery().getChildFile (n).deleteFile();
}
}
