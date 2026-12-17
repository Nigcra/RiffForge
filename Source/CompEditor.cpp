#include "CompEditor.h"

namespace
{
constexpr int kHeadW = 150, kRowH = 46, kCompH = 54, kTopH = 46, kRulerH = 18, kFootH = 58, kPeakBin = 256;
}

std::vector<CompEditor::Source> CompEditor::findSources (const AppState& st, const juce::String& riffId, int layer, juce::int64& length, double& sampleRate)
{
    std::vector<Source> out;
    const auto* r = st.project.findRiff (riffId);
    if (r == nullptr || layer < 0 || layer >= (int) r->takes.size()) return out;
    const auto& p = st.project;
    const auto current = r->takes[(size_t) layer];
    auto takeOf = [&] (const juce::String& id) -> const Take* { auto it = p.takes.find (id); return it != p.takes.end() && it->second.audio != nullptr ? &it->second : nullptr; };
    const Take* cur = takeOf (current);
    if (cur == nullptr) return out;
    length = cur->audio->getNumSamples();
    sampleRate = cur->sampleRate;
    auto fits = [&] (const Take* t) { return t != nullptr && t->audio->getNumSamples() == length && std::abs (t->sampleRate - sampleRate) < 0.5; };
    auto add = [&] (const juce::String& id, const juce::String& label)
    {
        if (id.isEmpty() || std::any_of (out.begin(), out.end(), [&] (const Source& s) { return s.takeId == id; })) return;
        if (! fits (takeOf (id))) return;
        out.push_back ({ id, label, {} });
    };
    const auto base = p.tracks[(size_t) layer].name;
    // the layer's own take, or the takes its comp is made of
    if (auto c = p.comps.find (current); c != p.comps.end())
    {
        int n = 0;
        for (auto& pc : c->second)
        {
            juce::String label;
            for (int t = 0; t < (int) r->takes.size() && t < p.numTracks(); ++t) if (r->takes[(size_t) t] == pc.take) label = p.tracks[(size_t) t].name;
            add (pc.take, label.isNotEmpty() ? label : base + " (comped take " + juce::String (++n) + ")");
        }
    }
    else add (current, base);
    // the loop takes of this layer ("<layer> Take 2"...), then any other layer of the riff
    for (int pass = 0; pass < 2; ++pass)
        for (int t = 0; t < (int) r->takes.size() && t < p.numTracks(); ++t)
        {
            if (t == layer) continue;
            const bool isTake = p.tracks[(size_t) t].name.startsWith (base + " Take ");
            if ((pass == 0) == isTake) add (r->takes[(size_t) t], p.tracks[(size_t) t].name);
        }
    return out;
}

bool CompEditor::hasTakes (const AppState& st, const juce::String& riffId, int layer)
{
    const auto* r = st.project.findRiff (riffId);
    if (r == nullptr || layer < 0 || layer >= (int) r->takes.size() || layer >= st.project.numTracks() || r->takes[(size_t) layer].isEmpty()) return false;
    if (st.project.comps.count (r->takes[(size_t) layer])) return true;
    const auto base = st.project.tracks[(size_t) layer].name + " Take ";
    for (int t = 0; t < (int) r->takes.size() && t < st.project.numTracks(); ++t)
        if (t != layer && r->takes[(size_t) t].isNotEmpty() && st.project.tracks[(size_t) t].name.startsWith (base)) return candidateCount (st, riffId, layer) >= 2;
    return false;
}

int CompEditor::candidateCount (const AppState& st, const juce::String& riffId, int layer)
{
    juce::int64 len = 0; double sr = 0;
    return (int) findSources (st, riffId, layer, len, sr).size();
}

std::vector<std::pair<float, float>> CompEditor::peaksOf (const juce::AudioBuffer<float>& b)
{
    std::vector<std::pair<float, float>> v;
    const int n = b.getNumSamples();
    const float* L = b.getReadPointer (0);
    const float* R = b.getReadPointer (b.getNumChannels() > 1 ? 1 : 0);
    v.reserve ((size_t) (n / kPeakBin + 1));
    for (int i = 0; i < n; i += kPeakBin)
    {
        float mn = 0, mx = 0;
        for (int k = i; k < juce::jmin (n, i + kPeakBin); ++k) { const float x = (L[k] + R[k]) * 0.5f; mn = juce::jmin (mn, x); mx = juce::jmax (mx, x); }
        v.push_back ({ mn, mx });
    }
    return v;
}

