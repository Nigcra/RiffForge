// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "AiDrummerBox.h"
#include "Drums.h"
#include "DrumPatterns.h"

static void styleLabel (juce::Label& l, float size, bool bold, juce::Colour c)
{
    l.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
    l.setColour (juce::Label::textColourId, c);
    l.setJustificationType (juce::Justification::topLeft);
    l.setMinimumHorizontalScale (1.0f);
}

using Lib = AiDrummer::Library::Which;

AiDrummerBox::AiDrummerBox (AppState& s) : st (s), seed (juce::Time::currentTimeMillis())
{
    auto* us = st.props.getUserSettings();
    styleLabel (title, 15.0f, true, Theme::text);
    title.setText (TRANS ("AI DRUMMER"), juce::dontSendNotification);
    styleLabel (info, 12.5f, false, Theme::text);
    styleLabel (status, 12.0f, false, Theme::muted);
    for (auto* l : { &listenLabel, &variationLabel, &styleTitle, &lengthLabel, &metalLabel, &lockLabel, &modelsLabel }) styleLabel (*l, 11.0f, true, Theme::muted);
    for (auto* l : { &steady, &wild, &phraseInfo, &humanInfo }) styleLabel (*l, 10.5f, false, Theme::muted);
    listenLabel.setText (TRANS ("LISTEN TO"), juce::dontSendNotification);
    variationLabel.setText (TRANS ("VARIATION"), juce::dontSendNotification);
    styleTitle.setText (TRANS ("STYLE"), juce::dontSendNotification);
    lengthLabel.setText (TRANS ("LENGTH"), juce::dontSendNotification);
    metalLabel.setText (TRANS ("METAL"), juce::dontSendNotification);
    lockLabel.setText (TRANS ("LOCK (TRY ANOTHER KEEPS THESE)"), juce::dontSendNotification);
    modelsLabel.setText (TRANS ("MORE MODELS (OPTIONAL)"), juce::dontSendNotification);
    steady.setText (TRANS ("STEADY"), juce::dontSendNotification);
    wild.setText (TRANS ("ADVENTUROUS"), juce::dontSendNotification);
    wild.setJustificationType (juce::Justification::topRight);

    for (auto* c : { &listen, &style, &length, &metal }) c->getProperties().set ("lcd", true);
    listen.setTooltip (TRANS ("Which recordings the drummer follows. All layers: every note any of them plays."));
    style.addItem (TRANS ("ANY"), 1);
    int id = 2;
    for (auto& g : DrumPatterns::genres()) style.addItem (g.toUpperCase(), id++);
    style.setSelectedId (juce::jmax (1, style.indexOfItemId (1) >= 0 ? 1 : 1), juce::dontSendNotification);
    {
        const auto saved = us->getValue ("aiDrummerStyle");
        for (int i = 0; i < style.getNumItems(); ++i) if (style.getItemText (i).equalsIgnoreCase (saved)) style.setSelectedItemIndex (i, juce::dontSendNotification);
    }
    style.onChange = [this, us] { us->setValue ("aiDrummerStyle", style.getSelectedId() == 1 ? juce::String() : style.getText()); };
    style.setTooltip (TRANS ("Leans toward a genre: of the grooves the model tries, the ones most like RiffForge's own patterns in that style win"));
    length.addItem (TRANS ("2 BARS"), 2);
    length.addItem (TRANS ("4 BARS"), 4);
    length.addItem (TRANS ("WHOLE RIFF"), 64);
    length.setSelectedId (us->getIntValue ("aiDrummerLength", 4), juce::dontSendNotification);
    if (length.getSelectedId() == 0) length.setSelectedId (4, juce::dontSendNotification);
    length.onChange = [this, us] { us->setValue ("aiDrummerLength", length.getSelectedId()); };
    length.setTooltip (TRANS ("How long a part it writes. WHOLE RIFF: up to 64 bars, one long phrase that follows the riff all the way"));
    metal.addItem (TRANS ("OFF"), 1);
    metal.addItem (TRANS ("CHUGS (DOUBLE KICK)"), 2);
    metal.addItem (TRANS ("GALLOP"), 3);
    metal.addItem (TRANS ("BLAST BEAT"), 4);
    metal.setSelectedId (juce::jlimit (1, 4, us->getIntValue ("aiDrummerMetal", 1)), juce::dontSendNotification);
    metal.onChange = [this, us] { us->setValue ("aiDrummerMetal", metal.getSelectedId()); };
    metal.setTooltip (TRANS ("The model never heard metal, so these are played by rule: the kick follows your palm-muted chugs, a gallop (da-ga-da), or a blast beat"));

    variation.setSliderStyle (juce::Slider::LinearHorizontal);
    variation.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    variation.setRange (0.0, 1.0, 0.01);
    variation.setValue (us->getDoubleValue ("aiDrummerVariation", 0.3), juce::dontSendNotification);
    variation.onValueChange = [this, us] { us->setValue ("aiDrummerVariation", variation.getValue()); };
    variation.setTooltip (TRANS ("Steady: a solid groove that sits on the riff. Adventurous: busier, more surprising ideas."));

    static const char* lockNames[] = { "KICK", "SNARE", "HATS", "TOMS", "CYMBALS" };
    for (int g = 0; g < Lane::mixCount; ++g)
    {
        lockBtn[g].setButtonText (TRANS (lockNames[g]));
        lockBtn[g].getProperties().set ("led", true);
        lockBtn[g].setClickingTogglesState (true);
        lockBtn[g].setTooltip (TRANS ("Locked: the next part keeps this drum as it is now, and the AI writes the rest around it"));
    }
    feelBtn.setButtonText (TRANS ("FEEL FROM MY PLAYING"));
    feelBtn.getProperties().set ("led", true);
    feelBtn.setClickingTogglesState (true);
    feelBtn.setToggleState (us->getBoolValue ("aiDrummerFeel", true), juce::dontSendNotification);
    feelBtn.onClick = [this, us] { us->setValue ("aiDrummerFeel", feelBtn.getToggleState()); };
    feelBtn.setTooltip (TRANS ("Sets the part's swing from how you played, and keeps the drummer's push and pull (each hit a touch early or late, softer or harder)"));

    downloadBtn.setButtonText (TRANS ("DOWNLOAD") + " (" + juce::String (AiDrummer::Library::downloadMB) + " MB)");
    downloadBtn.onClick = [this] { download (Lib::drumify2); };
    writeBtn.setTooltip (TRANS ("Listens to this riff and writes a drum part for it. Each press writes a new one; Undo brings back the last."));
    writeBtn.onClick = [this] { write(); };
    ideasBtn.setButtonText (TRANS ("3 IDEAS"));
    ideasBtn.setTooltip (TRANS ("Writes three different parts for this riff. Pick one with its number; play to hear it"));
    ideasBtn.onClick = [this] { writeIdeas(); };
    songBtn.setButtonText (TRANS ("WHOLE SONG"));
    songBtn.setTooltip (TRANS ("Writes every riff in the song in one go: calmer verses, a bigger chorus on the ride, the same drummer throughout, and fills where the song moves on"));
    songBtn.onClick = [this] { writeSong(); };
    for (int i = 0; i < 3; ++i)
    {
        ideaBtn[i].setButtonText (TRANS ("IDEA") + " " + juce::String (i + 1));
        ideaBtn[i].setClickingTogglesState (false);
        ideaBtn[i].onClick = [this, i] { pickIdea (i); };
    }
    playBtn.setTooltip (TRANS ("Plays this riff with its drums (again to stop)"));
    playBtn.onClick = [this]
    {
        if (st.engine.isPlaying()) st.engine.stop();
        else st.engine.play (PlayMode::loop, st.selRiff);
        update();
    };
    phraseInfo.setText (TRANS ("4-BAR PHRASES: parts of 3 bars or more written as longer phrases"), juce::dontSendNotification);
    humanInfo.setText (TRANS ("AI HUMANIZE: plays any pattern like a person (loudness and timing)"), juce::dontSendNotification);
    phraseBtn.onClick = [this] { download (Lib::drumify4); };
    humanBtn.onClick = [this] { if (AiDrummer::Library::isInstalled (Lib::humanizer)) humanize(); else download (Lib::humanizer); };
    humanBtn.setTooltip (TRANS ("The riff's part as a drummer would play it: GrooVAE Humanize sets each hit's loudness and feel. Undo takes it back"));

    credit.setButtonText (TRANS ("Models: Drumify and Humanize (GrooVAE) by Google Magenta, Apache-2.0"));
    credit.setURL (juce::URL ("https://magenta.tensorflow.org/groovae"));
    credit.setFont (juce::FontOptions (10.5f), false, juce::Justification::centredLeft);
    credit.setColour (juce::HyperlinkButton::textColourId, Theme::muted);

    for (auto* c : std::initializer_list<juce::Component*> { &title, &info, &status, &listenLabel, &variationLabel, &steady, &wild, &styleTitle, &lengthLabel,
                                                             &metalLabel, &lockLabel, &modelsLabel, &phraseInfo, &humanInfo, &downloadBtn, &writeBtn, &ideasBtn,
                                                             &songBtn, &playBtn, &phraseBtn, &humanBtn, &feelBtn, &listen, &style, &length, &metal, &variation, &credit })
        addAndMakeVisible (c);
    for (auto& b : ideaBtn) addAndMakeVisible (b);
    for (auto& b : lockBtn) addAndMakeVisible (b);
    fillLayers();
    update();
    setSize (560, 500);
}

