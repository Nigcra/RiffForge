// RiffForge - a riff-based guitar recorder
// Copyright (C) 2026 Marcus Elliott
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "SongViews.h"

// ================================================================ 2.4.6: a riff block in your hand
// While a riff block (or a song part) is dragged, a copy of it floats under the mouse, lifted a little and
// shaking slightly. JUCE's own drag image is left empty (see liftedDragImage), so this is the one you see.
namespace
{
struct DragLift : juce::Component, juce::Timer
{
    juce::Image img;
    juce::Point<int> grab;
    double t0 = juce::Time::getMillisecondCounterHiRes();
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (8);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0, 5), 4.0f);
        g.setOpacity (0.92f);
        g.drawImageAt (img, 8, 8);
    }
    void timerCallback() override
    {
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto* top = getParentComponent();
        if (top == nullptr || ! src.isDragging()) { stopTimer(); juce::MessageManager::callAsync ([] { current().reset(); }); return; }
        const auto at = top->getLocalPoint (nullptr, src.getScreenPosition().roundToInt()) - grab - juce::Point<int> (8, 8);
        setTopLeftPosition (at);
        // (a slight shake: about 7 times a second, a degree and a half each way, and a little bigger: lifted)
        const double t = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
        const float a = ! Theme::dragShake ? 0.0f : juce::degreesToRadians (1.5f) * (float) std::sin (t * juce::MathConstants<double>::twoPi * 7.0);
        const auto c = getLocalBounds().getCentre().toFloat();
        setTransform (juce::AffineTransform::rotation (a, c.x + (float) getX(), c.y + (float) getY())
                          .scaled (1.04f, 1.04f, c.x + (float) getX(), c.y + (float) getY()));
    }
    static std::unique_ptr<DragLift>& current() { static std::unique_ptr<DragLift> d; return d; }
};
}

// Starts the floating copy of what's dragged (img, grabbed at grab), and gives the image to pass to
// startDragging: a transparent pixel, so JUCE's own copy doesn't show as well
static juce::ScaledImage liftedDragImage (juce::Component& source, const juce::Image& img, juce::Point<int> grab)
{
    auto* top = source.getTopLevelComponent();
    auto& d = DragLift::current();
    d = std::make_unique<DragLift>();
    d->img = img; d->grab = grab;
    d->setInterceptsMouseClicks (false, false);
    d->setSize (img.getWidth() + 16, img.getHeight() + 16);
    if (top != nullptr) top->addAndMakeVisible (*d);
    d->setAlwaysOnTop (true);
    d->timerCallback();
    d->startTimerHz (60);
    return juce::ScaledImage (juce::Image (juce::Image::ARGB, 1, 1, true));
}

// ================================================================ RoundButton
void RoundButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat();
    const float d = juce::jmin (b.getWidth(), b.getHeight()) - 2;
    auto c = b.withSizeKeepingCentre (d, d);
    bool on = getToggleState();
    if (Theme::modern())
    {
        auto sq = c.reduced (d * 0.08f);
        const bool outlineOnly = on && icon == stop;   // "stopped" is a resting state: keep it quiet
        const auto onCol = icon == stop ? Theme::accent : icon == record ? Theme::rec : Theme::soft() ? Theme::accent : Theme::ok;
        auto fill = (on && ! outlineOnly) ? onCol : (over ? Theme::hover : Theme::panel2);
        if (down) fill = fill.brighter (0.1f);
        if (Theme::soft()) Skin::control (g, sq, fill, on && ! outlineOnly ? fill : Theme::line, on ? (outlineOnly ? Theme::accent : fill.darker (0.4f)) : Theme::line2, 6.0f);
        else
        {
            g.setColour (fill); g.fillRoundedRectangle (sq, 8);
            g.setColour (on ? onCol : Theme::line2); g.drawRoundedRectangle (sq, 8, outlineOnly ? 1.5f : 1.0f);
        }
        if (outlineOnly) on = false;
        const auto ct = sq.getCentre(); const float z = sq.getWidth() * 0.2f;
        juce::Path q;
        switch (icon)
        {
            case play:    q.addTriangle (ct.x - z * 0.8f, ct.y - z, ct.x - z * 0.8f, ct.y + z, ct.x + z * 1.1f, ct.y); break;
            case pause:   q.addRectangle (ct.x - z * 0.8f, ct.y - z, z * 0.6f, z * 2); q.addRectangle (ct.x + z * 0.2f, ct.y - z, z * 0.6f, z * 2); break;
            case stop:    q.addRoundedRectangle (ct.x - z * 0.85f, ct.y - z * 0.85f, z * 1.7f, z * 1.7f, 2); break;
            case record:  q.addEllipse (ct.x - z, ct.y - z, z * 2, z * 2); break;
            case rewind:  q.addTriangle (ct.x, ct.y - z * 0.8f, ct.x, ct.y + z * 0.8f, ct.x - z * 1.1f, ct.y); q.addTriangle (ct.x + z * 1.1f, ct.y - z * 0.8f, ct.x + z * 1.1f, ct.y + z * 0.8f, ct.x, ct.y); break;
            case forward: q.addTriangle (ct.x, ct.y - z * 0.8f, ct.x, ct.y + z * 0.8f, ct.x + z * 1.1f, ct.y); q.addTriangle (ct.x - z * 1.1f, ct.y - z * 0.8f, ct.x - z * 1.1f, ct.y + z * 0.8f, ct.x, ct.y); break;
        }
        g.setColour (icon == record ? (on ? juce::Colours::white : Theme::rec) : (on ? Theme::textOn (onCol) : Theme::text));
        g.fillPath (q);
        return;
    }
    // glow ring
    if (on)
    {
        g.setColour (ringColour.withAlpha (0.35f)); g.fillEllipse (c.expanded (1));
        g.setColour (ringColour); g.drawEllipse (c.reduced (1), 3.0f);
    }
    else
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (c.translated (0, 2));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5854), c.getX(), c.getY(), juce::Colour (0xff1c1b19), c.getRight(), c.getBottom(), false));
        g.fillEllipse (c);
    }
    auto face = c.reduced (d * 0.09f);
    g.setGradientFill (juce::ColourGradient (down ? juce::Colour (0xffb7b4ad) : juce::Colour (0xfff4f2ec), face.getX(), face.getY(),
                                             down ? juce::Colour (0xffe9e6df) : juce::Colour (0xff97938b), face.getRight(), face.getBottom(), false));
    g.fillEllipse (face);
    g.setColour (juce::Colour (0xff4b4842)); g.drawEllipse (face, 1.0f);
    auto inner = face.reduced (face.getWidth() * 0.12f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc9c6bf), inner.getX(), inner.getBottom(), juce::Colour (0xfff7f5f0), inner.getX(), inner.getY(), false));
    g.fillEllipse (inner);
    if (over) { g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillEllipse (inner); }
    const auto ctr = inner.getCentre();
    const float s = inner.getWidth() * 0.22f;
    juce::Path p;
    switch (icon)
    {
        case play:    p.addTriangle (ctr.x - s * 0.8f, ctr.y - s, ctr.x - s * 0.8f, ctr.y + s, ctr.x + s * 1.1f, ctr.y); break;
        case pause:   p.addRectangle (ctr.x - s * 0.8f, ctr.y - s, s * 0.6f, s * 2); p.addRectangle (ctr.x + s * 0.2f, ctr.y - s, s * 0.6f, s * 2); break;
        case stop:    p.addRectangle (ctr.x - s * 0.85f, ctr.y - s * 0.85f, s * 1.7f, s * 1.7f); break;
        case record:  p.addEllipse (ctr.x - s * 1.05f, ctr.y - s * 1.05f, s * 2.1f, s * 2.1f); break;
        case rewind:  p.addTriangle (ctr.x, ctr.y - s * 0.8f, ctr.x, ctr.y + s * 0.8f, ctr.x - s * 1.1f, ctr.y);
                      p.addTriangle (ctr.x + s * 1.1f, ctr.y - s * 0.8f, ctr.x + s * 1.1f, ctr.y + s * 0.8f, ctr.x, ctr.y);
                      p.addRectangle (ctr.x - s * 1.35f, ctr.y - s * 0.8f, s * 0.25f, s * 1.6f); break;
        case forward: p.addTriangle (ctr.x, ctr.y - s * 0.8f, ctr.x, ctr.y + s * 0.8f, ctr.x + s * 1.1f, ctr.y);
                      p.addTriangle (ctr.x - s * 1.1f, ctr.y - s * 0.8f, ctr.x - s * 1.1f, ctr.y + s * 0.8f, ctr.x, ctr.y);
                      p.addRectangle (ctr.x + s * 1.1f, ctr.y - s * 0.8f, s * 0.25f, s * 1.6f); break;
    }
    g.setColour (icon == record ? (on ? Theme::rec.brighter (0.2f) : juce::Colour (0xffd0261c)) : juce::Colour (0xff3a3833));
    g.fillPath (p);
}

// ================================================================ SongTimeline
static constexpr float kRulerH = 18.0f;

SongTimeline::SongTimeline (AppState& s) : st (s)
{
    versionBtn.setButtonText (TRANS ("VERSION"));
    versionBtn.onClick = [this] { showVersionMenu(); };
    anim.fn = [this]
    {   // (each frame closes a third of the way: about 150 ms in all)
        slide.resize (st.project.song.size(), 0.0f);
        bool moving = false;
        for (size_t i = 0; i < slide.size(); ++i)
        {
            const float t = slideTarget ((int) i), d = t - slide[i];
            slide[i] = std::abs (d) < 0.4f ? t : slide[i] + d * 0.33f;
            moving = moving || slide[i] != t;
        }
        repaint();
        if (! moving) anim.stopTimer();
    };
    setTooltip ("Drag riffs here to build the song. Drag blocks to reorder, right-click for repeats, double-click to play from there. Click or drag along the time ruler (or drag the marker) to move the playhead anywhere."); }