CompEditor::CompEditor (AppState& s, const juce::String& rid, int l) : st (s), riffId (rid), layer (l)
{
    auto* r = st.project.findRiff (riffId);
    jassert (r != nullptr);
    original = r->takes[(size_t) layer];
    layerName = st.project.tracks[(size_t) layer].name;
    bars = r->bars; beatsPerBar = r->beatsPerBar;
    sources = findSources (st, riffId, layer, length, sr);
    for (auto& src : sources) src.peaks = peaksOf (*st.project.takes[src.takeId].audio);
    if (auto c = st.project.comps.find (original); c != st.project.comps.end()) pieces = c->second;
    else if (! sources.empty()) pieces = { { sources.front().takeId, 0, length } };

    title.setText ("COMP TAKES:  " + layerName.toUpperCase() + "  IN  " + r->name.toUpperCase(), juce::dontSendNotification);
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, Theme::text);
    hint.setText (juce::String (juce::CharPointer_UTF8 ("Click or drag across a take to use it there. A take's play button lets you hear it on its own; "
                                                        "COMP's goes back to the comp.\n"
                                                        "Keys: \xe2\x86\x90 \xe2\x86\x92 move, Shift stretches, \xe2\x86\x91 \xe2\x86\x93 or 1-9 pick the take, "
                                                        "Shift+1-9 hears one take, S snap, Space plays, Enter keeps, Esc cancels.")), juce::dontSendNotification);
    hint.setJustificationType (juce::Justification::topLeft);
    hint.setMinimumHorizontalScale (1.0f);
    hint.setFont (juce::FontOptions (12.5f));
    hint.setColour (juce::Label::textColourId, Theme::muted);
    snap.addItem ("SNAP: BARS", 1); snap.addItem ("SNAP: BEATS", 2); snap.addItem ("SNAP: 8THS", 3);
    snap.setSelectedId (2, juce::dontSendNotification);
    snap.getProperties().set ("lcd", true);
    snap.onChange = [this] { const auto c = cellSamples(); anchor = head = cursorFrom / c * c; setCursor (anchor, anchor + c); };
    playBtn.setClickingTogglesState (true);
    playBtn.setTooltip ("Loop the riff with the comp on " + layerName);
    playBtn.onClick = [this]
    {
        if (playBtn.getToggleState()) st.engine.play (PlayMode::loop, riffId);
        else st.engine.stop();
    };
    keepBtn.getProperties().set ("bold", true);
    keepBtn.setTooltip ("Keep this comp on " + layerName + ". The takes are kept too, so you can comp it again later.");
    keepBtn.onClick = [this] { keep(); close(); };
    cancelBtn.setTooltip ("Put " + layerName + " back as it was");
    cancelBtn.onClick = [this] { cancel(); };
    for (auto* c : std::initializer_list<juce::Component*> { &title, &hint, &playBtn, &snap, &keepBtn, &cancelBtn }) addAndMakeVisible (c);

    const int rows = (int) sources.size();
    setSize (juce::jlimit (640, 1100, 260 + bars * beatsPerBar * 40), kTopH + kRulerH + kCompH + 8 + rows * kRowH + kFootH);
    apply();
    setWantsKeyboardFocus (true);
    for (auto* b : { &playBtn, &keepBtn, &cancelBtn }) b->setWantsKeyboardFocus (false);
    snap.setWantsKeyboardFocus (false);
    setCursor (0, cellSamples());
    startTimerHz (30);
}

void CompEditor::parentHierarchyChanged()
{
    // the keys work as soon as the box is open
    juce::Timer::callAfterDelay (50, [sp = juce::Component::SafePointer<CompEditor> (this)] { if (sp != nullptr && sp->isShowing()) sp->grabKeyboardFocus(); });
}