AiDrummerBox::~AiDrummerBox() { alive->store (false); }

void AiDrummerBox::fillLayers()
{
    listen.clear (juce::dontSendNotification);
    listen.addItem (TRANS ("ALL LAYERS"), 1);
    const auto& r = st.riff();
    int recorded = 0;
    for (int i = 0; i < r.numLayers(); ++i)
        if (r.takes[(size_t) i].isNotEmpty())
        {
            listen.addItem (juce::String (i + 1) + "  " + r.names[(size_t) i].toUpperCase(), i + 2);
            ++recorded;
        }
    listen.setSelectedId (1, juce::dontSendNotification);
    listen.setEnabled (recorded > 1);
}

void AiDrummerBox::update()
{
    using namespace AiDrummer;
    const bool installed = Library::isInstalled(), downloading = Library::isDownloading();
    downloadBtn.setVisible (! installed);
    downloadBtn.setEnabled (! downloading);
    for (auto* c : std::initializer_list<juce::Component*> { &listen, &listenLabel, &variation, &variationLabel, &steady, &wild, &writeBtn, &ideasBtn, &songBtn,
                                                             &style, &styleTitle, &length, &lengthLabel, &metal, &metalLabel, &lockLabel, &feelBtn, &playBtn,
                                                             &modelsLabel, &phraseInfo, &humanInfo, &phraseBtn, &humanBtn })
        c->setVisible (installed);
    for (auto& b : lockBtn) b.setVisible (installed);
    const bool haveIdeas = installed && ! ideaParts.empty() && ideaRiff == st.riff().id;
    for (int i = 0; i < 3; ++i)
    {
        ideaBtn[i].setVisible (haveIdeas && i < (int) ideaParts.size());
        ideaBtn[i].setToggleState (i == picked, juce::dontSendNotification);
        ideaBtn[i].setColour (juce::TextButton::buttonOnColourId, Theme::accent);
    }
    const bool canWrite = ! busy && st.riff().numTakes() > 0;
    writeBtn.setEnabled (canWrite);
    ideasBtn.setEnabled (canWrite);
    songBtn.setEnabled (! busy && ! st.project.song.empty());
    writeBtn.setButtonText (busy ? TRANS ("LISTENING...") : wroteOnce ? TRANS ("TRY ANOTHER") : TRANS ("WRITE DRUMS"));
    playBtn.setButtonText (st.engine.isPlaying() ? TRANS ("STOP") : TRANS ("PLAY"));
    const bool phrase = Library::isInstalled (Lib::drumify4), human = Library::isInstalled (Lib::humanizer);
    phraseBtn.setButtonText (phrase ? TRANS ("INSTALLED") : Library::isDownloading (Lib::drumify4) ? TRANS ("DOWNLOADING...") : TRANS ("DOWNLOAD") + " (16 MB)");
    phraseBtn.setEnabled (! phrase && ! Library::isDownloading (Lib::drumify4));
    humanBtn.setButtonText (human ? TRANS ("HUMANIZE THIS PART") : Library::isDownloading (Lib::humanizer) ? TRANS ("DOWNLOADING...") : TRANS ("DOWNLOAD") + " (16 MB)");
    humanBtn.setEnabled (! busy && ! Library::isDownloading (Lib::humanizer));
    if (installed)
        info.setText (st.riff().numTakes() == 0
                          ? TRANS ("Record a layer in this riff first. The drummer listens to what you played and writes a part that follows it.")
                          : TRANS ("Listens to this riff and writes a drum part that follows its rhythm. Edit it afterwards like any pattern."),
                      juce::dontSendNotification);
    else
        info.setText (TRANS ("Play a riff and the AI Drummer writes a drum part that follows it, right on your computer. "
                             "It needs a one-time download of its model") + " (" + juce::String (Library::downloadMB) + " MB).",
                      juce::dontSendNotification);
    resized();
}