void SongTimeline::resized()
{
    // (the VERSION button is in the main window, above UNDO)
}

void SongTimeline::askVersionName (const juce::String& title, const juce::String& start, std::function<void (juce::String)> then)
{
    auto* aw = new juce::AlertWindow (title, "A name for this arrangement of the song", juce::MessageBoxIconType::NoIcon, this);
    aw->addTextEditor ("name", start, "Name");
    aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    aw->enterModalState (true, juce::ModalCallbackFunction::create ([aw, then] (int r)
    {
        const auto name = aw->getTextEditorContents ("name").trim().substring (0, 40);
        if (r == 1 && name.isNotEmpty()) then (name);
    }), true);
}

void SongTimeline::showVersionMenu()
{
    auto& p = st.project;
    juce::PopupMenu m;
    m.addSectionHeader (TRANS ("SONG VERSIONS"));
    auto blocksText = [] (const std::vector<SongBlock>& s) { return "  (" + juce::String ((int) s.size()) + (s.size() == 1 ? " block)" : " blocks)"); };
    m.addItem (1000, p.versionName + blocksText (p.song), true, true);
    for (int i = 0; i < (int) p.versions.size(); ++i) m.addItem (1001 + i, p.versions[(size_t) i].name + blocksText (p.versions[(size_t) i].song));
    m.addSeparator();
    m.addItem (1, "New version, a copy of this one...");
    m.addItem (2, "New empty version...");
    m.addItem (3, "Rename this version...");
    m.addItem (4, "Delete this version", ! p.versions.empty());
    auto unique = [this] (juce::String base)
    {
        auto taken = [this] (const juce::String& n)
        {
            if (n.equalsIgnoreCase (st.project.versionName)) return true;
            for (auto& v : st.project.versions) if (n.equalsIgnoreCase (v.name)) return true;
            return false;
        };
        if (! taken (base)) return base;
        for (int k = 2;; ++k) if (! taken (base + " " + juce::String (k))) return base + " " + juce::String (k);
    };
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&versionBtn), [this, unique] (int r)
    {
        auto& p = st.project;
        if (r >= 1001 && p.switchVersion (r - 1001))
        {
            selected = -1;
            st.changed (R_SONG);
            st.sayWithUndo ("Playing the song's " + p.versionName + " version");
        }
        else if (r == 1 || r == 2)
        {
            askVersionName (r == 1 ? "New version" : "New empty version", unique (r == 1 ? p.versionName + " copy" : "Version " + juce::String ((int) p.versions.size() + 2)),
                            [this, unique, empty = r == 2] (juce::String name)
            {
                auto& q = st.project;
                name = unique (name);
                q.versions.insert (q.versions.begin(), SongVersion { q.versionName, q.song });   // the one playing now waits in the list
                q.versionName = name;
                if (empty) q.song.clear();
                selected = -1;
                st.changed (R_SONG);
                st.sayWithUndo ("New version " + name + (empty ? juce::String (": drag riffs here to build it") : juce::String()));
            });
        }
        else if (r == 3)
            askVersionName ("Rename version", p.versionName, [this, unique] (juce::String name)
            {
                if (name == st.project.versionName) return;
                st.project.versionName = name.equalsIgnoreCase (st.project.versionName) ? name : unique (name);
                st.changed (R_SONG);
            });
        else if (r == 4 && ! p.versions.empty())
        {
            const auto gone = p.versionName;
            p.song = p.versions.front().song;
            p.versionName = p.versions.front().name;
            p.versions.erase (p.versions.begin());
            selected = -1;
            st.changed (R_SONG);
            st.sayWithUndo ("Deleted version " + gone + "; playing " + p.versionName);
        }
    });
}

double SongTimeline::secondsAt (float x) const
{
    return juce::jlimit (0.0, st.project.songSeconds(), (x - trackArea().getX()) / pixelsPerSecond());
}

bool SongTimeline::onSeekHandle (juce::Point<float> p) const
{
    if (st.project.song.empty()) return false;
    const auto track = trackArea();
    if (p.y < track.getY()) return true;   // the ruler
    const double at = scrubSec >= 0 ? scrubSec : playSec;
    return at >= 0 && std::abs (p.x - (track.getX() + (float) (at * pixelsPerSecond()))) <= 5.0f;   // the marker's line
}

void SongTimeline::mouseMove (const juce::MouseEvent& e)
{
    if (lane && partsRow().contains (e.position))
    {
        bool edge = false;
        for (auto& r : partRuns()) { const auto rc = runRect (r); edge = edge || std::abs (e.position.x - rc.getX()) < 5 || std::abs (e.position.x - rc.getRight()) < 5; }
        setMouseCursor (edge ? juce::MouseCursor::LeftRightResizeCursor : runAt (e.position) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        return;
    }
    setMouseCursor (onSeekHandle (e.position) ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void SongTimeline::mouseUp (const juce::MouseEvent& e)
{
    if (edgeDrag != EdgeDrag::none)
    {
        edgeDrag = EdgeDrag::none;
        if (! (st.project.song == songBeforeEdge)) { st.project.dropUnusedParts(); st.changed (R_SONG); }
        return;
    }
    pressedRun = -1;
    if (liftFirst >= 0) { liftFirst = -1; liftCount = 0; animate(); }   // (a drag that ended: dropped, or let go elsewhere)
    if (scrubSec < 0) return;
    const double at = secondsAt (e.position.x);
    scrubSec = -1;
    if (onSeek) onSeek (at, true);
    repaint();
}

static constexpr float kPartsH = 20.0f;

juce::Rectangle<float> SongTimeline::trackArea() const
{
    return getLocalBounds().toFloat().reduced (6, 4).withTrimmedTop (kRulerH + 2 + (lane ? kPartsH + 3 : 0.0f));
}

juce::Rectangle<float> SongTimeline::partsRow() const
{
    if (! lane) return {};
    return getLocalBounds().toFloat().reduced (6, 4).withTrimmedTop (kRulerH + 2).withHeight (kPartsH);
}

void SongTimeline::setLaneMode (bool on)
{
    if (on == lane) return;
    lane = on;
    setTooltip (lane ? "THE SONG LANE: drag riffs here to build the song; drag blocks to reorder, right-click for repeats, double-click to play from there. "
                       "SONG PARTS: double-click the row above the riffs to name a part (Intro, Verse...), drag its edges over the riffs it covers, "
                       "drag it to move it with its riffs (hold Alt to copy it), right-click to rename, recolour or delete it"
                     : "Drag riffs here to build the song. Drag blocks to reorder, right-click for repeats, double-click to play from there. Click or drag along the time ruler (or drag the marker) to move the playhead anywhere.");
    repaint();
}

std::vector<SongTimeline::Run> SongTimeline::partRuns() const
{
    std::vector<Run> runs;
    const auto& song = st.project.song;
    for (int i = 0; i < (int) song.size(); ++i)
    {
        const auto& id = song[(size_t) i].part;
        if (id.isEmpty() || st.project.findPart (id) == nullptr) continue;
        if (! runs.empty() && runs.back().part == id && runs.back().first + runs.back().count == i) ++runs.back().count;
        else runs.push_back ({ i, 1, id });
    }
    return runs;
}

juce::Rectangle<float> SongTimeline::runRect (const Run& r) const
{
    const auto rects = blockRects();
    if (r.first < 0 || r.first + r.count > (int) rects.size()) return {};
    const auto row = partsRow();
    return { rects[(size_t) r.first].getX(), row.getY(), rects[(size_t) (r.first + r.count - 1)].getRight() - rects[(size_t) r.first].getX(), row.getHeight() };
}

int SongTimeline::runAt (juce::Point<float> p) const
{
    if (! partsRow().contains (p)) return -1;
    const auto runs = partRuns();
    for (size_t i = 0; i < runs.size(); ++i) if (runRect (runs[i]).expanded (3, 0).contains (p)) return (int) i;
    return -1;
}

int SongTimeline::boundaryNear (float x) const
{
    const auto rects = blockRects();
    int best = 0; float d = 1e9f;
    for (int i = 0; i <= (int) rects.size(); ++i)
    {
        const float bx = i < (int) rects.size() ? rects[(size_t) i].getX() : (rects.empty() ? trackArea().getX() : rects.back().getRight());
        if (std::abs (bx - x) < d) { d = std::abs (bx - x); best = i; }
    }
    return best;
}

void SongTimeline::addPart (int block, const juce::String& name)
{
    auto& p = st.project;
    if (block < 0 || block >= (int) p.song.size() || name.trim().isEmpty()) return;
    // the next colour that isn't used yet (or the one this name had before)
    int colour = -1;
    for (auto& sp : p.songParts) if (sp.name.equalsIgnoreCase (name.trim())) colour = sp.colour;
    if (colour < 0)
    {
        colour = (int) p.songParts.size() % (int) SongPart::colours().size();
        for (int c = 0; c < (int) SongPart::colours().size(); ++c)
            if (std::none_of (p.songParts.begin(), p.songParts.end(), [c] (auto& sp) { return sp.colour == c; })) { colour = c; break; }
    }
    SongPart sp { newId(), name.trim().substring (0, 40), colour };
    p.songParts.push_back (sp);
    p.song[(size_t) block].part = sp.id;
    p.dropUnusedParts();
    st.changed (R_SONG);
}

void SongTimeline::newPartMenu (int block)
{
    juce::PopupMenu m;
    m.addSectionHeader (TRANS ("NEW PART"));
    const auto names = SongPart::usualNames();
    for (int i = 0; i < names.size(); ++i) m.addItem (i + 1, names[i]);
    m.addSeparator();
    m.addItem (100, "Type a name...");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, block, names] (int r)
    {
        if (r >= 1 && r <= names.size()) addPart (block, names[r - 1]);
        else if (r == 100)
            askVersionName ("New song part", "", [this, block] (juce::String n) { addPart (block, n); });
    });
}

void SongTimeline::renamePart (const juce::String& id)
{
    const auto* sp = st.project.findPart (id);
    if (sp == nullptr) return;
    askVersionName ("Rename song part", sp->name, [this, id] (juce::String n)
    {
        for (auto& q : st.project.songParts) if (q.id == id && n.trim().isNotEmpty()) q.name = n.trim().substring (0, 40);
        st.changed (R_SONG);
    });
}

void SongTimeline::movePart (const Run& run, int at, bool copy)
{
    auto& p = st.project;
    auto& song = p.song;
    if (run.first < 0 || run.first + run.count > (int) song.size()) return;
    std::vector<SongBlock> blocks (song.begin() + run.first, song.begin() + run.first + run.count);
    if (copy)
    {   // a copy is a part of its own (a second chorus), with the same name and colour
        if (const auto* sp = p.findPart (run.part))
        {
            SongPart c = *sp; c.id = newId();
            p.songParts.push_back (c);
            for (auto& b : blocks) b.part = c.id;
        }
        song.insert (song.begin() + juce::jlimit (0, (int) song.size(), at), blocks.begin(), blocks.end());
    }
    else
    {
        if (at > run.first && at <= run.first + run.count) return;   // (dropped onto itself)
        song.erase (song.begin() + run.first, song.begin() + run.first + run.count);
        if (at > run.first) at -= run.count;
        song.insert (song.begin() + juce::jlimit (0, (int) song.size(), at), blocks.begin(), blocks.end());
    }
    selected = -1;
    st.changed (R_SONG);
}

void SongTimeline::partMenu (int ri)
{
    const auto runs = partRuns();
    if (ri < 0 || ri >= (int) runs.size()) return;
    const auto run = runs[(size_t) ri];
    const auto* sp = st.project.findPart (run.part);
    if (sp == nullptr) return;
    juce::PopupMenu m, colours;
    for (int c = 0; c < (int) SongPart::colours().size(); ++c)
    {
        static const char* names[] { "Slate", "Green", "Yellow", "Lilac", "Orange", "Pink", "Teal", "Sand" };
        colours.addItem (juce::PopupMenu::Item (names[c]).setID (200 + c).setTicked (c == sp->colour).setColour (SongPart::colours()[(size_t) c]));
    }
    m.addSectionHeader (sp->name.toUpperCase());
    m.addItem (1, "Rename...");
    m.addSubMenu (TRANS ("Colour"), colours);
    m.addItem (2, "Copy part to the end of the song");
    m.addItem (3, "Play from this part");
    m.addSeparator();
    m.addItem (4, "Delete part (keep its riffs)");
    m.addItem (5, "Delete part and its riffs");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, run] (int r)
    {
        auto& p = st.project;
        if (run.first + run.count > (int) p.song.size()) return;
        if (r == 1) renamePart (run.part);
        else if (r >= 200) { for (auto& q : p.songParts) if (q.id == run.part) q.colour = r - 200; st.changed (R_SONG); }
        else if (r == 2) movePart (run, (int) p.song.size(), true);
        else if (r == 3 && st.playSong) st.playSong (run.first);
        else if (r == 4) { for (int i = 0; i < run.count; ++i) p.song[(size_t) (run.first + i)].part.clear(); p.dropUnusedParts(); st.changed (R_SONG); }
        else if (r == 5) { p.song.erase (p.song.begin() + run.first, p.song.begin() + run.first + run.count); p.dropUnusedParts(); selected = -1; st.changed (R_SONG); }
    });
}