void CompEditor::setCursor (juce::int64 from, juce::int64 to)
{
    const auto cell = cellSamples();
    from = juce::jlimit<juce::int64> (0, std::max<juce::int64> (0, length - 1), from / cell * cell);
    to = juce::jlimit<juce::int64> (from + 1, length, to);
    if (to + cell > length) to = length;                 // the last cell runs to the end
    else to = juce::jmax (from + cell, (to + cell - 1) / cell * cell);
    cursorFrom = from; cursorTo = to;
    repaint();
}

int CompEditor::sourceAt (juce::int64 s) const
{
    for (auto& pc : pieces)
        if (s >= pc.start && s < pc.end)
            for (int i = 0; i < (int) sources.size(); ++i)
                if (sources[(size_t) i].takeId == pc.take) return i;
    return 0;
}

juce::String CompEditor::layerTakeForTesting() const
{
    const auto* r = st.project.findRiff (riffId);
    return r != nullptr && layer < (int) r->takes.size() ? r->takes[(size_t) layer] : juce::String();
}

void CompEditor::listen (int source)
{
    auto* r = st.project.findRiff (riffId);
    if (r == nullptr || layer >= (int) r->takes.size()) return;
    if (source < 0 || source >= (int) sources.size() || source == listening) { backToComp(); return; }
    listening = source;
    r->takes[(size_t) layer] = sources[(size_t) source].takeId;
    st.changed (R_EDITOR | R_RIFFS);
    if (! playBtn.getToggleState()) playBtn.triggerClick();   // start looping so you hear it
    repaint();
}

void CompEditor::backToComp()
{
    if (listening < 0) return;
    listening = -1;
    if (auto* r = st.project.findRiff (riffId); r != nullptr && layer < (int) r->takes.size() && working.isNotEmpty())
    {
        r->takes[(size_t) layer] = working;
        st.changed (R_EDITOR | R_RIFFS);
    }
    repaint();
}

juce::Rectangle<int> CompEditor::listenButton (int row) const
{
    auto lane = laneBounds (row);
    return juce::Rectangle<int> (lane.getX() + kHeadW - 36, lane.getCentreY() - 12, 26, 24);
}

void CompEditor::useSource (int source)
{
    if (source < 0 || source >= (int) sources.size() || cursorTo <= cursorFrom) return;
    pieces = Comp::assign (pieces, sources[(size_t) source].takeId, cursorFrom, cursorTo);
    apply();
}

bool CompEditor::keyPressed (const juce::KeyPress& k)
{
    const auto cell = cellSamples();
    const int code = k.getKeyCode();
    const bool shift = k.getModifiers().isShiftDown();
    auto lastCell = [&] { return (length - 1) / cell * cell; };
    if (code == juce::KeyPress::leftKey || code == juce::KeyPress::rightKey)
    {
        // the moving end steps a cell; without Shift the stretch collapses onto it
        head = juce::jlimit<juce::int64> (0, lastCell(), head + (code == juce::KeyPress::rightKey ? cell : -cell));
        if (! shift) anchor = head;
        setCursor (std::min (anchor, head), std::max (anchor, head) + cell);
        return true;
    }
    if (code == juce::KeyPress::homeKey) { head = 0; if (! shift) anchor = 0; setCursor (std::min (anchor, head), std::max (anchor, head) + cell); return true; }
    if (code == juce::KeyPress::endKey) { head = lastCell(); if (! shift) anchor = head; setCursor (std::min (anchor, head), std::max (anchor, head) + cell); return true; }
    if (code == juce::KeyPress::upKey || code == juce::KeyPress::downKey)
    {
        const int now = sourceAt (cursorFrom);
        useSource (juce::jlimit (0, (int) sources.size() - 1, now + (code == juce::KeyPress::upKey ? -1 : 1)));
        return true;
    }
    {   // Shift+1-9 hears that take on its own (Shift+1 can arrive as '!' and so on)
        const int shifted = juce::String ("!@#$%^&*(").indexOfChar ((juce::juce_wchar) code);
        if (shifted >= 0 || (shift && code >= '1' && code <= '9')) { listen (shifted >= 0 ? shifted : code - '1'); return true; }
    }
    if (code >= '1' && code <= '9') { useSource (code - '1'); return true; }
    if (code == 'S' || code == 's') { snap.setSelectedId (snap.getSelectedId() % 3 + 1); return true; }
    if (code == juce::KeyPress::spaceKey) { if (listening >= 0) backToComp(); else playBtn.triggerClick(); return true; }
    if (code == juce::KeyPress::returnKey) { keep(); close(); return true; }
    if (code == juce::KeyPress::escapeKey) { cancel(); return true; }
    return false;
}

