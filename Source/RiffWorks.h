// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <JuceHeader.h>
#include "Project.h"

// =====================================================================================
// RiffWorks songs (.rws), opened as RiffForge songs.
//
// RiffWorks (Sonoma Wire Works, discontinued in 2022) kept a song as a zip archive:
//
//   song.sng                      the song: its name, master volume and timeline (which riff
//                                 plays where, in samples at 44.1 kHz)
//   riffs/<riff>/<riff>.rif       a riff: tempo (BPM x 1000), length in bars, time signature,
//                                 its layers (file, volume, pan, mute, solo) and InstantDrummer's
//                                 settings (drummer, part, intensity)
//   riffs/<riff>/*.psi            a layer's take: 16-bit stereo, no header
//   riffs/<riff>/*.psf            a 32-bit float take, or a "Mix To Riff" bounce
//
// The .sng and .rif files are lines of "key":value.
//
// Everything a song's riffs, layers, mix and timeline need comes across as it was. InstantDrummer
// isn't in the file (only which drummer and part played), so each riff gets drums like this:
//
//   - When the song has a bounce of the whole song (Mix To Riff), the drums are in it. Taking away
//     the guitars (rebuilt from the layers) leaves them, and they're transcribed into the riff's
//     Virtual Drummer part, as it was played.
//   - Otherwise, a RiffForge pattern in the drummer's style, for the part that was used.
//
// Nothing from InstantDrummer's own library is read or kept: only what's in the song file.
// =====================================================================================
namespace RiffWorks
{
    bool isSongFile (const juce::File&);   // .rws songs, and .rwr riffs (exported one at a time)

    struct Import
    {
        Project project;
        int riffs = 0, layers = 0, blocks = 0;
        int drumsFromBounce = 0;           // riffs whose drums were transcribed from the song's bounce
        int drumsMatched = 0;              // riffs given a RiffForge pattern in the drummer's style
        juce::StringArray notes;           // what didn't come across exactly, for the person to know
        // Everything the import read and decided, for a bug report (settings and file names only,
        // no audio). Saved with saveLog when asked.
        juce::StringArray log;
        juce::String summary() const;      // "4 riffs, 9 layers, 13 song blocks. Drums ..."
    };

    // progress (any thread): 0..1, with what it's doing. Slow songs: a few seconds (the drums).
    std::optional<Import> importSong (const juce::File&, juce::String& error,
                                      std::function<void (float, const juce::String&)> progress = {});
    std::optional<Import> importSong (juce::InputStream&, const juce::String& fileName, juce::String& error,
                                      std::function<void (float, const juce::String&)> progress = {});

    // The import log as a text file on the Desktop (or Documents): "RiffForge import log - <song>.txt".
    // Returns the file, or none if it couldn't be written.
    juce::File saveLog (const Import&, const juce::File& songFile, const juce::String& appVersion);
    void setLogFolderForTesting (const juce::File&);

    // ---- the pieces (for tests)
    // "key":value lines (values unquoted).
    std::map<juce::String, juce::String> readKeys (const juce::String& text);
    // The RiffForge pattern closest to an InstantDrummer drummer and part ("rf:metal"), in a
    // riff of beatsPerBar beats.
    juce::String matchPattern (const juce::String& drummer, const juce::String& part, int beatsPerBar);
    // "Guitar_Rhythm.png" -> "Rhythm Guitar"
    juce::String layerName (const juce::String& icon);
}