void AiDrummerBox::download (int which)
{
    status.setText (TRANS ("Downloading..."), juce::dontSendNotification);
    AiDrummer::Library::download ([this, a = alive] (juce::String error)
    {
        if (! a->load()) return;
        status.setText (error.isEmpty() ? TRANS ("Installed. Ready when you are.") : error, juce::dontSendNotification);
        update();
    }, which);
    update();
}

AiDrummerBox::Job AiDrummerBox::jobFor (const Riff& r, int layer) const
{
    Job j;
    j.riffId = r.id;
    j.beats = r.beatsPerBar;
    j.bars = r.bars;
    j.spb = r.beatUnit == 8 ? 2 : r.beatUnit == 16 ? 1 : 4;   // (16th notes in any meter)
    if (r.beatUnit != 4) j.groups = r.groups();
    j.stepSeconds = 60.0 / juce::jmax (1.0, r.beatBpm()) / j.spb;
    j.old = r.drums;
    for (int i = 0; i < (int) r.takes.size(); ++i)
    {
        if ((layer >= 0 && i != layer) || r.takes[(size_t) i].isEmpty()) continue;
        auto t = st.project.takes.find (r.takes[(size_t) i]);
        if (t != st.project.takes.end() && t->second.audio) j.audio.push_back ({ t->second.audio, t->second.sampleRate });
    }
    return j;
}