double SongTimeline::pixelsPerSecond() const
{
    const double total = st.project.songSeconds();
    // 2.4.6: the Song lane's blocks fill it end to end (a drop past the last block still goes at the end);
    // the song box in the header keeps a little room after the song
    if (lane && total > 0) return (double) trackArea().getWidth() / total;
    return (getWidth() - 14.0) / juce::jmax (30.0, total * 1.06);
}

std::vector<juce::Rectangle<float>> SongTimeline::blockRects() const
{
    std::vector<juce::Rectangle<float>> v;
    auto area = trackArea();
    const double pps = pixelsPerSecond();
    float x = area.getX();
    for (auto& b : st.project.song)
    {
        const auto* r = st.project.findRiff (b.riffId);
        const float w = r ? (float) (st.project.riffSeconds (*r) * b.repeats * pps) : 0.0f;
        v.push_back ({ x, area.getY(), w, area.getHeight() });
        x += w;
    }
    return v;
}

int SongTimeline::blockAt (juce::Point<float> p) const
{
    auto rects = blockRects();
    for (size_t i = 0; i < rects.size(); ++i) if (rects[i].contains (p)) return (int) i;
    return -1;
}

int SongTimeline::insertIndexFor (float x) const
{
    auto rects = blockRects();
    for (size_t i = 0; i < rects.size(); ++i) if (x < rects[i].getCentreX()) return (int) i;
    return (int) rects.size();
}

// 2.4.6: while something is dragged over the lane, the blocks part a little at the drop point
float SongTimeline::slideTarget (int i) const
{
    if (insertAt < 0) return 0.0f;
    constexpr float gap = 18.0f;
    return i < insertAt ? -gap * 0.5f : gap * 0.5f;
}

void SongTimeline::animate()
{
    slide.resize (st.project.song.size(), 0.0f);
    if (! anim.isTimerRunning()) anim.startTimerHz (60);
}

// after a drop: each block starts where it was (origin: its index before, -1 for a new one) and slides home
void SongTimeline::slideFromOld (const std::vector<float>& oldX, const std::vector<int>& origin)
{
    const auto now = blockRects();
    slide.assign (now.size(), 0.0f);
    for (size_t j = 0; j < now.size() && j < origin.size(); ++j)
        if (origin[j] >= 0 && origin[j] < (int) oldX.size()) slide[j] = oldX[(size_t) origin[j]] - now[j].getX();
    animate();
}

void SongTimeline::setPlayhead (double s) { if (std::abs (s - playSec) > 1e-3) { playSec = s; repaint(); } }