juce::String CompEditor::compText() const
{
    juce::StringArray cells;
    const auto cell = cellSamples();
    for (juce::int64 s = 0; s < length; s += cell) cells.add (juce::String (sourceAt (s)));
    return cells.joinIntoString (" ");
}

CompEditor::~CompEditor()
{
    stopTimer();
    if (! done) keep();   // clicking outside the box keeps the comp
}

void CompEditor::apply()
{
    auto* r = st.project.findRiff (riffId);
    if (r == nullptr) return;
    Take out; juce::String err;
    if (! Comp::render (st.project.takes, pieces, length, out, err)) { st.say ("Couldn't comp: " + err); return; }
    listening = -1;   // editing the comp: hear the comp again
    // a new id each time, so the layer's waveform is redrawn
    const auto prev = working;
    working = newId();
    st.project.takes[working] = out;
    st.project.comps[working] = pieces;
    r->takes[(size_t) layer] = working;
    if (prev.isNotEmpty() && prev != original) { st.project.takes.erase (prev); st.project.comps.erase (prev); }
    compPeaks = peaksOf (*out.audio);
    st.changed (R_EDITOR | R_RIFFS);
    repaint();
}

void CompEditor::keep()
{
    if (done) return;
    backToComp();
    done = true;
    auto* r = st.project.findRiff (riffId);
    if (r == nullptr) return;
    // nothing changed: leave the layer as it was
    const auto origComp = st.project.comps.find (original);
    const bool unchanged = (origComp != st.project.comps.end() && origComp->second == pieces)
                        || (origComp == st.project.comps.end() && pieces.size() == 1 && pieces[0].take == original && pieces[0].start == 0 && pieces[0].end == length);
    if (unchanged)
    {
        r->takes[(size_t) layer] = original;
        if (working != original) { st.project.takes.erase (working); st.project.comps.erase (working); }
        st.changed (R_EDITOR | R_RIFFS);
        return;
    }
    std::set<juce::String> used;
    for (auto& pc : pieces) used.insert (pc.take);
    const auto rid = riffId, orig = original;
    const int l = layer;
    auto& state = st;
    if (st.toast)
        st.toast ("Comped " + layerName + " from " + juce::String ((int) used.size()) + (used.size() == 1 ? " take" : " takes"), "Undo", [&state, rid, l, orig]
        {
            if (auto* rr = state.project.findRiff (rid); rr != nullptr && l < (int) rr->takes.size())
            {
                rr->takes[(size_t) l] = orig;
                state.changed (R_EDITOR | R_RIFFS);
            }
        });
}

void CompEditor::cancel()
{
    if (done) return;
    listening = -1;   // the layer goes back to the original below
    done = true;
    if (auto* r = st.project.findRiff (riffId))
    {
        r->takes[(size_t) layer] = original;
        if (working.isNotEmpty() && working != original) { st.project.takes.erase (working); st.project.comps.erase (working); }
        st.changed (R_EDITOR | R_RIFFS);
    }
    close();
}

void CompEditor::close()
{
    if (playBtn.getToggleState()) st.engine.stop();
    if (auto* box = findParentComponentOfClass<juce::CallOutBox>()) box->dismiss();
}