AiDrummer::Options AiDrummerBox::options() const
{
    AiDrummer::Options o;
    o.variation = (float) variation.getValue();
    o.maxBars = juce::jmax (1, length.getSelectedId());
    o.style = style.getSelectedId() > 1 ? DrumPatterns::genres()[style.getSelectedId() - 2] : juce::String();
    o.metal = (AiDrummer::Options::Metal) juce::jlimit (0, 3, metal.getSelectedId() - 1);
    o.feel = feelBtn.getToggleState();
    return o;
}

void AiDrummerBox::apply (Riff& riff, const DrumPart& part)
{
    const auto old = riff.drums;
    auto d = part;
    d.enabled = old.enabled;       // the player's own settings stay
    d.intensity = old.intensity;
    d.humanize = old.humanize;
    d.songFills = old.songFills;
    if (! feelBtn.getToggleState()) { d.swing = old.swing; d.unit = old.unit; }
    d.wholeRiff = length.getSelectedId() == 64 && d.bars == riff.bars && riff.bars > 4;
    std::array<bool, Lane::count> locked {};
    bool anyLocked = false;
    for (int l = 0; l < Lane::count; ++l) { locked[(size_t) l] = lockBtn[Lane::mixGroup (l)].getToggleState(); anyLocked |= locked[(size_t) l]; }
    if (anyLocked) AiDrummer::keepLocked (d, old, locked);
    riff.drums = d;
}

