#include "RiffImportDialogs.h"
#include "Widgets.h"

namespace
{
constexpr int kPad = 18;
juce::Colour dialogBg() { return Theme::modern() ? Theme::bg : juce::Colour (0xff23252e); }
juce::Colour cardBg() { return Theme::panel2.withAlpha (0.55f); }

void arrow (juce::Graphics& g, juce::Point<float> a, juce::Point<float> b, juce::Colour c, float w = 1.6f)
{
    juce::Path p;
    p.startNewSubPath (a);
    const auto mid = (a.x + b.x) / 2;
    p.cubicTo ({ mid, a.y }, { mid, b.y }, b);
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path head;
    head.addTriangle (b.x, b.y, b.x - 6, b.y - 3.5f, b.x - 6, b.y + 3.5f);
    g.fillPath (head);
}

// a song: a page with a folded corner and its arrangement as a strip of coloured blocks
void songPage (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<juce::Colour>& blocks)
{
    const float fold = juce::jmin (r.getWidth(), r.getHeight()) * 0.22f;
    juce::Path page;
    page.startNewSubPath (r.getX(), r.getY());
    page.lineTo (r.getRight() - fold, r.getY());
    page.lineTo (r.getRight(), r.getY() + fold);
    page.lineTo (r.getRight(), r.getBottom());
    page.lineTo (r.getX(), r.getBottom());
    page.closeSubPath();
    g.setColour (Theme::screen.brighter (0.08f)); g.fillPath (page);
    g.setColour (Theme::line.brighter (0.3f)); g.strokePath (page, juce::PathStrokeType (1.2f));
    juce::Path corner;
    corner.addTriangle (r.getRight() - fold, r.getY(), r.getRight() - fold, r.getY() + fold, r.getRight(), r.getY() + fold);
    g.fillPath (corner);
    // the arrangement
    auto strip = r.reduced (r.getWidth() * 0.12f, 0).withHeight (r.getHeight() * 0.2f).withCentre ({ r.getCentreX(), r.getY() + r.getHeight() * 0.62f });
    const float w = strip.getWidth() / (float) juce::jmax (1, (int) blocks.size());   // (int: jmax on size_t trips JUCE's SIMD overloads on macOS)
    for (size_t i = 0; i < blocks.size(); ++i)
    {
        g.setColour (blocks[i]);
        g.fillRoundedRectangle (strip.getX() + w * (float) i + 0.6f, strip.getY(), w - 1.2f, strip.getHeight(), 1.5f);
    }
    // a couple of text lines above it
    g.setColour (Theme::muted.withAlpha (0.6f));
    g.fillRoundedRectangle (strip.getX(), r.getY() + r.getHeight() * 0.22f, strip.getWidth() * 0.55f, 2.5f, 1.2f);
    g.fillRoundedRectangle (strip.getX(), r.getY() + r.getHeight() * 0.33f, strip.getWidth() * 0.8f, 2.5f, 1.2f);
}

void tag (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Colour c)
{
    g.setColour (c.withAlpha (0.2f)); g.fillRoundedRectangle (r, r.getHeight() / 2);
    g.setColour (c); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() / 2, 1.0f);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold).withKerningFactor (0.1f));
    g.drawText (text, r, juce::Justification::centred);
}
}