void SongTimeline::paint (juce::Graphics& g)
{
    if (tipFor != st.project.versionName)
    {   // the key always says VERSION; its tooltip (and its menu) tells which one this is
        tipFor = st.project.versionName;
        versionBtn.setTooltip ("SONG VERSIONS, now: " + tipFor + ". Other arrangements of the same riffs (a radio edit, a live version...). Pick one to play and edit it, or make a new one");
    }
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::screen); g.fillRoundedRectangle (r, 4);
    // 2.4.6: the Song lane in the newer themes: framed rows in the theme's own colours (the OG lane is as it was)
    const bool framed = lane && Theme::modern();
    if (framed) { g.setColour (Theme::line2); g.drawRoundedRectangle (r.reduced (0.5f), 4, 1.0f); }
    // ruler
    auto ruler = r.reduced (6, 4).withHeight (kRulerH);
    g.setColour (framed ? Theme::panel2 : Theme::rulerBg); g.fillRect (ruler);
    if (framed) { g.setColour (Theme::line2); g.fillRect (ruler.withTop (ruler.getBottom() - 1.0f)); }
    const double pps = pixelsPerSecond();
    double step = 1;
    for (double c : { 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0, 60.0 }) { step = c; if (c * pps >= 72) break; }
    g.setFont (Theme::soft() ? Skin::ui (11.0f) : Skin::mono (10.0f));
    if (lane)
    {   // 2.4.6: the Song lane counts bars (each riff at its own tempo), numbered as far apart as they fit
        const auto rects = blockRects();
        std::vector<float> barX;
        for (size_t i = 0; i < rects.size(); ++i)
            if (const auto* rf = st.project.findRiff (st.project.song[i].riffId))
            {
                const int n = rf->bars * st.project.song[i].repeats;
                for (int k = 0; k < n; ++k) barX.push_back (rects[i].getX() + rects[i].getWidth() * (float) k / (float) n);
            }
        float minGap = 1e9f;
        for (size_t i = 1; i < barX.size(); ++i) minGap = juce::jmin (minGap, barX[i] - barX[i - 1]);
        int every = 1;
        for (int c : { 1, 2, 4, 8, 16, 32, 64 }) { every = c; if (minGap * (float) c >= 34.0f) break; }
        g.setColour (framed ? Theme::muted : Theme::rulerInk);
        for (size_t i = 0; i < barX.size(); ++i)
        {
            if (i % (size_t) every == 0)
            {
                g.fillRect (barX[i], ruler.getY(), 1.0f, ruler.getHeight());
                g.drawText (juce::String ((int) i + 1), juce::Rectangle<float> (barX[i] + 3, ruler.getY(), 40, ruler.getHeight()), juce::Justification::centredLeft);
            }
            else g.fillRect (barX[i], ruler.getBottom() - 4, 1.0f, 4.0f);
        }
        if (barX.empty())
            g.drawText ("1", juce::Rectangle<float> (ruler.getX() + 3, ruler.getY(), 40, ruler.getHeight()), juce::Justification::centredLeft);
        // the parts row: your own names over the riffs
        const auto row = partsRow();
        g.setColour (framed ? Theme::panel : Theme::trackBg.darker (0.25f)); g.fillRect (row);
        if (framed) { g.setColour (Theme::line); g.drawRect (row, 1.0f); }
        const auto runs = partRuns();
        if (runs.empty() && ! st.project.song.empty())
        {
            g.setColour ((Theme::modern() ? Theme::muted : Theme::lcd).withAlpha (0.55f));
            g.setFont (Skin::ui (11.0f));
            g.drawText (TRANS ("Double-click here to name a part of the song (Intro, Verse, Chorus...)"), row.reduced (8, 0), juce::Justification::centredLeft);
        }
        for (auto& run : runs)
        {
            const auto* sp = st.project.findPart (run.part);
            auto rc = runRect (run).reduced (1, 1);
            if ((size_t) (run.first + run.count) <= slide.size())
                rc = rc.withLeft (rc.getX() + slide[(size_t) run.first]).withRight (rc.getRight() + slide[(size_t) (run.first + run.count - 1)]);
            if (liftFirst >= 0 && run.first >= liftFirst && run.first < liftFirst + liftCount) continue;   // (it's following the mouse)
            const auto col = SongPart::colours()[(size_t) juce::jlimit (0, (int) SongPart::colours().size() - 1, sp->colour)];
            g.setColour (col); g.fillRoundedRectangle (rc, 3);
            if (edgeDrag != EdgeDrag::none && run.part == dragRun.part) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (rc, 3, 2.0f); }
            g.setColour (juce::Colour (0xff15161c)); g.setFont (Skin::font (11.5f, true));
            g.drawFittedText (sp->name.toUpperCase(), rc.reduced (7, 0).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }
    }
    else
    for (double t = 0; ruler.getX() + t * pps < ruler.getRight(); t += step)
    {
        const float x = ruler.getX() + (float) (t * pps);
        g.setColour (Theme::rulerInk); g.fillRect (x, ruler.getY(), 1.0f, ruler.getHeight());
        const int m = (int) t / 60; const double sec = std::fmod (t, 60.0);
        g.drawText (juce::String (m).paddedLeft ('0', 2) + ":" + juce::String (sec, 1).paddedLeft ('0', 4), juce::Rectangle<float> (x + 3, ruler.getY(), 70, ruler.getHeight()), juce::Justification::centredLeft);
        for (int k = 1; k < 4; ++k) if (! Theme::soft() || k * step * pps / 4 > 48.0) g.fillRect (x + (float) (k * step * pps / 4), ruler.getBottom() - 4, 1.0f, 4.0f);
    }
    // track
    auto track = trackArea();
    g.setColour (framed ? Theme::bg : Theme::trackBg); g.fillRect (track);
    auto rects = blockRects();
    if (framed)
    {   // the riffs' row: framed, with a faint line at every bar so the row reads even when it's empty
        g.setColour (Theme::line.withAlpha (0.55f));
        for (size_t i = 0; i < rects.size(); ++i)
            if (const auto* rf = st.project.findRiff (st.project.song[i].riffId))
            {
                const int n = rf->bars * st.project.song[i].repeats;
                for (int k = 1; k < n; ++k) g.fillRect (rects[i].getX() + rects[i].getWidth() * (float) k / (float) n, track.getY() + 1, 1.0f, track.getHeight() - 2);
            }
        g.setColour (Theme::line2); g.drawRect (track, 1.0f);
    }
    if (rects.empty())
    {
        g.setColour (Theme::modern() ? Theme::muted : Theme::lcd);
        g.setFont (Skin::font (13.0f, true));
        g.drawText (TRANS ("Drag Riffs Here To Build A Song"), track.reduced (10, 0), juce::Justification::centredLeft);
    }
    for (size_t i = 0; i < rects.size(); ++i)
    {
        const auto& b = st.project.song[i];
        const auto* rf = st.project.findRiff (b.riffId);
        auto rc = rects[i].reduced (1, 3).translated (i < slide.size() ? slide[i] : 0.0f, 0.0f);
        const auto col = st.riffColour (b.riffId);
        if (liftFirst >= 0 && (int) i >= liftFirst && (int) i < liftFirst + liftCount)
        {   // 2.4.6: lifted: it follows the mouse, and leaves an empty slot behind
            juce::Path slot; slot.addRoundedRectangle (rc.reduced (1.0f), 3.0f);
            juce::Path dashed; const float dash[] = { 4.0f, 3.0f };
            juce::PathStrokeType (1.2f).createDashedStroke (dashed, slot, dash, 2);
            g.setColour (col.withAlpha (0.12f)); g.fillPath (slot);
            g.setColour (col.withAlpha (0.7f)); g.fillPath (dashed);
            continue;
        }
        if (Theme::soft())
        {   // tinted blocks with dark text
            const bool sel = (int) i == selected;
            g.setColour (Theme::mix (col, Theme::panel, 0.34f)); g.fillRoundedRectangle (rc, 4);
            g.setColour (sel ? col : Theme::mix (col, Theme::panel, 0.75f)); g.drawRoundedRectangle (rc.reduced (sel ? 1.0f : 0.5f), 4, sel ? 2.0f : 1.0f);
            g.setColour (Theme::mix (col, Theme::panel, 0.75f));
            for (int k = 1; k < b.repeats; ++k)
                for (float y = rc.getY() + 4; y < rc.getBottom() - 4; y += 4) g.fillRect (rc.getX() + rc.getWidth() * (float) k / (float) b.repeats, y, 1.0f, 2.0f);
            g.setColour (Theme::text); g.setFont (Skin::ui (12.0f, true));
            juce::String text = rf ? rf->name : "?";
            if (b.repeats > 1) text << " " << juce::String::charToString ((juce::juce_wchar) 0xd7) << b.repeats;
            g.drawFittedText (text, rc.reduced (6, 2).toNearestInt(), juce::Justification::topLeft, 1, 0.8f);
            continue;
        }
        g.setGradientFill (juce::ColourGradient (col.withAlpha (0.85f), 0, rc.getY(), col.darker (0.45f), 0, rc.getBottom(), false));
        g.fillRoundedRectangle (rc, 3);
        g.setColour ((int) i == selected ? juce::Colours::white : col.brighter (0.4f));
        g.drawRoundedRectangle (rc, 3, (int) i == selected ? 2.0f : 1.0f);
        for (int k = 1; k < b.repeats; ++k)
        {
            const float x = rc.getX() + rc.getWidth() * k / b.repeats;
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            for (float y = rc.getY() + 3; y < rc.getBottom() - 3; y += 4) g.fillRect (x, y, 1.0f, 2.0f);
        }
        g.setColour (Theme::modern() ? Theme::textOn (col.darker (0.2f)) : Theme::blockText);
        g.setFont (Skin::font (12.0f, true));
        juce::String label = rf ? rf->name : "?";
        if (b.repeats > 1) label << "  x" << b.repeats;
        if (lane && rc.getHeight() > 34)
        {   // 2.4.6: big enough to read, with its length and tempo
            g.setFont (Skin::font (15.0f, true));
            g.drawFittedText (label, rc.reduced (8, 4).toNearestInt(), juce::Justification::topLeft, 1, 0.7f);
            if (rf != nullptr)
            {
                g.setFont (Skin::ui (11.0f));
                g.drawFittedText (juce::String (rf->bars * b.repeats) + " bars, " + Project::bpmText (rf->bpm) + " BPM" + (rf->beatsPerBar != 4 || rf->beatUnit != 4 ? ", " + rf->meterText() : juce::String()),
                                  rc.reduced (8, 4).withTrimmedTop (19).toNearestInt(), juce::Justification::topLeft, 1, 0.7f);
            }
        }
        else g.drawFittedText (label, rc.reduced (6, 2).toNearestInt(), juce::Justification::topLeft, 1, 0.8f);
    }
    if (insertAt >= 0)
    {
        const float x = insertAt < (int) rects.size() ? rects[(size_t) insertAt].getX() : (rects.empty() ? track.getX() : rects.back().getRight());
        g.setColour (Theme::modern() ? Theme::accent : Theme::lcd);
        g.fillRect (juce::jlimit (track.getX(), track.getRight() - 3.0f, x - 1.5f), track.getY() - 2, 3.0f, track.getHeight() + 4);   // (at the very end: just inside)
    }
    if (const double at = scrubSec >= 0 ? scrubSec : playSec; at >= 0)
    {
        const float x = track.getX() + (float) (at * pps);
        g.setColour (Theme::soft() ? Theme::accent : Theme::rec); g.fillRect (x - 1, ruler.getY(), 2.0f, track.getBottom() - ruler.getY());
        juce::Path tri; tri.addTriangle (x - 5, ruler.getY(), x + 5, ruler.getY(), x, ruler.getY() + 7);
        g.fillPath (tri);
    }
}

void SongTimeline::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    edgeDrag = EdgeDrag::none; pressedRun = -1;
    if (lane && partsRow().contains (e.position))
    {
        const auto runs = partRuns();
        if (! e.mods.isPopupMenu())
            for (auto& r : runs)
            {
                const auto rc = runRect (r);
                const bool left = std::abs (e.position.x - rc.getX()) < 5, right = std::abs (e.position.x - rc.getRight()) < 5;
                if (left || right)
                {   // (where two parts meet, the one under the mouse; else the right edge of the one before)
                    edgeDrag = right && ! (left && e.position.x > rc.getX()) ? EdgeDrag::right : EdgeDrag::left;
                    dragRun = r; songBeforeEdge = st.project.song;
                    return;
                }
            }
        pressedRun = runAt (e.position);
        if (pressedRun >= 0 && e.mods.isPopupMenu()) partMenu (pressedRun);
        return;
    }
    if (! e.mods.isPopupMenu() && onSeekHandle (e.position))
    {   // the playhead goes where you click, and follows the mouse until you let go
        scrubSec = secondsAt (e.position.x);
        if (onSeek) onSeek (scrubSec, false);
        repaint();
        return;
    }
    selected = blockAt (e.position);
    repaint();
    if (selected >= 0 && e.mods.isPopupMenu()) showBlockMenu (selected);
}