void AiDrummerBox::write()
{
    if (busy) return;
    juce::String error;
    auto model = AiDrummer::Library::model (error);
    if (! model) { status.setText (error, juce::dontSendNotification); update(); return; }
    juce::String e2;
    auto phrase = AiDrummer::Library::isInstalled (Lib::drumify4) ? AiDrummer::Library::model (e2, Lib::drumify4) : nullptr;
    auto job = jobFor (st.riff(), listen.getSelectedId() - 2);   // -1 = all
    auto o = options();
    o.seed = ++seed;
    busy = true;
    status.setText ({}, juce::dontSendNotification);
    update();

    juce::Thread::launch ([this, a = alive, model, phrase, job, o]
    {
        auto oo = o;
        oo.stepsPerBeat = job.spb; oo.grouping = job.groups; oo.phraseModel = phrase.get();
        const int steps = job.beats * job.spb * juce::jmin (job.bars, juce::jlimit (1, 64, oo.maxBars));
        std::vector<AiDrummer::Rhythm> heard;
        for (auto& [buf, sr] : job.audio) heard.push_back (AiDrummer::detect (*buf, sr, job.stepSeconds, steps));
        const auto rhythm = AiDrummer::combine (heard);
        juce::String err;
        auto part = AiDrummer::generate (*model, rhythm, job.beats, job.bars, oo, err);
        const int notes = rhythm.numNotes();
        juce::MessageManager::callAsync ([this, a, part, err, notes, riffId = job.riffId]
        {
            if (! a->load()) return;
            busy = false;
            auto* riff = st.project.findRiff (riffId);
            if (! part || riff == nullptr) { status.setText (part ? TRANS ("That riff is gone.") : err, juce::dontSendNotification); update(); return; }
            apply (*riff, *part);
            wroteOnce = true;
            ideaParts.clear(); picked = -1;
            st.history.name ("AI Drummer part for " + riff->name);
            st.changed (R_DRUMS | R_EDITOR);
            st.sayWithUndo ("The AI Drummer wrote a " + juce::String (riff->drums.bars) + "-bar part for " + riff->name);
            status.setText (TRANS ("Heard") + " " + juce::String (notes) + " " + TRANS ("notes. Wrote a") + " " + juce::String (riff->drums.bars) + "-" + TRANS ("bar part; press again for another idea."),
                            juce::dontSendNotification);
            update();
            if (onWritten) onWritten();
        });
    });
}

void AiDrummerBox::writeIdeas()
{
    if (busy) return;
    juce::String error;
    auto model = AiDrummer::Library::model (error);
    if (! model) { status.setText (error, juce::dontSendNotification); update(); return; }
    juce::String e2;
    auto phrase = AiDrummer::Library::isInstalled (Lib::drumify4) ? AiDrummer::Library::model (e2, Lib::drumify4) : nullptr;
    auto job = jobFor (st.riff(), listen.getSelectedId() - 2);
    auto o = options();
    o.seed = ++seed;
    busy = true;
    status.setText (TRANS ("Writing three ideas..."), juce::dontSendNotification);
    update();
    juce::Thread::launch ([this, a = alive, model, phrase, job, o]
    {
        auto oo = o;
        oo.stepsPerBeat = job.spb; oo.grouping = job.groups; oo.phraseModel = phrase.get();
        const int steps = job.beats * job.spb * juce::jmin (job.bars, juce::jlimit (1, 64, oo.maxBars));
        std::vector<AiDrummer::Rhythm> heard;
        for (auto& [buf, sr] : job.audio) heard.push_back (AiDrummer::detect (*buf, sr, job.stepSeconds, steps));
        juce::String err;
        auto parts = AiDrummer::ideas (*model, AiDrummer::combine (heard), job.beats, job.bars, oo, 3, err);
        juce::MessageManager::callAsync ([this, a, parts, err, riffId = job.riffId]
        {
            if (! a->load()) return;
            busy = false;
            if (parts.empty() || st.project.findRiff (riffId) == nullptr) { status.setText (parts.empty() ? err : TRANS ("That riff is gone."), juce::dontSendNotification); update(); return; }
            ideaParts = parts; ideaRiff = riffId; picked = -1;
            pickIdea (0);
            status.setText (TRANS ("Three ideas. Pick one with its number and press PLAY to hear it; the one you leave on stays."), juce::dontSendNotification);
            update();
        });
    });
}

void AiDrummerBox::pickIdea (int i)
{
    auto* riff = st.project.findRiff (ideaRiff);
    if (riff == nullptr || i < 0 || i >= (int) ideaParts.size()) return;
    apply (*riff, ideaParts[(size_t) i]);
    picked = i;
    wroteOnce = true;
    st.history.name ("AI Drummer idea " + juce::String (i + 1) + " for " + riff->name);
    st.changed (R_DRUMS | R_EDITOR);
    update();
    if (onWritten) onWritten();
}