// ---------------------------------------------------------------- the drawings
void RiffImportChoice::drawRiffChip (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    g.setColour (c); g.fillRoundedRectangle (r, 3.0f);
    // a little waveform on it
    juce::Path wave;
    const float mid = r.getCentreY(), amp = r.getHeight() * 0.28f;
    const auto inner = r.reduced (r.getWidth() * 0.1f, 0);
    for (int i = 0; i <= 24; ++i)
    {
        const float x = inner.getX() + inner.getWidth() * (float) i / 24.0f;
        const float y = mid + amp * std::sin ((float) i * 1.3f) * (0.45f + 0.55f * std::abs (std::sin ((float) i * 0.37f)));
        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
    }
    g.setColour (Theme::textOn (c).withAlpha (0.55f));
    g.strokePath (wave, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void RiffImportChoice::drawTogether (juce::Graphics& g, juce::Rectangle<float> r, int riffs)
{
    const int shown = juce::jlimit (1, 4, riffs);
    auto left = r.removeFromLeft (r.getWidth() * 0.34f);
    const float chipH = juce::jmin (18.0f, left.getHeight() / (float) shown - 6.0f);
    const float gap = (left.getHeight() - chipH * (float) shown) / (float) (shown + 1);
    auto page = r.withTrimmedLeft (r.getWidth() * 0.32f).reduced (0, r.getHeight() * 0.04f);
    page = page.withSizeKeepingCentre (juce::jmin (page.getWidth(), page.getHeight() * 0.95f), page.getHeight());
    std::vector<juce::Colour> blocks;
    for (int i = 0; i < shown; ++i)
    {
        const auto chip = juce::Rectangle<float> (left.getX(), left.getY() + gap + (chipH + gap) * (float) i, left.getWidth(), chipH);
        const auto c = Theme::trackColour (i % 6);
        blocks.push_back (c);
        drawRiffChip (g, chip, c);
        arrow (g, { chip.getRight() + 4, chip.getCentreY() }, { page.getX() - 3, page.getY() + page.getHeight() * 0.72f }, Theme::muted.withAlpha (0.8f));
    }
    if (riffs > shown) blocks.push_back (Theme::trackColour (shown % 6));
    songPage (g, page, blocks);
    if (riffs > shown)
    {
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("+" + juce::String (riffs - shown), left.withY (left.getBottom() - 2).withHeight (14), juce::Justification::centred);
    }
}

void RiffImportChoice::drawEach (juce::Graphics& g, juce::Rectangle<float> r, int riffs)
{
    const int shown = juce::jlimit (1, 3, riffs);
    const float rowH = r.getHeight() / (float) shown;
    for (int i = 0; i < shown; ++i)
    {
        auto row = juce::Rectangle<float> (r.getX(), r.getY() + rowH * (float) i, r.getWidth(), rowH).reduced (0, 3);
        const auto c = Theme::trackColour (i % 6);
        const auto chip = row.removeFromLeft (r.getWidth() * 0.34f).withSizeKeepingCentre (r.getWidth() * 0.34f, juce::jmin (18.0f, row.getHeight() * 0.6f));
        drawRiffChip (g, chip, c);
        auto page = row.removeFromRight (row.getHeight() * 0.8f);
        arrow (g, { chip.getRight() + 4, chip.getCentreY() }, { page.getX() - 3, chip.getCentreY() }, Theme::muted.withAlpha (0.8f));
        songPage (g, page, { c });
    }
    if (riffs > shown)
    {
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText ("+" + juce::String (riffs - shown), r.withY (r.getBottom() - 2).withHeight (14).withWidth (r.getWidth() * 0.34f), juce::Justification::centred);
    }
}

// ---------------------------------------------------------------- the choice
struct RiffImportChoice::Card : juce::Button
{
    Card (bool isTogether, int riffs, juce::String head, juce::String text, juce::String footer, bool isDefault)
        : juce::Button (head), together (isTogether), n (riffs), title (std::move (head)), body (std::move (text)), foot (std::move (footer)), def (isDefault)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (true);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.5f);
        g.setColour (cardBg().brighter (over ? 0.12f : 0.0f).darker (down ? 0.1f : 0.0f));
        g.fillRoundedRectangle (r, 8);
        g.setColour (over || hasKeyboardFocus (false) ? Theme::accent : Theme::line);
        g.drawRoundedRectangle (r, 8, over || hasKeyboardFocus (false) ? 2.0f : 1.0f);
        auto in = r.reduced (16, 14);
        auto pic = in.removeFromTop (104);
        if (together) RiffImportChoice::drawTogether (g, pic.reduced (8, 0), n);
        else RiffImportChoice::drawEach (g, pic.reduced (8, 0), n);
        in.removeFromTop (12);
        g.setColour (Theme::text);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (title, in.removeFromTop (24), juce::Justification::centredLeft);
        g.setColour (Theme::muted);
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (body, in.removeFromTop (52).toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
        auto f = in.removeFromBottom (20);
        juce::GlyphArrangement ga;
        ga.addLineOfText (juce::FontOptions (10.0f, juce::Font::bold), foot, 0, 0);
        tag (g, f.removeFromLeft (ga.getBoundingBox (0, -1, true).getWidth() * 1.15f + 26), foot, together ? Theme::accent : juce::Colour (0xff6fb6ff));
        if (def)
        {
            g.setColour (Theme::muted.withAlpha (0.8f));
            g.setFont (juce::FontOptions (10.5f));
            g.drawText ("Enter", f, juce::Justification::centredRight);
        }
    }
    bool together;
    int n;
    juce::String title, body, foot;
    bool def;
};

RiffImportChoice::RiffImportChoice (juce::StringArray riffFiles, const juce::String& songName, bool songOpens, int otherSongs)
    : files (std::move (riffFiles)), song (songName)
{
    const int n = files.size();
    const auto ns = juce::String (n);
    together = std::make_unique<Card> (true, n, "One song",
                                       song.isNotEmpty() ? "All " + ns + " riffs in one song called \"" + song + "\", in file name order. Each keeps its own tempo, layers and drums."
                                                         : juce::String ("The riffs in each folder make one song, named after the folder, in file name order. Each keeps its own tempo, layers and drums."),
                                       songOpens ? "OPENS NOW" : "SAVED IN FROM RIFFWORKS", true);
    each = std::make_unique<Card> (false, n, "A song for each riff",
                                   ns + " separate songs, named after their files, so each riff stays on its own.",
                                   "SAVED IN FROM RIFFWORKS", false);
    songsToo = otherSongs;
    together->onClick = [this] { finish (1); };
    each->onClick = [this] { finish (2); };
    cancel.onClick = [this] { finish (0); };
    addAndMakeVisible (*together);
    addAndMakeVisible (*each);
    addAndMakeVisible (cancel);
    setWantsKeyboardFocus (true);
    setSize (660, 430);
}

RiffImportChoice::~RiffImportChoice() = default;

void RiffImportChoice::finish (int r)
{
    auto done = onChoice;
    if (auto* dw = findParentComponentOfClass<juce::DialogWindow>()) dw->exitModalState (r);
    if (done) done (r);
}

bool RiffImportChoice::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::returnKey) { finish (1); return true; }
    if (k == juce::KeyPress::escapeKey) { finish (0); return true; }
    return false;
}