void SongTimeline::mouseDrag (const juce::MouseEvent& e)
{
    if (edgeDrag != EdgeDrag::none)
    {   // the edge snaps to the start or end of a riff; the part takes over the blocks it's dragged over
        auto song = songBeforeEdge;
        const int b = boundaryNear (e.position.x), first = dragRun.first, end = dragRun.first + dragRun.count;
        const int newFirst = edgeDrag == EdgeDrag::left ? juce::jlimit (0, end - 1, b) : first;
        const int newEnd = edgeDrag == EdgeDrag::right ? juce::jlimit (first + 1, (int) song.size(), b) : end;
        for (int i = juce::jmin (first, newFirst); i < juce::jmax (end, newEnd); ++i)
        {
            auto& tag = song[(size_t) i].part;
            if (i >= newFirst && i < newEnd) tag = dragRun.part;
            else if (i >= first && i < end) tag.clear();
        }
        if (! (song == st.project.song)) { st.project.song = song; repaint(); }
        return;
    }
    if (pressedRun >= 0)
    {
        if (dragStarted || e.getDistanceFromDragStart() < 6) return;
        const auto runs = partRuns();
        if (pressedRun >= (int) runs.size()) return;
        if (auto* dc = juce::DragAndDropContainer::findParentDragContainerFor (this))
        {
            dragStarted = true;
            const auto& r = runs[(size_t) pressedRun];
            liftFirst = r.first; liftCount = r.count;
            auto rc = runRect (r).getUnion (blockRects()[(size_t) r.first]).getUnion (blockRects()[(size_t) (r.first + r.count - 1)]).toNearestInt();
            auto img = createComponentSnapshot (rc).convertedToFormat (juce::Image::ARGB);
            dc->startDragging ("part:" + juce::String (r.first) + ":" + juce::String (r.count), this,
                               liftedDragImage (*this, img, e.getMouseDownPosition() - rc.getPosition()), true,
                               new juce::Point<int> (e.getMouseDownPosition() - rc.getPosition()));
        }
        return;
    }
    if (scrubSec >= 0)
    {
        scrubSec = secondsAt (e.position.x);
        if (onSeek) onSeek (scrubSec, false);
        repaint();
        return;
    }
    if (selected < 0 || dragStarted || e.getDistanceFromDragStart() < 6 || e.mods.isPopupMenu()) return;
    if (auto* dc = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragStarted = true;
        liftFirst = selected; liftCount = 1;
        auto rc = blockRects()[(size_t) selected].toNearestInt();
        auto img = createComponentSnapshot (rc).convertedToFormat (juce::Image::ARGB);
        dc->startDragging ("block:" + juce::String (selected), this, liftedDragImage (*this, img, e.getMouseDownPosition() - rc.getPosition()), true,
                           new juce::Point<int> (e.getMouseDownPosition() - rc.getPosition()));
        repaint();
    }
}

void SongTimeline::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (lane && partsRow().contains (e.position))
    {
        const auto runs = partRuns();
        if (const int ri = runAt (e.position); ri >= 0) { renamePart (runs[(size_t) ri].part); return; }
        if (const int bi = blockAt ({ e.position.x, trackArea().getCentreY() }); bi >= 0) newPartMenu (bi);
        return;
    }
    const int i = blockAt (e.position);
    if (i >= 0 && st.playSong) st.playSong (i);
}

void SongTimeline::showBlockMenu (int idx)
{
    juce::PopupMenu m, reps;
    const int cur = st.project.song[(size_t) idx].repeats;
    for (int k = 1; k <= 16; ++k) reps.addItem (100 + k, juce::String (k) + (k == 1 ? " time" : " times"), true, k == cur);
    m.addItem (1, "Play from here");
    m.addSubMenu (TRANS ("Repeats"), reps);
    m.addItem (2, "Duplicate block");
    m.addItem (3, "Select this riff");
    // 2.4.6: FILL INTO NEXT RIFF: the drummer's fill before the next riff and its crash, or not, at this change
    const bool last = idx + 1 >= (int) st.project.song.size();
    m.addItem (5, TRANS ("Drum fill and crash into the next riff"), ! last, ! st.project.song[(size_t) idx].plain && ! last);
    m.addSeparator();
    m.addItem (4, "Remove from song");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, idx] (int r)
    {
        if (idx >= (int) st.project.song.size()) return;
        auto& song = st.project.song;
        if (r == 1 && st.playSong) st.playSong (idx);
        else if (r > 100) { song[(size_t) idx].repeats = r - 100; st.changed (R_SONG); }
        else if (r == 2) { song.insert (song.begin() + idx + 1, song[(size_t) idx]); st.changed (R_SONG); }
        else if (r == 3 && st.selectRiff) st.selectRiff (song[(size_t) idx].riffId);
        else if (r == 4) { song.erase (song.begin() + idx); selected = -1; st.changed (R_SONG); }
        else if (r == 5) { song[(size_t) idx].plain = ! song[(size_t) idx].plain; st.changed (R_SONG); }
    });
}

bool SongTimeline::isInterestedInDragSource (const SourceDetails& d)
{
    const auto s = d.description.toString();
    return s.startsWith ("riff:") || s.startsWith ("block:") || s.startsWith ("part:");
}

void SongTimeline::itemDragMove (const SourceDetails& d)
{
    const int i = insertIndexFor ((float) d.localPosition.x);
    if (i != insertAt) { insertAt = i; animate(); }
}

void SongTimeline::itemDragExit (const SourceDetails&) { insertAt = -1; animate(); }

// 2.4.6: for each block of the song after an edit, its index before (-1: new). Blocks are told apart by
// what they are; equal ones are matched in order.
static std::vector<int> originsOf (const std::vector<SongBlock>& before, const std::vector<SongBlock>& after)
{
    std::vector<int> o (after.size(), -1);
    std::vector<bool> used (before.size(), false);
    auto same = [] (const SongBlock& a, const SongBlock& b) { return a.riffId == b.riffId && a.repeats == b.repeats; };
    for (size_t j = 0; j < after.size(); ++j)
    {
        // (the nearest unused match, so a block that didn't move stays put)
        int best = -1;
        for (size_t i = 0; i < before.size(); ++i)
            if (! used[i] && same (before[i], after[j]) && (best < 0 || std::abs ((int) i - (int) j) < std::abs (best - (int) j))) best = (int) i;
        if (best >= 0) { used[(size_t) best] = true; o[j] = best; }
    }
    return o;
}

void SongTimeline::itemDropped (const SourceDetails& d)
{
    const auto s = d.description.toString();
    int at = insertIndexFor ((float) d.localPosition.x);
    auto& song = st.project.song;
    // 2.4.6: where each block is drawn now, so it can slide from there to its new place
    std::vector<float> oldX;
    {
        const auto before = blockRects();
        slide.resize (before.size(), 0.0f);
        for (size_t i = 0; i < before.size(); ++i) oldX.push_back (before[i].getX() + slide[i]);
    }
    const auto songBefore = song;
    liftFirst = -1; liftCount = 0;
    if (s.startsWith ("part:"))
    {   // a part and its riffs move (or, with Alt, a copy goes there)
        const auto bits = juce::StringArray::fromTokens (s.fromFirstOccurrenceOf ("part:", false, false), ":", {});
        const int first = bits[0].getIntValue(), count = bits[1].getIntValue();
        insertAt = -1;
        if (first >= 0 && count > 0 && first + count <= (int) song.size())
            movePart ({ first, count, song[(size_t) first].part }, at, juce::ModifierKeys::currentModifiers.isAltDown());
        slideFromOld (oldX, originsOf (songBefore, song));
        if (Theme::dropSound) st.engine.playDropSound (Theme::dropStyle);
        return;
    }
    if (s.startsWith ("riff:"))
    {
        const auto id = s.fromFirstOccurrenceOf ("riff:", false, false);
        if (st.project.findRiff (id)) { song.insert (song.begin() + at, SongBlock { id, 1 }); selected = at; }
    }
    else
    {
        const int from = s.fromFirstOccurrenceOf ("block:", false, false).getIntValue();
        if (from >= 0 && from < (int) song.size())
        {
            auto b = song[(size_t) from];
            song.erase (song.begin() + from);
            if (at > from) --at;
            song.insert (song.begin() + at, b);
            selected = at;
        }
    }
    insertAt = -1;
    st.changed (R_SONG);
    slideFromOld (oldX, originsOf (songBefore, song));
    if (Theme::dropSound && ! (song == songBefore)) st.engine.playDropSound (Theme::dropStyle);   // 2.4.6: a soft knock as it lands
}

// ================================================================ RiffGrid
RiffGrid::RiffGrid (AppState& s) : st (s) { setTooltip ("Click a riff to work on it, double-click it to play it. Drag it onto the song timeline, or to another slot to move it (its colour goes with it). Double-click an empty slot for a new riff."); }

void RiffGrid::setLive (const juce::String& id) { if (id != live) { live = id; repaint(); } }

juce::Rectangle<float> RiffGrid::cellRect (int vi) const
{
    auto area = getLocalBounds().toFloat().reduced (4);
    const int c = cols(), r = rows();
    const float cw = area.getWidth() / c, ch = area.getHeight() / r;
    return { area.getX() + (vi % c) * cw, area.getY() + (vi / c) * ch, cw, ch };
}

int RiffGrid::slotAt (juce::Point<float> p) const
{
    for (int vi = 0; vi < cols() * rows(); ++vi)
        if (cellRect (vi).contains (p)) return rowOffset * cols() + vi;
    return -1;
}