void AiDrummerBox::writeSong()
{
    if (busy) return;
    juce::String error;
    auto model = AiDrummer::Library::model (error);
    if (! model) { status.setText (error, juce::dontSendNotification); update(); return; }
    juce::String e2;
    auto phrase = AiDrummer::Library::isInstalled (Lib::drumify4) ? AiDrummer::Library::model (e2, Lib::drumify4) : nullptr;
    // every riff in the song once, in song order, with the song part it's in (else its own name)
    std::vector<Job> jobs;
    for (auto& b : st.project.song)
    {
        if (std::any_of (jobs.begin(), jobs.end(), [&] (const Job& j) { return j.riffId == b.riffId; })) continue;
        const auto* r = st.project.findRiff (b.riffId);
        if (r == nullptr) continue;
        auto j = jobFor (*r, -1);
        const auto* part = st.project.findPart (b.part);
        j.section = part != nullptr ? part->name : r->name;
        jobs.push_back (std::move (j));
    }
    auto o = options();
    o.seed = ++seed;
    busy = true;
    status.setText (TRANS ("Writing the whole song..."), juce::dontSendNotification);
    update();
    juce::Thread::launch ([this, a = alive, model, phrase, jobs, o]
    {
        std::vector<std::pair<juce::String, DrumPart>> out;
        int skipped = 0;
        juce::String err;
        for (size_t n = 0; n < jobs.size(); ++n)
        {
            const auto& job = jobs[n];
            if (job.audio.empty()) { ++skipped; continue; }
            auto oo = o;
            oo.seed = o.seed;   // (the same drummer: one seed for the song, each riff's own rhythm)
            oo.stepsPerBeat = job.spb; oo.grouping = job.groups; oo.phraseModel = phrase.get();
            const int steps = job.beats * job.spb * juce::jmin (job.bars, juce::jlimit (1, 64, oo.maxBars));
            std::vector<AiDrummer::Rhythm> heard;
            for (auto& [buf, sr] : job.audio) heard.push_back (AiDrummer::detect (*buf, sr, job.stepSeconds, steps));
            auto part = AiDrummer::generate (*model, AiDrummer::combine (heard), job.beats, job.bars, oo, err);
            if (! part) { ++skipped; continue; }
            AiDrummer::applySection (*part, AiDrummer::sectionFor (job.section));
            out.push_back ({ job.riffId, *part });
        }
        juce::MessageManager::callAsync ([this, a, out, skipped]
        {
            if (! a->load()) return;
            busy = false;
            int done = 0;
            for (auto& [id, part] : out)
                if (auto* riff = st.project.findRiff (id))
                {
                    const float intensity = part.intensity;
                    apply (*riff, part);
                    riff->drums.intensity = intensity;   // (the song part's: calmer verses, a bigger chorus)
                    riff->drums.songFills = true;
                    riff->drums.crashOnStart = part.crashOnStart;
                    riff->drums.enabled = true;
                    ++done;
                }
            if (done == 0) { status.setText (TRANS ("No riff in the song has a recording to listen to yet."), juce::dontSendNotification); update(); return; }
            wroteOnce = true;
            st.history.name ("AI Drummer parts for the whole song");
            st.changed (R_DRUMS | R_EDITOR);
            st.sayWithUndo ("The AI Drummer wrote " + juce::String (done) + " riffs of the song");
            status.setText (TRANS ("Wrote") + " " + juce::String (done) + " " + TRANS ("riffs") + (skipped > 0 ? " (" + juce::String (skipped) + " " + TRANS ("without a recording left as they were") + ")" : juce::String()) + ".",
                            juce::dontSendNotification);
            update();
            if (onWritten) onWritten();
        });
    });
}