void RiffImportChoice::resized()
{
    auto r = getLocalBounds().reduced (kPad);
    r.removeFromTop (72);
    chipsArea = r.removeFromTop (58);
    r.removeFromTop (10);
    auto foot = r.removeFromBottom (32);
    r.removeFromBottom (12);
    together->setBounds (r.removeFromLeft ((r.getWidth() - 14) / 2));
    r.removeFromLeft (14);
    each->setBounds (r);
    cancel.setBounds (foot.removeFromRight (100));
}

void RiffImportChoice::paint (juce::Graphics& g)
{
    g.fillAll (dialogBg());
    auto r = getLocalBounds().reduced (kPad);
    auto head = r.removeFromTop (72);
    // a stack of riff files
    auto ic = head.removeFromLeft (58).toFloat().withSizeKeepingCentre (52, 52);
    for (int i = 2; i >= 0; --i)
    {
        auto f = juce::Rectangle<float> (ic.getX() + (float) i * 5, ic.getY() + (float) (2 - i) * 5, 38, 42);
        g.setColour (Theme::screen.brighter (0.05f * (float) (3 - i))); g.fillRoundedRectangle (f, 4);
        g.setColour (Theme::line.brighter (0.3f)); g.drawRoundedRectangle (f, 4, 1.0f);
        if (i == 0)
        {
            drawRiffChip (g, f.reduced (6, 0).withHeight (12).withY (f.getY() + 8), Theme::trackColour (0));
            g.setColour (Theme::accent);
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            g.drawText (".rwr", f.withTrimmedTop (22), juce::Justification::centred);
        }
    }
    head.removeFromLeft (12);
    g.setColour (Theme::accent);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold).withKerningFactor (0.16f));
    g.drawText ("IMPORT FROM RIFFWORKS", head.removeFromTop (20), juce::Justification::bottomLeft);
    g.setColour (Theme::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (juce::String (files.size()) + " riffs, exported one at a time", head.removeFromTop (30), juce::Justification::centredLeft);
    g.setColour (Theme::muted);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("How should they come into RiffForge?"
                + (songsToo > 0 ? juce::String ("  (") + juce::String (songsToo) + (songsToo == 1 ? " RiffWorks song is there too: it becomes a song of its own.)" : " RiffWorks songs are there too: each becomes a song of its own.)")
                                : juce::String()),
                head, juce::Justification::topLeft, true);

    // the files, as chips (two rows at most)
    auto chips = chipsArea.toFloat();
    g.setColour (Theme::panel2.withAlpha (0.35f)); g.fillRoundedRectangle (chips, 6);
    chips = chips.reduced (8, 6);
    const float rowH = 20, gap = 6;
    float x = chips.getX(), y = chips.getY();
    const auto font = juce::FontOptions (11.5f);
    for (int i = 0; i < files.size(); ++i)
    {
        const auto name = files[i];
        juce::GlyphArrangement ga;
        ga.addLineOfText (font, name, 0, 0);
        const float w = juce::jmin (180.0f, ga.getBoundingBox (0, -1, true).getWidth() + 26);
        const int left = files.size() - i;
        if (x + w > chips.getRight() - (y > chips.getY() ? 60 : 0))
        {
            if (y > chips.getY())
            {
                g.setColour (Theme::muted);
                g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
                g.drawText ("+" + juce::String (left) + " more", juce::Rectangle<float> (x, y, 60, rowH), juce::Justification::centredLeft);
                break;
            }
            x = chips.getX(); y += rowH + gap;
        }
        auto c = juce::Rectangle<float> (x, y, w, rowH);
        g.setColour (Theme::screen); g.fillRoundedRectangle (c, rowH / 2);
        g.setColour (Theme::trackColour (i % 6)); g.fillEllipse (c.getX() + 7, c.getCentreY() - 4, 8, 8);
        g.setColour (Theme::text); g.setFont (font);
        g.drawText (name, c.withTrimmedLeft (20).withTrimmedRight (6), juce::Justification::centredLeft, true);
        x += w + gap;
    }

    g.setColour (Theme::muted);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Your RiffWorks files won't be changed.", getLocalBounds().reduced (kPad).removeFromBottom (32), juce::Justification::centredLeft);
}