void CompEditor::timerCallback()
{
    const auto pos = st.engine.getPosition();
    const double ph = pos.playing && pos.riffId == riffId ? pos.progress : -1;
    if (playBtn.getToggleState() != (pos.playing && pos.riffId == riffId)) playBtn.setToggleState (pos.playing && pos.riffId == riffId, juce::dontSendNotification);
    if (ph != playhead) { playhead = ph; repaint (laneArea()); }
}

juce::Rectangle<int> CompEditor::laneArea() const
{
    return getLocalBounds().withTrimmedTop (kTopH).withTrimmedBottom (kFootH).reduced (12, 0);
}

juce::Rectangle<int> CompEditor::laneBounds (int row) const
{
    auto a = laneArea().withTrimmedTop (kRulerH);
    if (row < 0) return a.removeFromTop (kCompH);
    a.removeFromTop (kCompH + 8);
    return a.withY (a.getY() + row * kRowH).withHeight (kRowH - 4);
}

juce::int64 CompEditor::cellSamples() const
{
    const int beats = bars * beatsPerBar;
    const int perBeat = snap.getSelectedId() == 3 ? 2 : 1;
    const int cells = snap.getSelectedId() == 1 ? bars : beats * perBeat;
    return std::max<juce::int64> (1, length / juce::jmax (1, cells));
}

juce::int64 CompEditor::xToSample (int x) const
{
    const auto a = laneArea().withTrimmedLeft (kHeadW);
    return juce::jlimit<juce::int64> (0, length, (juce::int64) ((double) (x - a.getX()) / a.getWidth() * length));
}

int CompEditor::sampleToX (juce::int64 s) const
{
    const auto a = laneArea().withTrimmedLeft (kHeadW);
    return a.getX() + (int) std::lround ((double) s / std::max<juce::int64> (1, length) * a.getWidth());
}

void CompEditor::paintWave (juce::Graphics& g, juce::Rectangle<int> body, const std::vector<std::pair<float, float>>& peaks, juce::Colour c) const
{
    if (peaks.empty()) return;
    g.setColour (c);
    const float mid = (float) body.getCentreY(), half = body.getHeight() / 2.0f - 3;
    const double binsPerPx = (double) peaks.size() / body.getWidth();
    for (int x = 0; x < body.getWidth(); ++x)
    {
        const size_t a = (size_t) (x * binsPerPx), b = juce::jmax (a + 1, (size_t) ((x + 1) * binsPerPx));
        float mn = 0, mx = 0;
        for (size_t k = a; k < b && k < peaks.size(); ++k) { mn = juce::jmin (mn, peaks[k].first); mx = juce::jmax (mx, peaks[k].second); }
        const float y1 = mid - juce::jmin (1.0f, mx * 1.3f) * half, y2 = mid - juce::jmax (-1.0f, mn * 1.3f) * half;
        g.fillRect ((float) body.getX() + x, y1, 1.0f, juce::jmax (1.0f, y2 - y1));
    }
}

void CompEditor::paintListen (juce::Graphics& g, int row, bool on, juce::Colour col) const
{
    // a play button: lit for what you hear now (a take on its own, or the comp)
    const auto b = listenButton (row).toFloat();
    g.setColour (on ? col.withAlpha (0.9f) : Theme::bg.withAlpha (0.6f));
    g.fillRoundedRectangle (b, 4);
    g.setColour (on ? Theme::panel : Theme::text.withAlpha (0.7f));
    g.drawRoundedRectangle (b.reduced (0.5f), 4, 1);
    juce::Path tri;
    const auto c = b.getCentre();
    tri.addTriangle (c.x - 4, c.y - 6, c.x - 4, c.y + 6, c.x + 6, c.y);
    g.fillPath (tri);
}

void CompEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    auto area = laneArea();
    auto body = area.withTrimmedLeft (kHeadW);
    // ruler: bar numbers and beat ticks
    auto ruler = body.withHeight (kRulerH);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (int b = 0; b < bars * beatsPerBar; ++b)
    {
        const int x = sampleToX (length * b / (bars * beatsPerBar));
        const bool barLine = b % beatsPerBar == 0;
        g.setColour (Theme::text.withAlpha (barLine ? 0.7f : 0.3f));
        g.fillRect (x, ruler.getBottom() - (barLine ? 10 : 5), 1, barLine ? 10 : 5);
        if (barLine) g.drawText (juce::String (b / beatsPerBar + 1), x + 3, ruler.getY(), 30, kRulerH - 4, juce::Justification::centredLeft);
    }
    auto colourOf = [&] (const juce::String& take)
    {
        for (int i = 0; i < (int) sources.size(); ++i) if (sources[(size_t) i].takeId == take) return Theme::trackColour (i);
        return Theme::muted;
    };
    // the comp: coloured by the take each part comes from
    {
        auto lane = laneBounds (-1);
        g.setColour (Theme::text);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText ("COMP", lane.withWidth (kHeadW - 10), juce::Justification::centredLeft);
        paintListen (g, -1, listening < 0, Theme::text);
        auto wb = lane.withTrimmedLeft (kHeadW);
        g.setColour (Theme::bg.withAlpha (0.6f)); g.fillRoundedRectangle (wb.toFloat(), 4);
        for (auto& pc : pieces)
        {
            const int x0 = sampleToX (pc.start), x1 = sampleToX (pc.end);
            g.setColour (colourOf (pc.take).withAlpha (0.28f));
            g.fillRect (x0, wb.getY(), x1 - x0, wb.getHeight());
            g.setColour (colourOf (pc.take));
            g.fillRect (x0, wb.getBottom() - 4, x1 - x0, 4);
        }
        paintWave (g, wb, compPeaks, Theme::text.withAlpha (0.85f));
    }
    // the takes: the parts the comp uses are lit
    const auto cell = cellSamples();
    for (int i = 0; i < (int) sources.size(); ++i)
    {
        auto lane = laneBounds (i);
        const auto& src = sources[(size_t) i];
        const auto col = Theme::trackColour (i);
        g.setColour (col); g.fillRoundedRectangle (lane.withWidth (6).toFloat().reduced (0, 4), 2);
        g.setColour (Theme::text.withAlpha (0.9f));
        g.setFont (juce::FontOptions (12.5f));
        g.drawText (src.label, lane.withWidth (kHeadW - 44).withTrimmedLeft (12), juce::Justification::centredLeft, true);
        paintListen (g, i, listening == i, col);
        if (listening == i) { g.setColour (col); g.drawRoundedRectangle (lane.toFloat().reduced (0.5f), 4, 2); }
        auto wb = lane.withTrimmedLeft (kHeadW);
        g.setColour (Theme::bg.withAlpha (0.5f)); g.fillRoundedRectangle (wb.toFloat(), 4);
        for (auto& pc : pieces)
            if (pc.take == src.takeId)
            {
                g.setColour (col.withAlpha (0.22f));
                g.fillRect (sampleToX (pc.start), wb.getY(), sampleToX (pc.end) - sampleToX (pc.start), wb.getHeight());
            }
        paintWave (g, wb, src.peaks, col.withAlpha (0.45f));
        // the used parts' waveform in full colour
        for (auto& pc : pieces)
            if (pc.take == src.takeId)
            {
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (juce::Rectangle<int> (sampleToX (pc.start), wb.getY(), sampleToX (pc.end) - sampleToX (pc.start), wb.getHeight()));
                paintWave (g, wb, src.peaks, col);
            }
        // grid
        g.setColour (Theme::text.withAlpha (0.08f));
        for (juce::int64 s = cell; s < length; s += cell) g.fillRect (sampleToX (s), wb.getY(), 1, wb.getHeight());
        // the drag in progress
        if (dragRow == i)
        {
            const auto a = std::min (dragFrom, dragTo), b = std::max (dragFrom, dragTo);
            g.setColour (Theme::accent.withAlpha (0.25f));
            g.fillRect (sampleToX (a), wb.getY(), sampleToX (b) - sampleToX (a), wb.getHeight());
            g.setColour (Theme::accent);
            g.drawRect (sampleToX (a), wb.getY(), sampleToX (b) - sampleToX (a), wb.getHeight(), 2);
        }
    }
    // the keyboard cursor, across the comp and every take; the take it uses there is outlined
    if (cursorTo > cursorFrom)
    {
        const int x0 = sampleToX (cursorFrom), x1 = sampleToX (cursorTo);
        const auto top = laneBounds (-1).getY(), bottom = sources.empty() ? laneBounds (-1).getBottom() : laneBounds ((int) sources.size() - 1).getBottom();
        const bool keys = hasKeyboardFocus (false);
        g.setColour (Theme::accent.withAlpha (keys ? 0.10f : 0.05f));
        g.fillRect (x0, top, x1 - x0, bottom - top);
        g.setColour (Theme::accent.withAlpha (keys ? 0.9f : 0.35f));
        g.drawRect (x0, top, x1 - x0, bottom - top, 1);
        if (! sources.empty())
        {
            auto lane = laneBounds (sourceAt (cursorFrom));
            g.drawRect (juce::Rectangle<int> (x0, lane.getY(), x1 - x0, lane.getHeight()), keys ? 2 : 1);
        }
    }
    if (playhead >= 0)
    {
        const int x = body.getX() + (int) (playhead * body.getWidth());
        g.setColour (Theme::accent);
        g.fillRect (x - 1, area.getY() + kRulerH, 2, area.getHeight() - kRulerH);
    }
}