void RiffGrid::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::screen); g.fillRoundedRectangle (r, 4);
    const bool md = Theme::modern();
    std::vector<std::pair<juce::Rectangle<float>, juce::Colour>> halos;   // glow rings drawn after all tiles
    const int nc = cols(), nr = rows();
    // 2.4.4: fewer slots, bigger tiles and bigger names
    const float nameSize = nr * nc <= 8 ? 15.0f : nr * nc <= 12 ? 13.5f : 12.5f;
    const bool styled = Theme::riffFill != Theme::RiffFill::stripe || Theme::riffLabel != Theme::RiffLabel::name || Theme::corners != Theme::Corners::soft;
    // which riff is in which slot (the bank can have free slots between riffs)
    std::map<int, int> inSlot;
    {
        const auto slots = st.project.riffSlots();
        for (size_t i = 0; i < slots.size(); ++i) inSlot[slots[i]] = (int) i;
    }
    const int addSlot = st.project.lastRiffSlot() + 1;   // "+ Add riff" goes after the last riff
    for (int vi = 0; vi < nc * nr; ++vi)
    {
        const int slot = rowOffset * nc + vi;
        auto cell = cellRect (vi).reduced (2.5f, 2.0f);
        const auto found = inSlot.find (slot);
        const bool has = found != inSlot.end();
        const int idx = has ? found->second : -1;   // the riff in this slot
        const auto col = has ? st.riffColour (st.project.riffs[(size_t) idx].id) : Theme::trackColour (slot % 6);   // (a riff's own colour goes with it)
        if (styled || nr * nc != 18)
        {   // 2.4.4: LOOK's riff colour, label and corners (one way of drawing for every theme)
            const float rad = Theme::corner (Theme::soft() ? 4.0f : md ? 4.0f : 1.0f, cell.getHeight());
            if (! has)
            {
                g.setColour (Theme::cellEmpty); g.fillRoundedRectangle (cell, rad);
                g.setColour (col.withAlpha (0.35f)); g.drawRoundedRectangle (cell.reduced (0.5f), rad, 1.0f);
                if (slot == addSlot)
                {
                    g.setColour (Theme::muted); g.setFont (Skin::font (nameSize - 1.5f));
                    g.drawText (TRANS ("+ Add riff"), cell, juce::Justification::centred, false);
                }
                continue;
            }
            const auto& rf = st.project.riffs[(size_t) idx];
            const bool sel = rf.id == st.selRiff, isLive = rf.id == live;
            if (isLive) halos.push_back ({ cell, Theme::ok });
            else if (sel) halos.push_back ({ cell, col });
            const bool full = Theme::riffFill == Theme::RiffFill::full;
            g.setColour (full ? (sel ? col.brighter (0.15f) : col) : sel ? Theme::mix (col, Theme::cellFill, 0.30f) : Theme::cellFill);
            g.fillRoundedRectangle (cell, rad);
            if (Theme::riffFill == Theme::RiffFill::stripe)
            {
                juce::Graphics::ScopedSaveState ss (g);
                juce::Path clip; clip.addRoundedRectangle (cell, rad);
                g.reduceClipRegion (clip);
                g.setColour (col); g.fillRect (cell.withWidth (6.0f));
            }
            g.setColour (isLive ? Theme::ok : sel ? (full ? Theme::text : col) : Theme::riffFill == Theme::RiffFill::outline ? col : Theme::line2);
            g.drawRoundedRectangle (cell.reduced (0.75f), rad, isLive || sel || Theme::riffFill == Theme::RiffFill::outline ? 2.0f : 1.0f);
            const auto ink = full ? Theme::textOn (col) : Theme::cellText;
            juce::String sub;
            if (Theme::riffLabel == Theme::RiffLabel::bars) sub = juce::String (rf.bars) + (rf.bars == 1 ? " bar" : " bars");
            else if (Theme::riffLabel == Theme::RiffLabel::time)
            {
                const double secs = st.project.riffSeconds (rf);
                sub = juce::String ((int) secs / 60) + ":" + juce::String ((int) secs % 60).paddedLeft ('0', 2);
            }
            auto text = cell.reduced (8.0f, 2.0f);
            g.setColour (ink);
            if (sub.isNotEmpty() && text.getHeight() >= 26.0f)
            {
                auto top = text.removeFromTop (text.getHeight() * 0.58f);
                g.setFont (Skin::font (nameSize, juce::Font::bold));
                g.drawFittedText (rf.name, top.toNearestInt(), juce::Justification::centredBottom, 1, 0.8f);
                g.setColour (ink.withAlpha (0.8f)); g.setFont (Skin::font (nameSize - 3.0f));
                g.drawFittedText (sub, text.toNearestInt(), juce::Justification::centredTop, 1, 0.8f);
            }
            else
            {
                g.setFont (Skin::font (nameSize, sel ? juce::Font::bold : juce::Font::plain));
                g.drawFittedText (sub.isNotEmpty() ? rf.name + "  " + sub : rf.name, text.toNearestInt(), juce::Justification::centred, 1, 0.8f);
            }
            if (isLive) Skin::led (g, juce::Rectangle<float> (6, 6).withCentre ({ cell.getRight() - 7 - rad * 0.3f, cell.getY() + 7 + rad * 0.3f }), true, Theme::ok);
            continue;
        }
        if (Theme::soft())
        {
            if (! has)
            {
                g.setColour (Theme::cellEmpty); g.fillRoundedRectangle (cell, 4);
                g.setColour (Theme::line); g.drawRoundedRectangle (cell.reduced (0.5f), 4, 1.0f);
                continue;
            }
            const auto& riff = st.project.riffs[(size_t) idx];
            const bool chosen = riff.id == st.selRiff, playing = riff.id == live, thick = chosen || playing;
            if (thick) halos.push_back ({ cell, playing ? Theme::ok : col });
            g.setColour (chosen ? Theme::mix (col, Theme::panel, 0.30f) : Theme::cellFill); g.fillRoundedRectangle (cell, 4);
            g.setColour (playing ? Theme::ok : chosen ? col : Theme::line2); g.drawRoundedRectangle (cell.reduced (thick ? 1.0f : 0.5f), 4, thick ? 2.0f : 1.0f);
            auto in = cell.reduced (8.0f, 0.0f);
            g.setColour (col); g.fillRoundedRectangle (in.removeFromLeft (8.0f).withSizeKeepingCentre (8.0f, 8.0f), 2);
            in.removeFromLeft (7.0f);
            for (int t = juce::jmin (8, (int) riff.takes.size()) - 1; t >= 0; --t)   // a dot per recorded layer
                if (riff.takes[(size_t) t].isNotEmpty()) { g.setColour (Theme::trackColour (t)); g.fillEllipse (in.removeFromRight (6.0f).withSizeKeepingCentre (4.0f, 4.0f)); }
            g.setColour (Theme::cellText); g.setFont (Skin::ui (12.0f, chosen));
            g.drawFittedText (riff.name, in.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            continue;
        }
        if (! has)
        {
            g.setColour (Theme::cellEmpty.withAlpha (md ? 1.0f : 0.92f));
            if (md) g.fillRoundedRectangle (cell, 4); else g.fillRect (cell);
            g.setColour (md ? col.withAlpha (0.35f) : col);
            if (md) g.drawRoundedRectangle (cell, 4, 1.0f); else g.drawRect (cell, 1.5f);
            continue;
        }
        const auto& rf = st.project.riffs[(size_t) idx];
        const bool sel = rf.id == st.selRiff, isLive = rf.id == live;
        if (isLive) halos.push_back ({ cell, Theme::ok });
        else if (sel) halos.push_back ({ cell, col });
        if (sel)
        {
            g.setGradientFill (juce::ColourGradient (col.brighter (0.15f), 0, cell.getY(), col.darker (0.25f), 0, cell.getBottom(), false));
            g.fillRect (cell);
        }
        else { g.setColour (Theme::cellFill); g.fillRect (cell); }
        g.setColour (isLive ? Theme::ok : col.darker (sel ? 0.5f : 0.0f));
        g.drawRect (cell, isLive ? 2.5f : 1.5f);
        // little layers icon: one dot per recorded track
        auto icon = cell.removeFromLeft (22).reduced (4, 3);
        g.setColour (juce::Colour (0xff1c1c1c)); g.fillRoundedRectangle (icon, 2);
        const int shown = juce::jmin (8, (int) rf.takes.size());
        for (int t = 0; t < shown; ++t)
        {
            const bool on = rf.takes[(size_t) t].isNotEmpty();
            g.setColour (on ? Theme::trackColour (t) : juce::Colour (0xff3a3a3a));
            g.fillRect (icon.getX() + 2 + (t % 2) * (icon.getWidth() / 2 - 1), icon.getY() + 2 + (t / 2) * ((icon.getHeight() - 4) / 4), icon.getWidth() / 2 - 3, (icon.getHeight() - 4) / 4 - 1);
        }
        g.setColour (sel ? Theme::textOn (col) : Theme::cellText);
        g.setFont (Skin::font (12.5f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawFittedText (rf.name, cell.reduced (4, 0).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        if (isLive) Skin::led (g, juce::Rectangle<float> (6, 6).withCentre ({ cell.getRight() - 7, cell.getY() + 7 }), true, Theme::ok);
    }
    for (auto& [cell, c] : halos) Skin::glowRing (g, cell, c, 1.0f, md ? 4.0f : 1.0f);
    if (const int vi = dropAt - rowOffset * nc; dropAt >= 0 && vi >= 0 && vi < nc * nr)
    {   // where the dragged riff would go: that slot outlined; if a riff is there, a bar at its left (it moves along)
        auto cell = cellRect (vi).reduced (1.0f, 0.5f);
        const auto ink = Theme::isLight ? Theme::text : juce::Colours::white;
        g.setColour (ink.withAlpha (0.9f)); g.drawRoundedRectangle (cell, 3.0f, 2.0f);
        if (inSlot.count (dropAt) > 0) g.fillRoundedRectangle (cell.withWidth (3.0f), 1.5f);
    }
}

bool RiffGrid::isInterestedInDragSource (const SourceDetails& d)
{
    return d.sourceComponent.get() == this && d.description.toString().startsWith ("riff:");
}

void RiffGrid::itemDragMove (const SourceDetails& d)
{
    const int at = slotAt (d.localPosition.toFloat());
    const int show = at == pressedSlot ? -1 : at;   // (over its own slot: nothing to show)
    if (show != dropAt) { dropAt = show; repaint(); }
}

void RiffGrid::itemDragExit (const SourceDetails&) { if (dropAt != -1) { dropAt = -1; repaint(); } }

void RiffGrid::itemDropped (const SourceDetails& d)
{
    const auto id = d.description.toString().fromFirstOccurrenceOf ("riff:", false, false);
    const int to = slotAt (d.localPosition.toFloat());   // any slot, free or not
    dropAt = -1;
    int from = -1;
    for (size_t i = 0; i < st.project.riffs.size(); ++i) if (st.project.riffs[i].id == id) from = (int) i;
    if (from >= 0 && to >= 0 && st.moveRiff (from, to)) { pressedSlot = to; pressed = st.project.riffAtSlot (to); }
    repaint();
}

void RiffGrid::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    pressedSlot = slotAt (e.position);
    pressed = st.project.riffAtSlot (pressedSlot);
    if (pressed < 0) return;
    const auto id = st.project.riffs[(size_t) pressed].id;
    if (st.selRiff != id && st.selectRiff) st.selectRiff (id);
    if (e.mods.isPopupMenu()) showRiffMenu (pressed);
}

void RiffGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (pressed < 0 || pressed >= (int) st.project.riffs.size() || dragStarted || e.getDistanceFromDragStart() < 5 || e.mods.isPopupMenu()) return;
    if (auto* dc = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragStarted = true;
        auto rc = cellRect (pressedSlot - rowOffset * cols()).toNearestInt();
        auto img = createComponentSnapshot (rc).convertedToFormat (juce::Image::ARGB);
        dc->startDragging ("riff:" + st.project.riffs[(size_t) pressed].id, this, liftedDragImage (*this, img, e.getMouseDownPosition() - rc.getPosition()), true,
                           new juce::Point<int> (e.getMouseDownPosition() - rc.getPosition()));
    }
}

void RiffGrid::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int slot = slotAt (e.position);
    if (slot < 0) return;
    const int i = st.project.riffAtSlot (slot);
    if (i < 0)
    {   // a free slot: a new riff, in that slot
        const auto before = st.project.riffs.size();
        if (onCreate) onCreate();
        if (st.project.riffs.size() == before + 1 && st.project.riffSlots().back() != slot)
            if (auto* r = st.project.findRiff (st.selRiff); r != nullptr && r->id == st.project.riffs.back().id)
                { st.project.moveRiff ((int) st.project.riffs.size() - 1, slot); st.changed (R_RIFFS | R_SONG); }
        return;
    }
    // 2.4.4: a riff plays at once (and a double-click on another while it plays switches to that one)
    if (onPlay && ! e.mods.isPopupMenu()) onPlay (st.project.riffs[(size_t) i].id);
}

void RiffGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (maxRowOffset() == 0) { Component::mouseWheelMove (e, w); return; }
    const float d = std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX;
    if (d == 0) return;
    const int step = d < 0 ? 1 : -1;
    if (Theme::riffArrows) pageBy (step);
    else { setRowOffset (rowOffset + step); if (onScrolled) onScrolled(); }
}

void RiffGrid::showRiffMenu (int idx)
{
    juce::PopupMenu m;
    m.addItem (1, "Add to end of song");
    m.addItem (2, "Rename...");
    m.addItem (3, "Duplicate");
    const int slot = idx < (int) st.project.riffs.size() ? st.project.riffSlots()[(size_t) idx] : 0;
    m.addItem (5, "Move left", slot > 0);   // one slot along (or drag it to any slot)
    m.addItem (6, "Move right");
    m.addSeparator();
    m.addItem (4, "Delete", st.project.riffs.size() > 1);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition(), [this, idx] (int r)
    {
        if (idx >= (int) st.project.riffs.size()) return;
        if (r == 5 || r == 6) { st.moveRiff (idx, st.project.riffSlots()[(size_t) idx] + (r == 6 ? 1 : -1)); return; }
        auto& rf = st.project.riffs[(size_t) idx];
        if (r == 1) { st.project.song.push_back ({ rf.id, 1 }); st.changed (R_SONG); }
        else if (r == 2)
        {
            auto* aw = new juce::AlertWindow ("Rename riff", {}, juce::MessageBoxIconType::NoIcon);
            aw->addTextEditor ("name", rf.name);
            aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            const auto id = rf.id;
            aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw, id] (int res)
            {
                const auto n = aw->getTextEditorContents ("name").trim();
                if (res == 1 && n.isNotEmpty()) if (auto* x = st.project.findRiff (id)) { x->name = n; st.changed (R_RIFFS | R_SONG | R_EDITOR | R_DRUMS, false); }
            }), true);
        }
        else if (r == 3)
        {
            auto copy = rf; copy.id = newId(); copy.name += " copy"; copy.colour = -1; copy.slot = -1;
            st.history.name ("Duplicate " + rf.name);
            st.project.riffs.insert (st.project.riffs.begin() + idx + 1, copy);
            st.changed (R_RIFFS | R_SONG);
            if (st.selectRiff) st.selectRiff (copy.id);
        }
        else if (r == 4)
        {
            const auto id = rf.id, name = rf.name;
            st.project.riffs.erase (st.project.riffs.begin() + idx);
            st.project.removeFromSongs (id);   // (every version of the song)
            st.changed (R_RIFFS | R_SONG);
            st.sayWithUndo ("Deleted " + name);
            if (st.selRiff == id && st.selectRiff) st.selectRiff (st.project.riffs[(size_t) juce::jmax (0, idx - 1)].id);
        }
    });
}

// ================================================================ RiffProgress
RiffProgress::RiffProgress (AppState& s) : st (s)
{
    punchBtn.setClickingTogglesState (false);
    punchBtn.setColour (juce::TextButton::buttonOnColourId, Theme::rec);
    punchBtn.setTooltip (TRANS ("PUNCH: record just part of the armed layer. Sets a punch range (a bar) to drag into place on the tape, or clears it"));
    punchBtn.onClick = [this] { punchKey(); };
    clearBtn.setTooltip (TRANS ("Clear the punch-in: recording replaces the whole riff again"));
    clearBtn.onClick = [this] { if (st.engine.isRecording()) return; st.punch = {}; cleared(); };
    addAndMakeVisible (punchBtn); addAndMakeVisible (clearBtn);
    leadBox.getProperties().set ("lcd", true);
    leadBox.addItem (TRANS ("RIFF START"), 1);
    leadBox.addItem (TRANS ("1 BAR BEFORE"), 2);
    leadBox.addItem (TRANS ("2 BARS BEFORE"), 3);
    leadBox.setSelectedId (punchLeadIn (st) + 1, juce::dontSendNotification);
    leadBox.setTooltip (TRANS ("LEAD IN for punch-in: where the riff starts playing before the punch (after any count-in). Recording stops a beat after the punch"));
    leadBox.onChange = [this] { st.props.getUserSettings()->setValue ("punchLeadIn", leadBox.getSelectedId() - 1); };
    addAndMakeVisible (leadBox);
    refresh();
}

int RiffProgress::punchLeadIn (AppState& s) { return juce::jlimit (0, 2, s.props.getUserSettings()->getIntValue ("punchLeadIn", 1)); }

void RiffProgress::resized()
{
    auto r = getLocalBounds().reduced (6, 6);
    readout = {};
    const bool lined = waveL > 0 && waveR > waveL;
    leadLabel = {};
    punchBtn.setVisible (lined); clearBtn.setVisible (lined); leadBox.setVisible (lined);
    if (! lined) return;
    auto left = r.withRight (waveL - 10);
    punchBtn.setBounds (left.removeFromLeft (juce::jmin (84, left.getWidth() / 5)).reduced (0, 1));
    left.removeFromLeft (10);
    {   // LEAD IN: its word above, the menu below
        auto lead = left.removeFromLeft (juce::jmin (124, left.getWidth() / 3));
        leadLabel = lead.removeFromTop (lead.getHeight() * 4 / 10);
        leadBox.setBounds (lead);
    }
    left.removeFromLeft (10);
    clearBtn.setBounds (left.removeFromRight (juce::jmin (74, left.getWidth() / 3)).reduced (0, 1));
    left.removeFromRight (10);
    readout = left;
}

juce::Rectangle<float> RiffProgress::tapeArea() const
{
    auto r = getLocalBounds().toFloat().reduced (6, 5);
    if (waveL > 0 && waveR > waveL) return r.withLeft ((float) waveL).withRight ((float) juce::jmin (waveR, getWidth() - 2));
    return r;
}

juce::String RiffProgress::punchText() const
{
    if (! st.punch.activeFor (st.selRiff)) return "Off: drag on the tape";
    const auto& rf = st.riff();
    auto beatName = [&] (double b) { return juce::String ((int) b / rf.beatsPerBar + 1) + "." + juce::String ((int) b % rf.beatsPerBar + 1); };
    const auto layer = st.armed >= 0 && st.armed < rf.numLayers() ? rf.layerName (st.armed) : juce::String ("no layer armed");
    return layer + ", " + beatName (st.punch.fromBeat) + " to " + beatName (st.punch.toBeat - 1);
}