// ---------------------------------------------------------------- the results
void RiffImportResults::drawStatus (juce::Graphics& g, juce::Rectangle<float> r, bool ok)
{
    const auto c = ok ? juce::Colour (0xff57e36c) : juce::Colour (0xffe5534b);
    g.setColour (c); g.fillEllipse (r);
    g.setColour (Theme::textOn (c));
    juce::Path p;
    if (ok)
    {
        p.startNewSubPath (r.getX() + r.getWidth() * 0.27f, r.getCentreY() + r.getHeight() * 0.02f);
        p.lineTo (r.getX() + r.getWidth() * 0.44f, r.getY() + r.getHeight() * 0.70f);
        p.lineTo (r.getX() + r.getWidth() * 0.75f, r.getY() + r.getHeight() * 0.32f);
    }
    else
    {
        const auto in = r.reduced (r.getWidth() * 0.3f);
        p.startNewSubPath (in.getTopLeft()); p.lineTo (in.getBottomRight());
        p.startNewSubPath (in.getTopRight()); p.lineTo (in.getBottomLeft());
    }
    g.strokePath (p, juce::PathStrokeType (r.getWidth() * 0.13f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void RiffImportResults::drawKind (juce::Graphics& g, juce::Rectangle<float> r, Row::Kind kind, int riffs)
{
    if (kind == Row::Kind::riff)
    {
        RiffImportChoice::drawRiffChip (g, r.withSizeKeepingCentre (r.getWidth(), r.getHeight() * 0.5f), Theme::trackColour (2));
        return;
    }
    std::vector<juce::Colour> blocks;
    const int n = kind == Row::Kind::song ? 4 : juce::jlimit (2, 5, riffs);
    for (int i = 0; i < n; ++i) blocks.push_back (Theme::trackColour (i % 6));
    songPage (g, r.withSizeKeepingCentre (r.getHeight() * 0.85f, r.getHeight()), blocks);
    if (kind == Row::Kind::riffsTogether)
    {
        auto b = juce::Rectangle<float> (r.getRight() - 15, r.getBottom() - 13, 17, 14);
        g.setColour (Theme::accent); g.fillRoundedRectangle (b, 7);
        g.setColour (Theme::textOn (Theme::accent));
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.drawText (juce::String (riffs), b, juce::Justification::centred);
    }
}

struct RiffImportResults::List : juce::Component
{
    explicit List (const std::vector<Row>& r) : rows (r) {}
    static constexpr int kRow = 46;
    void paint (juce::Graphics& g) override
    {
        for (size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            auto r = juce::Rectangle<int> (0, (int) i * kRow, getWidth(), kRow);
            if (i % 2 == 0) { g.setColour (Theme::panel2.withAlpha (0.35f)); g.fillRoundedRectangle (r.toFloat().reduced (0, 1), 5); }
            r.reduce (10, 0);
            drawStatus (g, r.removeFromLeft (20).toFloat().withSizeKeepingCentre (20, 20), row.ok);
            r.removeFromLeft (10);
            drawKind (g, r.removeFromLeft (40).toFloat().reduced (2, 7), row.kind, row.riffs);
            r.removeFromLeft (10);
            auto top = r.removeFromTop (r.getHeight() / 2).withTrimmedTop (4);
            g.setColour (row.ok ? Theme::text : Theme::muted);
            g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
            g.drawText (row.name, top, juce::Justification::bottomLeft, true);
            g.setColour (row.ok ? Theme::muted : juce::Colour (0xffe5734b));
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (row.detail, r.withTrimmedBottom (4), juce::Justification::topLeft, true);
        }
    }
    const std::vector<Row>& rows;
};

RiffImportResults::RiffImportResults (std::vector<Row> r, const juce::String& savedIn, bool stopped)
    : rows (std::move (r)), folder (savedIn), wasStopped (stopped)
{
    list = std::make_unique<List> (rows);
    view.setViewedComponent (list.get(), false);
    view.setScrollBarsShown (true, false);
    addAndMakeVisible (view);
    for (auto* b : { &showFolder, &saveLog, &close }) addAndMakeVisible (b);
    showFolder.onClick = [this] { if (onDone) onDone (1); };
    saveLog.onClick = [this] { if (onDone) onDone (2); };
    close.onClick = [this] { if (onDone) onDone (0); };
    const int listH = juce::jmin (6, juce::jmax (1, (int) rows.size())) * List::kRow;
    setSize (620, kPad + 74 + 10 + listH + 14 + 20 + 14 + 32 + kPad);
}

void RiffImportResults::resized()
{
    auto r = getLocalBounds().reduced (kPad);
    r.removeFromTop (84);
    auto foot = r.removeFromBottom (32);
    r.removeFromBottom (48);
    view.setBounds (r);
    list->setSize (r.getWidth() - (rows.size() > 6 ? view.getScrollBarThickness() : 0), (int) rows.size() * List::kRow);
    close.setBounds (foot.removeFromRight (90));
    foot.removeFromRight (8);
    saveLog.setBounds (foot.removeFromRight (140));
    showFolder.setBounds (foot.removeFromLeft (120));
}

void RiffImportResults::paint (juce::Graphics& g)
{
    g.fillAll (dialogBg());
    int ok = 0, songs = 0;
    for (auto& r : rows) { ok += r.ok; ++songs; }
    const bool all = ok == songs && ! wasStopped;
    auto r = getLocalBounds().reduced (kPad);
    auto head = r.removeFromTop (74);
    // the outcome, as a big tick (all made) or a warning (some weren't)
    auto ic = head.removeFromLeft (60).toFloat().withSizeKeepingCentre (52, 52);
    if (all) drawStatus (g, ic, true);
    else
    {
        const auto c = juce::Colour (0xfff5a623);
        g.setColour (c); g.fillEllipse (ic);
        g.setColour (Theme::textOn (c));
        g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
        g.drawText ("!", ic, juce::Justification::centred);
    }
    head.removeFromLeft (14);
    g.setColour (Theme::accent);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold).withKerningFactor (0.16f));
    g.drawText ("IMPORTED FROM RIFFWORKS" + juce::String (wasStopped ? " (STOPPED)" : ""), head.removeFromTop (20), juce::Justification::bottomLeft);
    g.setColour (Theme::text);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText (juce::String (ok) + (ok == 1 ? " RiffForge song made" : " RiffForge songs made") + (ok < songs ? " of " + juce::String (songs) : juce::String()),
                head.removeFromTop (30), juce::Justification::centredLeft);
    // where they went, with a folder icon
    auto where = head.removeFromTop (20);
    auto fi = where.removeFromLeft (18).toFloat().withSizeKeepingCentre (16, 12);
    g.setColour (Theme::accent.withAlpha (0.85f));
    g.fillRoundedRectangle (fi.withWidth (7).withHeight (4).translated (0, -2), 1.5f);
    g.fillRoundedRectangle (fi, 2);
    where.removeFromLeft (6);
    g.setColour (Theme::muted);
    g.setFont (juce::FontOptions (12.5f));
    g.drawText ("Saved in " + folder, where, juce::Justification::centredLeft, true);

    auto note = getLocalBounds().reduced (kPad).withTrimmedBottom (32 + 12).removeFromBottom (24);
    g.drawText ("Your RiffWorks files haven't been changed. Open the songs from OPEN or the start window.", note, juce::Justification::centredLeft, true);
}
