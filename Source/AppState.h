// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Engine.h"
#include "FootSwitch.h"
#include "Widgets.h"

enum RefreshFlags
{
    R_RIFFS = 1, R_SONG = 2, R_EDITOR = 4, R_AMP = 8, R_DRUMS = 16, R_SETUP = 32,
    R_TRANSPORT = 64, R_PLUGINS = 128, R_ALL = 0xffff
};

// Shared state + actions that every panel can reach.
struct AppState
{
    AppState (AudioEngine& e, juce::ApplicationProperties& p) : engine (e), props (p) {}

    AudioEngine& engine;
    juce::ApplicationProperties& props;
    Project project;
    juce::String selRiff;
    int armed = -1;                // the layer that records next; -1 when none is armed
    PlayMode mode = PlayMode::loop;
    bool dirty = false;
    juce::File file;

    // Punch-in: drag across the riff tape to record only these beats of a riff (the rest of the take stays)
    struct Punch
    {
        juce::String riffId;
        double fromBeat = 0, toBeat = 0;
        bool activeFor (const juce::String& id) const { return id == riffId && toBeat > fromBeat; }
    } punch;

    FootSwitch* footSwitch = nullptr;   // MIDI pedals (owned by MainComponent)
    float meterIn = 0, meterOut = 0;    // the latest input and output peaks (MainComponent's meters; AMP FORGE shows them too)

    // Layer clipboard (holds a take id; takes are immutable, so slots can share one)
    juce::String layerClipboard, layerClipboardLabel;

    // wired up by MainComponent
    std::function<void()> onDirty;
    std::function<void (int)> refresh;
    std::function<void (const juce::String&, const juce::String&, std::function<void()>)> toast;
    std::function<void (const juce::String&)> selectRiff;
    std::function<void (int)> playSong;
    std::function<void (const juce::String&)> showTab;
    std::function<void (const juce::File&, int)> importAudio;   // an audio file or REX loop into a layer of the selected riff (-1: the first empty one)
    std::function<void (int)> openComp;   // COMP TAKES for a layer of the selected riff (the lane's COMP, C, the loop toast)

    // Call after editing the project. playback=false for edits that don't affect audio (names etc.)
    int changeCount = 0;   // counts changes (the background copy for crash recovery saves when it moves)
    void changed (int flags, bool playback = true)
    {
        dirty = true;
        ++changeCount;
        if (playback) engine.projectChanged();
        if (onDirty) onDirty();
        if (refresh && flags) refresh (flags);
    }

    Riff& riff()
    {
        if (auto* r = project.findRiff (selRiff)) return *r;
        selRiff = project.riffs.front().id;
        return project.riffs.front();
    }

    juce::Colour riffColour (const juce::String& id) const
    {
        for (size_t i = 0; i < project.riffs.size(); ++i)
            if (project.riffs[i].id == id) return Theme::trackColour ((int) (i % 6));
        return Theme::muted;
    }

    void say (const juce::String& m) { if (toast) toast (m, {}, {}); }

    // ---- Undo for tone edits (AMP RACK and AMP FORGE, 2.4.3)
    // After changing the selected riff's rack, call toneChanged ("Gain", say): the tone as it was before
    // goes on the undo list. A run of the same edit (turning one knob) is one step. toneSeen() notes the
    // tone as it is now, when it changed some other way (a preset, a riff switch), so the next edit's
    // "before" is right.
    struct ToneStep { juce::String riffId, what; RackSettings rack; juce::uint32 at = 0; };
    std::vector<ToneStep> toneUndo, toneRedo;
    std::map<juce::String, RackSettings> toneShadow;   // riff id -> its tone as last seen
    static constexpr size_t kToneSteps = 100;
    void toneSeen() { toneShadow[riff().id] = riff().rack; }
    void toneChanged (const juce::String& what)
    {
        auto& r = riff();
        auto it = toneShadow.find (r.id);
        const auto now = juce::Time::getMillisecondCounter();
        if (it != toneShadow.end())
        {
            const bool same = ! toneUndo.empty() && toneUndo.back().riffId == r.id && toneUndo.back().what == what && now - toneUndo.back().at < 1500;
            if (same) toneUndo.back().at = now;
            else
            {
                toneUndo.push_back ({ r.id, what, it->second, now });
                if (toneUndo.size() > kToneSteps) toneUndo.erase (toneUndo.begin());
            }
            toneRedo.clear();
        }
        toneShadow[r.id] = r.rack;
    }
    // Takes the last tone edit back (or does it again). Returns what it was ({} when there's none).
    juce::String undoTone (bool redo = false)
    {
        auto& from = redo ? toneRedo : toneUndo;
        auto& to = redo ? toneUndo : toneRedo;
        while (! from.empty())
        {
            auto step = from.back();
            from.pop_back();
            auto* r = project.findRiff (step.riffId);
            if (r == nullptr) continue;   // (that riff's gone)
            to.push_back ({ step.riffId, step.what, r->rack, 0 });
            r->rack = step.rack;
            toneShadow[step.riffId] = step.rack;
            if (selectRiff && step.riffId != selRiff) selectRiff (step.riffId);
            engine.rackChanged();
            changed (R_AMP, false);
            return step.what;
        }
        return {};
    }

    // ---- layers (each riff has its own: these act on the selected riff)
    void addLayer()
    {
        engine.stop();
        const int i = Project::addLayer (riff());
        if (i < 0) { say ("A riff can have up to " + juce::String (kMaxLayers) + " layers"); return; }
        armed = i;
        changed (R_EDITOR | R_RIFFS);
    }

    // Removes a layer from the selected riff (with its recording), with undo.
    void deleteLayer (int index, bool confirmIfRecorded = true)
    {
        auto& r = riff();
        if (index < 0 || index >= r.numLayers()) return;
        const auto name = r.names[(size_t) index];
        if (r.takes[(size_t) index].isNotEmpty() && confirmIfRecorded)
        {
            juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOkCancel (juce::MessageBoxIconType::QuestionIcon, "Delete layer",
                "Delete the layer \"" + name + "\" and its recording in " + r.name + "?", "Delete", "Cancel"),
                [this, index] (int res) { if (res == 1) deleteLayer (index, false); });
            return;
        }
        engine.stop();
        const auto rid = r.id;
        const auto take = r.takes[(size_t) index];
        const auto mix = r.mix[(size_t) index];
        Project::removeLayer (r, index);
        if (armed >= 0) armed = r.numLayers() == 0 ? -1 : juce::jlimit (0, r.numLayers() - 1, armed > index ? armed - 1 : armed);   // -1: nothing armed
        changed (R_EDITOR | R_RIFFS);
        if (toast) toast ("Deleted layer " + name, "Undo", [this, rid, index, name, take, mix]
        {
            auto* rr = project.findRiff (rid);
            if (rr == nullptr || rr->numLayers() >= kMaxLayers) return;
            const int at = juce::jmin (index, rr->numLayers());
            rr->names.insert (rr->names.begin() + at, name);
            rr->takes.insert (rr->takes.begin() + at, take);
            rr->mix.insert (rr->mix.begin() + at, mix);
            changed (R_EDITOR | R_RIFFS);
        });
    }
};

inline juce::String fmtTime (double s) { return juce::String ((int) s / 60) + ":" + juce::String ((int) s % 60).paddedLeft ('0', 2); }