void RiffProgress::punchKey()
{
    if (st.engine.isRecording()) return;
    if (st.punch.activeFor (st.selRiff)) { st.punch = {}; cleared(); return; }
    // a bar to start from: the one playing, or the second (the first when the riff is one bar)
    const auto& rf = st.riff();
    const int bpb = rf.beatsPerBar;
    int bar = rf.bars > 1 ? 1 : 0;
    if (prog >= 0) bar = juce::jlimit (0, rf.bars - 1, (int) (prog * rf.bars));
    st.punch = { st.selRiff, (double) (bar * bpb), (double) ((bar + 1) * bpb) };
    st.say ("Punch-in set: " + punchText() + ". Drag its edges or middle on the tape to change it");
    refresh();
    if (auto* p = getParentComponent()) p->repaint();
}

void RiffProgress::cleared()
{
    st.say ("Punch-in cleared: recording replaces the whole riff again");
    refresh();
    if (auto* p = getParentComponent()) p->repaint();   // (the range drawn down the lanes)
}

float RiffProgress::xOf (double beat) const
{
    const auto& rf = st.riff();
    const int beats = juce::jmax (1, rf.bars * rf.beatsPerBar);
    const auto tape = tapeArea();
    return tape.getX() + tape.getWidth() * (float) (beat / beats);
}

RiffProgress::Drag RiffProgress::hitTest (float x) const
{
    if (! st.punch.activeFor (st.selRiff)) return Drag::make;
    const float x0 = xOf (st.punch.fromBeat), x1 = xOf (st.punch.toBeat);
    if (std::abs (x - x0) <= 6.0f) return Drag::from;
    if (std::abs (x - x1) <= 6.0f) return Drag::to;
    if (x > x0 && x < x1) return Drag::move;
    return Drag::make;
}

void RiffProgress::mouseMove (const juce::MouseEvent& e)
{
    const auto d = tapeArea().contains (e.position) ? hitTest (e.position.x) : Drag::none;
    setMouseCursor (d == Drag::from || d == Drag::to ? juce::MouseCursor::LeftRightResizeCursor
                  : d == Drag::move ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void RiffProgress::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Theme::screen); g.fillRoundedRectangle (r, 4);
    if (! leadLabel.isEmpty())
    {
        g.setColour (Theme::muted);
        g.setFont (Skin::font (9.5f, true));
        g.drawText (Theme::label ("LEAD IN"), leadLabel, juce::Justification::bottomLeft);
    }
    if (! readout.isEmpty())
    {   // the punch range in words, between PUNCH and CLEAR
        auto t = readout.toFloat();
        g.setColour (Theme::muted);
        g.setFont (Skin::font (9.5f, true));
        g.drawText (Theme::label ("PUNCH"), t.removeFromTop (t.getHeight() * 0.42f), juce::Justification::bottomLeft);
        g.setColour (st.punch.activeFor (st.selRiff) ? Theme::text : Theme::muted);
        g.setFont (Theme::soft() ? Skin::ui (12.5f, true) : Skin::font (12.0f, true));
        g.drawFittedText (punchText(), t.toNearestInt(), juce::Justification::topLeft, 1, 0.75f);
    }
    auto tape = tapeArea();
    if (Theme::modern()) g.setColour (Theme::rulerBg);
    else g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffdfcf8), 0, tape.getY(), juce::Colour (0xffcfccc4), 0, tape.getBottom(), false));
    g.fillRect (tape);
    const auto& rf = st.riff();
    const int bpb = rf.beatsPerBar, beats = rf.bars * bpb;
    if (prog >= 0)
    {
        g.setColour (Theme::soft() ? (rec ? Theme::rec : Theme::accent).withAlpha (0.12f) : (rec ? Theme::rec : Theme::ok).withAlpha (0.35f));
        g.fillRect (tape.withWidth ((float) (tape.getWidth() * prog)));
    }
    for (int b = 0; b <= beats * 4; ++b)
    {
        const float x = tape.getX() + tape.getWidth() * b / (beats * 4.0f);
        const bool bar = b % (bpb * 4) == 0, beat = b % 4 == 0;
        g.setColour ((Theme::modern() ? Theme::muted : juce::Colour (0xff222222)).withAlpha (bar ? 1.0f : beat ? 0.7f : 0.35f));
        const float h = bar ? tape.getHeight() : beat ? tape.getHeight() * 0.55f : tape.getHeight() * 0.25f;
        g.fillRect (x, tape.getBottom() - h, bar ? 1.5f : 1.0f, h);
        if (bar && b / (bpb * 4) < rf.bars)
        {
            g.setFont (Theme::soft() ? Skin::ui (12.0f, true) : Skin::mono (10.0f));
            g.drawText (juce::String (b / (bpb * 4) + 1), juce::Rectangle<float> (x + 3, tape.getY() + 1, 30, 12), juce::Justification::centredLeft);
        }
    }
    if (prog >= 0)
    {
        const float x = tape.getX() + (float) (tape.getWidth() * prog);
        g.setColour (rec ? Theme::rec : (Theme::modern() ? Theme::accent : juce::Colour (0xff111111)));
        g.fillRect (x - 1, tape.getY() - 2, 2.0f, tape.getHeight() + 4);
    }
    if (st.punch.activeFor (st.selRiff))
    {   // the punch-in range
        const float x0 = tape.getX() + tape.getWidth() * (float) (st.punch.fromBeat / beats);
        const float x1 = tape.getX() + tape.getWidth() * (float) (juce::jmin ((double) beats, st.punch.toBeat) / beats);
        const auto pr = juce::Rectangle<float> (x0, tape.getY(), x1 - x0, tape.getHeight());
        g.setColour (Theme::rec.withAlpha (0.22f)); g.fillRect (pr);
        g.setColour (Theme::rec); g.drawRect (pr, 1.5f);
        // handles on its edges: drag them to resize it, or its middle to move it
        for (float hx : { pr.getX(), pr.getRight() })
        {
            const auto h = juce::Rectangle<float> (hx - 3.0f, pr.getY() + 2.0f, 6.0f, pr.getHeight() - 4.0f);
            g.setColour (juce::Colours::white); g.fillRoundedRectangle (h, 2.0f);
            g.setColour (Theme::rec); g.drawRoundedRectangle (h, 2.0f, 1.0f);
        }
    }
    if (count)
    {
        g.setColour (Theme::rec);
        g.setFont (Skin::font (13.0f, true));
        g.drawText (Theme::label ("COUNT-IN"), tape, juce::Justification::centred);
    }
    if (! Theme::soft()) { g.setColour (juce::Colours::black.withAlpha (0.25f)); g.drawRect (tape, 1.0f); }
}

double RiffProgress::beatAt (float x, bool roundUp) const
{
    const auto& rf = st.riff();
    const int beats = rf.bars * rf.beatsPerBar;
    const auto tape = tapeArea();
    const double b = juce::jlimit (0.0, (double) beats, (double) (x - tape.getX()) / tape.getWidth() * beats);
    return roundUp ? std::ceil (b) : std::floor (b);
}

void RiffProgress::mouseDown (const juce::MouseEvent& e)
{
    drag = Drag::none;
    if (st.engine.isRecording() || ! tapeArea().expanded (4, 0).contains (e.position)) return;
    dragging = false;
    drag = hitTest (e.position.x);
    dragStart = beatAt ((float) e.x, false);
    grabFrom = st.punch.fromBeat; grabTo = st.punch.toBeat;
}

void RiffProgress::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == Drag::none || st.engine.isRecording() || e.getDistanceFromDragStart() < 4) return;
    dragging = true;
    const auto& rf = st.riff();
    const double beats = rf.bars * rf.beatsPerBar;
    if (drag == Drag::make)
    {
        const double here = beatAt ((float) e.x, e.x > e.getMouseDownX());
        st.punch = { st.selRiff, juce::jmin (dragStart, here), juce::jmax (dragStart + (here > dragStart ? 0 : 1), here) };
    }
    else if (drag == Drag::from) st.punch.fromBeat = juce::jlimit (0.0, grabTo - 1.0, std::round (beatAt ((float) e.x, false) + 0.0));
    else if (drag == Drag::to)   st.punch.toBeat = juce::jlimit (grabFrom + 1.0, beats, beatAt ((float) e.x, true));
    else if (drag == Drag::move)
    {
        const double len = grabTo - grabFrom;
        const double shift = std::round (beatAt ((float) e.x, false) - dragStart);
        st.punch.fromBeat = juce::jlimit (0.0, beats - len, grabFrom + shift);
        st.punch.toBeat = st.punch.fromBeat + len;
    }
    if (st.punch.toBeat <= st.punch.fromBeat) st.punch.toBeat = st.punch.fromBeat + 1;
    refresh();
    if (auto* p = getParentComponent()) p->repaint();
}

void RiffProgress::mouseUp (const juce::MouseEvent&)
{
    if (st.engine.isRecording()) return;
    if (dragging) st.say ("Punch-in set: " + punchText() + " (CLEAR to record the whole riff again)");
    dragging = false;
    drag = Drag::none;
    refresh();
}

juce::String RiffProgress::getTooltip()
{
    return st.punch.activeFor (st.selRiff) ? "Recording replaces the red beats only (punch-in). Drag its edges to resize it or its middle to move it; CLEAR clears it."
                                           : "Drag across the tape to set a punch-in: recording then replaces just those beats of the armed layer";
}