void AiDrummerBox::humanize()
{
    juce::String error;
    auto model = AiDrummer::Library::model (error, Lib::humanizer);
    if (! model) { status.setText (error, juce::dontSendNotification); update(); return; }
    auto& riff = st.riff();
    auto d = riff.drums;
    const int n = AiDrummer::humanizePart (*model, d, error);
    if (n == 0) { status.setText (error, juce::dontSendNotification); update(); return; }
    riff.drums = d;
    st.history.name ("AI Humanize for " + riff.name);
    st.changed (R_DRUMS | R_EDITOR);
    st.sayWithUndo ("AI Humanize played " + juce::String (n) + " hits of " + riff.name + " like a drummer");
    status.setText (TRANS ("Humanized") + " " + juce::String (n) + " " + TRANS ("hits. Undo takes it back."), juce::dontSendNotification);
    update();
    if (onWritten) onWritten();
}

void AiDrummerBox::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    if (AiDrummer::Library::isInstalled())
    {
        g.setColour (Theme::muted.withAlpha (0.25f));
        g.drawHorizontalLine (modelsLabel.getY() - 6, 14.0f, (float) getWidth() - 14.0f);
    }
}

void AiDrummerBox::resized()
{
    auto r = getLocalBounds().reduced (14, 12);
    title.setBounds (r.removeFromTop (22));
    r.removeFromTop (4);
    info.setBounds (r.removeFromTop (34));
    r.removeFromTop (6);
    credit.setBounds (r.removeFromBottom (16));
    if (downloadBtn.isVisible())
    {
        downloadBtn.setBounds (r.removeFromTop (28).withWidth (170));
        r.removeFromTop (10);
        status.setBounds (r);
        return;
    }
    const int gap = 14, colW = (r.getWidth() - gap) / 2;
    auto pair = [&] (juce::Label& la, juce::Component& a, juce::Label& lb, juce::Component& b)
    {
        auto row = r.removeFromTop (16);
        la.setBounds (row.removeFromLeft (colW)); row.removeFromLeft (gap); lb.setBounds (row);
        row = r.removeFromTop (24);
        a.setBounds (row.removeFromLeft (colW)); row.removeFromLeft (gap); b.setBounds (row);
        r.removeFromTop (8);
    };
    pair (listenLabel, listen, styleTitle, style);
    pair (lengthLabel, length, metalLabel, metal);
    {
        auto row = r.removeFromTop (16);
        variationLabel.setBounds (row.removeFromLeft (colW));
        row = r.removeFromTop (24);
        auto left = row.removeFromLeft (colW); row.removeFromLeft (gap);
        variation.setBounds (left);
        feelBtn.setBounds (row.withWidth (210));
        row = r.removeFromTop (14);
        auto ends = row.removeFromLeft (colW);
        steady.setBounds (ends.removeFromLeft (ends.getWidth() / 2));
        wild.setBounds (ends);
        r.removeFromTop (8);
    }
    {
        lockLabel.setBounds (r.removeFromTop (16));
        auto row = r.removeFromTop (24);
        for (auto& b : lockBtn) { b.setBounds (row.removeFromLeft (100)); row.removeFromLeft (6); }
        r.removeFromTop (12);
    }
    {
        auto row = r.removeFromTop (28);
        writeBtn.setBounds (row.removeFromLeft (140)); row.removeFromLeft (8);
        ideasBtn.setBounds (row.removeFromLeft (100)); row.removeFromLeft (8);
        songBtn.setBounds (row.removeFromLeft (120)); row.removeFromLeft (8);
        playBtn.setBounds (row.removeFromRight (80));
        r.removeFromTop (6);
        row = r.removeFromTop (24);
        for (auto& b : ideaBtn) { b.setBounds (row.removeFromLeft (80)); row.removeFromLeft (6); }
        r.removeFromTop (6);
    }
    status.setBounds (r.removeFromTop (32));
    r.removeFromTop (10);
    modelsLabel.setBounds (r.removeFromTop (16));
    {
        auto row = r.removeFromTop (24);
        phraseBtn.setBounds (row.removeFromRight (170)); row.removeFromRight (8);
        phraseInfo.setBounds (row.withTrimmedTop (5));
        r.removeFromTop (6);
        row = r.removeFromTop (24);
        humanBtn.setBounds (row.removeFromRight (170)); row.removeFromRight (8);
        humanInfo.setBounds (row.withTrimmedTop (5));
    }
}