void CompEditor::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    auto top = r.removeFromTop (kTopH).reduced (0, 8);
    cancelBtn.setBounds (top.removeFromRight (90)); top.removeFromRight (6);
    keepBtn.setBounds (top.removeFromRight (90)); top.removeFromRight (12);
    snap.setBounds (top.removeFromRight (130)); top.removeFromRight (6);
    playBtn.setBounds (top.removeFromRight (80)); top.removeFromRight (12);
    title.setBounds (top);
    hint.setBounds (r.removeFromBottom (kFootH).reduced (0, 10));
}

void CompEditor::mouseDown (const juce::MouseEvent& e)
{
    dragRow = -1;
    for (int i = -1; i < (int) sources.size(); ++i)
        if (listenButton (i).contains (e.getPosition()))
        {
            if (i < 0 && listening < 0) playBtn.triggerClick();   // COMP's button plays or stops the comp
            else listen (i == listening ? -1 : i);
            return;
        }
    for (int i = 0; i < (int) sources.size(); ++i)
        if (laneBounds (i).withTrimmedLeft (kHeadW).contains (e.getPosition())) dragRow = i;
    if (dragRow < 0) return;
    const auto cell = cellSamples();
    const auto s = xToSample (e.x);
    dragFrom = s / cell * cell;
    dragTo = juce::jmin (length, dragFrom + cell);
    repaint();
}

void CompEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragRow < 0) return;
    const auto cell = cellSamples();
    const auto start = xToSample (e.getMouseDownX()) / cell * cell;
    const auto s = xToSample (e.x);
    if (s >= start) { dragFrom = start; dragTo = juce::jmin (length, (s / cell + 1) * cell); }
    else { dragFrom = juce::jmin (length, start + cell); dragTo = s / cell * cell; }
    repaint();
}

void CompEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragRow < 0) return;
    const auto a = std::min (dragFrom, dragTo), b = std::max (dragFrom, dragTo);
    // the last cell runs to the end of the riff (cells don't always divide it exactly)
    const auto end = b + cellSamples() > length ? length : b;
    pieces = Comp::assign (pieces, sources[(size_t) dragRow].takeId, a, end);
    dragRow = -1;
    const auto cl = cellSamples();
    anchor = a / cl * cl; head = juce::jmax (anchor, (end - 1) / cl * cl);
    setCursor (a, end);   // (the keys carry on from where you clicked)
    apply();
    grabKeyboardFocus();
}

void CompEditor::chooseForTesting (int source, double fromSeconds, double toSeconds)
{
    pieces = Comp::assign (pieces, sources[(size_t) source].takeId, (juce::int64) (fromSeconds * sr), juce::jmin (length, (juce::int64) (toSeconds * sr)));
    apply();
}
