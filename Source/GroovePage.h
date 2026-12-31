#pragma once

#include "ExtraPage.h"
#include "Groove.h"

// Seite GROOVE: Beat-Sequencer, Melodie-Sequencer und Pump.
namespace groove
{
// Auswahl der Patterns A bis D, ihre Abfolge und das Kopieren. Ein Punkt zeigt, welches gerade klingt.
class PatternBar : public juce::Component
{
public:
    explicit PatternBar (NeonForgeProcessor& p) : proc (p)
    {
        for (int i = 0; i < numPatterns; ++i)
        {
            auto& b = pick[(size_t) i]; b.setClickingTogglesState (false); b.setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
            b.setTooltip ("Pattern " + b.getButtonText() + ": beat and line. While a chain runs, the dot shows what is playing.");
            b.onClick = [this, i] { proc.selectPattern (i); refresh(); }; addAndMakeVisible (b);
        }
        chain.setTooltip ("Play one pattern or several in a row, one bar each. Empty patterns are filled from the selected one, the last one gets a drum fill.");
        chain.onClick = [this]
        {
            juce::PopupMenu m; int i = 0; for (const auto& c : chains()) { m.addItem (i + 1, c.name, true, i == chainNow()); ++i; }
            show (m, chain, [this] (int r) { proc.setChain (r - 1); });
        };
        copy.setButtonText ("COPY"); copy.setTooltip ("Copy this pattern to another one");
        copy.onClick = [this]
        {
            juce::PopupMenu m; const auto me = juce::String::charToString ((juce::juce_wchar) ('A' + proc.shownPattern()));
            for (int k = 0; k < numPatterns; ++k) if (k != proc.shownPattern()) m.addItem (k + 1, me + " to " + juce::String::charToString ((juce::juce_wchar) ('A' + k)));
            m.addSeparator();
            for (int k = 0; k < numPatterns; ++k) if (k != proc.shownPattern()) m.addItem (k + 11, me + " to " + juce::String::charToString ((juce::juce_wchar) ('A' + k)) + " with a drum fill");
            show (m, copy, [this] (int r) { proc.copyPattern ((r - 1) % 10, r > 10); });
        };
        addAndMakeVisible (chain); addAndMakeVisible (copy); refresh();
    }
    void refresh()
    {
        const bool runs = proc.currentBeatStep.load() >= 0 || proc.currentSeqStep.load() >= 0; const int plays = runs ? proc.currentPattern.load() : -1;
        for (int i = 0; i < numPatterns; ++i)
        {
            auto& b = pick[(size_t) i]; b.setToggleState (i == proc.shownPattern(), juce::dontSendNotification);
            if (b.plays != (i == plays)) { b.plays = i == plays; b.repaint(); }
        }
        const juce::String t = chainNow() == 0 ? "CHAIN" : chains()[(size_t) chainNow()].name;
        if (chain.getButtonText() != t) chain.setButtonText (t);
    }
    void resized() override
    {
        auto r = getLocalBounds(); copy.setBounds (r.removeFromRight (58)); r.removeFromRight (6); chain.setBounds (r.removeFromRight (124)); r.removeFromRight (6);
        const int w = r.getWidth() / numPatterns; for (auto& b : pick) b.setBounds (r.removeFromLeft (w));
    }

private:
    struct Pick : juce::ToggleButton
    {
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            juce::ToggleButton::paintButton (g, over, down);
            if (plays) { g.setColour (juce::Colours::white); g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ (float) getWidth() * 0.5f, (float) getHeight() - 5.5f })); }
        }
        bool plays = false;
    };
    int chainNow() const { return juce::jlimit (0, (int) chains().size() - 1, (int) proc.apvts.getRawParameterValue ("grooveChain")->load()); }
    void show (juce::PopupMenu& m, juce::Component& target, std::function<void (int)> f)
    {
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [safe = juce::Component::SafePointer<PatternBar> (this), f = std::move (f)] (int r)
                         { if (safe != nullptr && r > 0) { f (r); safe->refresh(); } });
    }
    NeonForgeProcessor& proc; std::array<Pick, numPatterns> pick; juce::TextButton chain, copy;
};

// Schrittraster der Drums. Klick wechselt aus > an > betont > Roll, Ziehen malt weiter, Rechtsklick loescht.
class BeatGrid : public juce::Component
{
public:
    explicit BeatGrid (NeonForgeProcessor& p) : proc (p) {}
    static constexpr int labelWidth = 78;
    std::function<void (int)> onEdit;            // Klick auf den Namen: eigene Regler dieses Drums

    void paint (juce::Graphics& g) override
    {
        using namespace NeonColours;
        const auto clip = g.getClipBounds();
        for (int t = 0; t < numTracks; ++t)
        {
            const juce::Colour c = std::array<juce::Colour, 4> { magenta, violet, cyan, juce::Colour (0xffffb340) }[(size_t) (t == 0 ? 0 : t < 3 ? 1 : t < 6 ? 2 : 3)];
            const bool edited = (editedMask >> t & 1) != 0; g.setColour (t == overName ? juce::Colours::white : edited ? c.brighter (0.4f) : text.withAlpha (0.85f)); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (tracks()[(size_t) t].name, 4, rowY (t), labelWidth - 8, rowY (t + 1) - rowY (t), juce::Justification::centredLeft);
            for (int s = 0; s < numSteps; ++s)
            {
                const auto r = cell (t, s); if (! r.getSmallestIntegerContainer().intersects (clip)) continue;
                const int v = state (t, s); const bool now = s == shownStep;
                g.setColour (v > 0 ? c.withAlpha (v == stepAccent ? 0.95f : v == stepRoll ? 0.7f : 0.5f) : juce::Colour (0xff0a0b14).withAlpha (s / 4 % 2 == 0 ? 0.62f : 0.42f));
                g.fillRoundedRectangle (r, 6.0f);
                if (now) { g.setColour (juce::Colours::white.withAlpha (v > 0 ? 0.45f : 0.12f)); g.fillRoundedRectangle (r, 6.0f); }
                if (v == 2) { g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (r.getCentre())); }
                if (v == stepRoll) { g.setColour (juce::Colours::white.withAlpha (0.9f)); for (float d : { -4.0f, 4.0f }) g.fillRoundedRectangle (juce::Rectangle<float> (3.0f, 11.0f).withCentre (r.getCentre().translated (d, 0.0f)), 1.5f); }
                g.setColour (juce::Colours::white.withAlpha (v > 0 ? 0.42f : 0.10f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
            }
        }
    }
    void refresh()
    {
        const int now = proc.currentPattern.load() == proc.shownPattern() ? proc.currentBeatStep.load() : -1; int sum = proc.shownPattern();
        editedMask = 0; for (int t = 0; t < numTracks; ++t) if (proc.padIsEdited (tracks()[(size_t) t].pad)) editedMask |= 1 << t;
        sum = sum * 31 + editedMask;
        for (int t = 0; t < numTracks; ++t) sum = sum * 31 + mask ("beatHit", t) * 7 + mask ("beatAcc", t);
        if (sum != shownSum) { shownSum = sum; shownStep = now; repaint(); return; }
        if (now == shownStep) return;
        for (int s : { shownStep, now }) if (s >= 0) repaint (juce::Rectangle<int> (labelWidth + s * stepWidth(), 0, stepWidth() + 1, getHeight()));
        shownStep = now;
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        paintState = -1;
        if (const int name = nameAt (e.getPosition()); name >= 0) { if (onEdit) onEdit (tracks()[(size_t) name].pad); return; }
        int t, s; if (! at (e.getPosition(), t, s)) return;
        paintState = e.mods.isPopupMenu() ? 0 : (state (t, s) + 1) % 4;
        proc.pushUndo(); put (t, s, paintState);
    }
    void mouseDrag (const juce::MouseEvent& e) override { int t, s; if (paintState >= 0 && at (e.getPosition(), t, s)) put (t, s, paintState); }

    void mouseMove (const juce::MouseEvent& e) override { hover (nameAt (e.getPosition())); }
    void mouseExit (const juce::MouseEvent&) override   { hover (-1); }
    int state (int t, int s) const { return stateOf (mask ("beatHit", t), mask ("beatAcc", t), s); }
    juce::Rectangle<float> cell (int t, int s) const
    { return juce::Rectangle<int> (labelWidth + s * stepWidth(), rowY (t), stepWidth(), rowY (t + 1) - rowY (t)).toFloat().reduced (2.0f); }

private:
    int stepWidth() const { return (getWidth() - labelWidth) / numSteps; }
    int rowY (int t) const { return t * getHeight() / numTracks; }
    int mask (const char* what, int t) const { return (int) proc.apvts.getRawParameterValue (trackId (what, t, proc.shownPattern()))->load(); }
    bool at (juce::Point<int> p, int& t, int& s) const
    {
        if (p.x < labelWidth || ! getLocalBounds().contains (p)) return false;
        t = juce::jmin (numTracks - 1, p.y * numTracks / getHeight()); s = (p.x - labelWidth) / stepWidth();
        return s < numSteps;
    }
    void put (int t, int s, int v)
    {
        if (state (t, s) == v) return;
        auto write = [&] (const char* what, bool on)
        {
            const int m = on ? mask (what, t) | 1 << s : mask (what, t) & ~(1 << s);
            if (auto* rp = proc.apvts.getParameter (trackId (what, t, proc.shownPattern()))) rp->setValueNotifyingHost (rp->convertTo0to1 ((float) m));
        };
        write ("beatHit", v == stepHit || v == stepAccent); write ("beatAcc", v >= stepAccent);
        refresh();
    }
    int nameAt (juce::Point<int> p) const { return p.x < labelWidth - 6 && getLocalBounds().contains (p) ? juce::jmin (numTracks - 1, p.y * numTracks / getHeight()) : -1; }
    void hover (int t) { if (t == overName) return; overName = t; setMouseCursor (t >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint (0, 0, labelWidth, getHeight()); }
    NeonForgeProcessor& proc; int shownStep = -1, shownSum = 0, paintState = -1, overName = -1, editedMask = 0;
};

// Linie: oben die Tonhoehen (ziehen), darunter ACCENT und SLIDE. Klick auf eine Note schaltet den Schritt aus.
class LineGrid : public juce::Component
{
public:
    explicit LineGrid (NeonForgeProcessor& p) : proc (p) {}
    static constexpr int low = -12, high = 24, rowHeight = 26;

    void paint (juce::Graphics& g) override
    {
        using namespace NeonColours;
        const int lane = laneHeight(), w = stepWidth(), root = (int) value ("seqRoot"), length = (int) value ("seqLen"), chord = (int) value ("seqChord");
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        for (auto [semi, name] : { std::pair<int, const char*> { 24, "+2 OCT" }, { 12, "+1 OCT" }, { 0, "ROOT" }, { -12, "-1 OCT" } })
        {
            const float y = yOf (semi);
            g.setColour (juce::Colours::white.withAlpha (semi == 0 ? 0.28f : 0.10f)); g.fillRect ((float) BeatGrid::labelWidth, y - 0.5f, (float) (w * numSteps), 1.0f);
            g.setColour (textDim); g.drawText (name, 4, (int) y - 8, BeatGrid::labelWidth - 8, 16, juce::Justification::centredLeft);
        }
        g.setColour (text.withAlpha (0.85f));
        g.drawText ("ACCENT", 4, lane, 70, rowHeight, juce::Justification::centredLeft); g.drawText ("SLIDE", 4, lane + rowHeight, 70, rowHeight, juce::Justification::centredLeft);
        for (int s = 0; s < numSteps; ++s)
        {
            const float x = (float) (BeatGrid::labelWidth + s * w), dim = s < length ? 1.0f : 0.25f;
            const auto column = juce::Rectangle<float> (x, 0, (float) w, (float) lane).reduced (2.0f, 1.0f);
            const bool on = bit ("seqHit", s), accent = bit ("seqAcc", s), now = s == shownStep;
            g.setColour (juce::Colour (0xff0a0b14).withAlpha ((s / 4 % 2 == 0 ? 0.55f : 0.35f) * dim)); g.fillRoundedRectangle (column, 7.0f);
            if (now) { g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillRoundedRectangle (column, 7.0f); }
            if (on)
            {
                const float y = yOf (note (s)); const auto colour = accent ? magenta : cyan;
                if (bit ("seqSlide", s) && s > 0 && bit ("seqHit", s - 1))       // Verbindung zum Ton davor
                { g.setColour (cyan.withAlpha (0.75f * dim)); g.drawLine (x - (float) w * 0.5f, yOf (note (s - 1)), x + (float) w * 0.5f, y, 2.5f); }
                const auto pill = juce::Rectangle<float> ((float) w - 6.0f, 17.0f).withCentre ({ x + (float) w * 0.5f, y });
                g.setColour (colour.interpolatedWith (juce::Colours::white, now ? 0.5f : 0.0f).withAlpha (0.9f * dim)); g.fillRoundedRectangle (pill, 8.0f);
                g.setColour (juce::Colours::black.withAlpha (0.85f)); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
                const int n = juce::jlimit (0, 127, root + note (s));
                g.drawFittedText (chord > 0 ? chordLabel (n, note (s), chord) : juce::MidiMessage::getMidiNoteName (n, true, true, 4), pill.toNearestInt(), juce::Justification::centred, 1, 0.7f);
            }
            for (int row = 0; row < 2; ++row)
            {
                const auto r = juce::Rectangle<float> (x, (float) (lane + row * rowHeight), (float) w, (float) rowHeight).reduced (2.0f);
                const bool set = bit (row == 0 ? "seqAcc" : "seqSlide", s);
                g.setColour (set ? (row == 0 ? magenta : cyan).withAlpha ((on ? 0.8f : 0.3f) * dim) : juce::Colour (0xff0a0b14).withAlpha (0.5f * dim)); g.fillRoundedRectangle (r, 6.0f);
                g.setColour (juce::Colours::white.withAlpha ((set ? 0.4f : 0.10f) * dim)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
            }
        }
    }
    void refresh()
    {
        const int now = proc.currentPattern.load() == proc.shownPattern() ? proc.currentSeqStep.load() : -1;
        int sum = 65537 * proc.shownPattern() + 524287 * (int) value ("seqChord") + (int) value ("seqHit") + 31 * (int) value ("seqAcc") + 131 * (int) value ("seqSlide") + 7919 * (int) value ("seqRoot") + 104729 * (int) value ("seqLen");
        for (int s = 0; s < numSteps; ++s) sum = (int) ((juce::uint32) sum * 33u + (juce::uint32) (note (s) + 12));
        if (sum != shownSum || now != shownStep) { shownSum = sum; shownStep = now; repaint(); }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragStep = -1; paintRow = -1; moved = false;
        const int s = stepAt (e.x); if (s < 0) return;
        if (e.y >= laneHeight())
        {
            paintRow = e.y < laneHeight() + rowHeight ? 0 : 1; paintOn = ! bit (rowId(), s);
            proc.pushUndo(); setBit (rowId(), s, paintOn); return;
        }
        dragStep = s; wasOn = bit ("seqHit", s); startNote = note (s); proc.pushUndo();
        if (! wasOn) { setNote (s, semiAt (e.y)); setBit ("seqHit", s, true); }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (paintRow >= 0) { if (const int s = stepAt (e.x); s >= 0) setBit (rowId(), s, paintOn); return; }
        if (dragStep < 0 || (! moved && std::abs (e.getDistanceFromDragStartY()) < 4)) return;
        moved = true;
        setNote (dragStep, wasOn ? juce::jlimit (low, high, startNote - juce::roundToInt ((float) e.getDistanceFromDragStartY() / perSemi())) : semiAt (e.y));
    }
    void mouseUp (const juce::MouseEvent&) override { if (dragStep >= 0 && wasOn && ! moved) setBit ("seqHit", dragStep, false); dragStep = paintRow = -1; }

    int laneHeight() const { return getHeight() - 2 * rowHeight; }
    float yOf (int semi) const { return 10.0f + (float) (high - semi) * perSemi(); }

private:
    float perSemi() const { return ((float) laneHeight() - 20.0f) / (float) (high - low); }
    int semiAt (int y) const { return juce::jlimit (low, high, high - juce::roundToInt (((float) y - 10.0f) / perSemi())); }
    int stepWidth() const { return (getWidth() - BeatGrid::labelWidth) / numSteps; }
    int stepAt (int x) const { const int s = x < BeatGrid::labelWidth ? -1 : (x - BeatGrid::labelWidth) / stepWidth(); return s < numSteps ? s : -1; }
    const char* rowId() const { return paintRow == 0 ? "seqAcc" : "seqSlide"; }
    juce::String real (const char* id) const        // Schritte liegen je Pattern, alles andere gilt fuer alle
    { const juce::String s (id); return s == "seqHit" || s == "seqAcc" || s == "seqSlide" ? patternId (s, proc.shownPattern()) : s; }
    float value (const char* id) const { return proc.apvts.getRawParameterValue (real (id))->load(); }
    bool bit (const char* id, int s) const { return ((int) value (id) >> s & 1) != 0; }
    int note (int s) const { return (int) proc.apvts.getRawParameterValue (trackId ("seqNote", s, proc.shownPattern()))->load(); }
    void write (const juce::String& id, int v) { if (auto* rp = proc.apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 ((float) v)); refresh(); }
    void setBit (const char* id, int s, bool on) { if (bit (id, s) != on) write (real (id), on ? (int) value (id) | 1 << s : (int) value (id) & ~(1 << s)); }
    void setNote (int s, int v) { if (note (s) != v) write (trackId ("seqNote", s, proc.shownPattern()), v); }
    NeonForgeProcessor& proc; int shownStep = -1, shownSum = 0, dragStep = -1, paintRow = -1, startNote = 0; bool wasOn = false, moved = false, paintOn = false;
};

// In die DAW ziehen oder anklicken und als Datei sichern
class MidiButton : public juce::TextButton
{
public:
    MidiButton (juce::String fileName, std::function<juce::File (const juce::File&)> writer) : juce::TextButton ("MIDI"), name (std::move (fileName)), write (std::move (writer))
    {
       #ifndef __EMSCRIPTEN__                           // im Browser gibt es weder Dateidialog noch Ziehen in andere Programme
        setTooltip ("Drag this into your DAW, or click to save a MIDI file");
        onClick = [this]
        {
            if (dragged) return;
            chooser = std::make_unique<juce::FileChooser> ("Save MIDI file", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (name), "*.mid");
            juce::Component::SafePointer<juce::Component> safe (this);
            chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                  [safe, this] (const juce::FileChooser& c)
                                  { if (safe != nullptr && c.getResult() != juce::File()) write (c.getResult().withFileExtension ("mid")); });
        };
       #endif
    }
   #ifndef __EMSCRIPTEN__
    void mouseDown (const juce::MouseEvent& e) override { dragged = false; juce::TextButton::mouseDown (e); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged || e.getDistanceFromDragStart() < 6) return;
        dragged = true; setState (buttonNormal);
        const auto f = write (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("NeonForge").getChildFile (name));
        if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
    }
   #endif
private:
    juce::String name; std::function<juce::File (const juce::File&)> write; std::unique_ptr<juce::FileChooser> chooser; bool dragged = false;
};
}

//==============================================================================
class GroovePage : public PanelPage, private juce::Timer
{
public:
    explicit GroovePage (NeonForgeProcessor& p) : PanelPage (p), patterns (p), beat (p), line (p),
        beatMidi ("NeonForge Beat.mid", [&p] (const juce::File& f) { return p.exportBeat (f); }),
        lineMidi ("NeonForge Line.mid", [&p] (const juce::File& f) { return p.exportLine (f); })
    {
        using namespace NeonColours;
        addAndMakeVisible (patterns); addAndMakeVisible (beat); addAndMakeVisible (line);
        toggle (beatOn, "beatOn", magenta, "Start the beat. In a DAW it runs while the song plays.");
        toggle (seqOn, "seqOn", cyan, "Play the line with the current sound. It replaces the arp.");
        combo ("beatKit"); combo ("seqPlay"); combo ("seqRate"); combo ("seqChord"); combo ("pumpRate");
        combos["seqChord"]->setTooltip ("Play a chord on every step instead of a single note. In a key, each step gets the chord that fits: ROOT is the key, the step its root note.");
        combos["seqPlay"]->setTooltip ("Hold a key: the line plays while you hold a key and follows its pitch. Always run: it also plays without a key, from ROOT.");
        combos["pumpRate"]->setTooltip ("How often the sound ducks. Beat Kick follows the kicks of the beat, even with the kick turned down.");
        knob ("beatLevel", "LEVEL", magenta); knob ("beatDecay", "DECAY", magenta); knob ("beatTone", "TONE", magenta); knob ("beatDrive", "DRIVE", magenta); knob ("grooveSwing", "SWING", magenta); knob ("beatHuman", "HUMAN", magenta);
        knob ("seqRoot", "ROOT", cyan); knob ("seqGate", "GATE", cyan); knob ("seqLen", "STEPS", cyan);
        knob ("pumpAmt", "PUMP", violet); knob ("pumpLen", "LENGTH", violet);
        for (int t = 0; t < groove::numTracks; ++t)
        {
            auto s = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox);
            s->setPopupDisplayEnabled (true, true, nullptr); s->setTooltip ("Level of this drum");
            s->setColour (juce::Slider::trackColourId, magenta);
            addAndMakeVisible (*s);
            levelAtt.push_back (std::make_unique<APVTS::SliderAttachment> (proc.apvts, groove::trackId ("beatLv", t), *s));
            s->setDoubleClickReturnValue (true, 0.8);
            levels.push_back (std::move (s));
        }
        auto button = [this] (juce::TextButton& b, const char* text, const char* tip, std::function<void()> f) { b.setButtonText (text); b.setTooltip (tip); b.onClick = std::move (f); addAndMakeVisible (b); };
        button (beatMenu, "BEATS", "Choose a ready-made beat", [this] { menu (beatMenu, 0); });
        button (lineMenu, "LINES", "Choose a ready-made line", [this] { menu (lineMenu, 1); });
        button (keysMenu, "CHORDS", "Choose a ready-made chord progression. It fills the line of all four patterns and plays them in a row.", [this] { menu (keysMenu, 2); });
        button (beatDice, "RANDOM", "Create a new beat", [this] { proc.randomBeat(); });
        button (lineDice, "RANDOM", "Create a new line", [this] { proc.randomLine(); });
        button (beatClear, "CLEAR", "Remove all hits", [this] { proc.clearBeat(); });
        button (lineClear, "CLEAR", "Remove all notes", [this] { proc.clearLine(); });
       #ifndef __EMSCRIPTEN__
        addAndMakeVisible (beatMidi); addAndMakeVisible (lineMidi);
       #endif
    }
    void visibilityChanged() override { if (isVisible()) { refresh(); startTimerHz (30); } else stopTimer(); }
    void refresh() { patterns.refresh(); beat.refresh(); line.refresh(); }

    void resized() override
    {
        using namespace NeonColours;
        panels.clear(); glass.invalidate();
        auto area = getLocalBounds(); const int gap = 10;
        auto top = area.removeFromTop (area.getHeight() * 46 / 100); area.removeFromTop (gap);
        constexpr int gridWidth = groove::BeatGrid::labelWidth + 16 * 40;

        panels.push_back ({ top, "BEAT", magenta });
        auto head = [] (juce::Rectangle<int> r) { return r.removeFromTop (32).withTrimmedLeft (90).withTrimmedRight (12).withSizeKeepingCentre (r.getWidth() - 102, 24).translated (0, 1); };
        auto h = head (top);
        int space = 8;
        auto place = [&] (juce::Component& c, int w) { c.setBounds (h.removeFromLeft (w)); h.removeFromLeft (space); };
        place (beatOn, 74); place (*combos["beatKit"], 160); place (beatMenu, 80); place (beatDice, 86); place (beatClear, 74); place (beatMidi, 64);
        patterns.setBounds (h.removeFromRight (350));
        auto body = top.reduced (12, 0).withTrimmedTop (36).withTrimmedBottom (8);
        beat.setBounds (body.removeFromLeft (gridWidth)); body.removeFromLeft (6);
        auto lv = body.removeFromLeft (84);
        for (int t = 0; t < groove::numTracks; ++t) levels[(size_t) t]->setBounds (lv.getX(), body.getY() + t * body.getHeight() / groove::numTracks, 84, body.getHeight() / groove::numTracks);
        body.removeFromLeft (8);
        cells (body.removeFromTop (body.getHeight() / 2), { "beatLevel", "beatDecay", "beatTone" });
        cells (body, { "beatDrive", "grooveSwing", "beatHuman" });

        auto pump = area.removeFromRight (196); area.removeFromRight (gap);
        panels.push_back ({ area, "LINE", cyan });
        h = head (area); space = 6;
        place (seqOn, 66); place (*combos["seqPlay"], 112); place (*combos["seqRate"], 74); place (*combos["seqChord"], 116); place (lineMenu, 64); place (keysMenu, 76); place (lineDice, 78); place (lineClear, 62); place (lineMidi, 54);
        body = area.reduced (12, 0).withTrimmedTop (38).withTrimmedBottom (8);
        line.setBounds (body.removeFromLeft (gridWidth)); body.removeFromLeft (4);
        const int kh = body.getHeight() / 3;
        for (auto id : { "seqRoot", "seqGate", "seqLen" }) knobs[id]->setBounds (body.removeFromTop (kh).withSizeKeepingCentre (juce::jmin (90, body.getWidth()), juce::jmin (kh - 2, 92)));

        panels.push_back ({ pump, "PUMP", violet });
        combos["pumpRate"]->setBounds (pump.getRight() - 112, pump.getY() + 5, 102, 22);
        auto pb = pump.reduced (12, 0).withTrimmedTop (38).withTrimmedBottom (8);
        knobs["pumpAmt"]->setBounds (pb.removeFromTop (pb.getHeight() * 55 / 100).withSizeKeepingCentre (130, 140));
        knobs["pumpLen"]->setBounds (pb.withSizeKeepingCentre (96, 100));
    }

    groove::PatternBar patterns;
    groove::BeatGrid beat;
    groove::LineGrid line;

private:
    void timerCallback() override { refresh(); }
    void toggle (juce::ToggleButton& b, const char* id, juce::Colour c, const char* tip)
    {
        b.setButtonText ("PLAY"); b.setColour (juce::ToggleButton::tickColourId, c); b.setTooltip (tip); addAndMakeVisible (b);
        toggleAtt.push_back (std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id, b));
    }
    void cells (juce::Rectangle<int> r, std::initializer_list<const char*> ids)
    {
        const int w = r.getWidth() / (int) ids.size();
        for (auto id : ids) knobs[id]->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (juce::jmin (w, 84), juce::jmin (r.getHeight(), 100)));
    }
    void menu (juce::Component& target, int kind)            // 0 Beats, 1 Linien, 2 Akkordfolgen
    {
        juce::PopupMenu m; int i = 0;
        if (kind == 0) for (const auto& b : groove::beats()) m.addItem (++i, b.name);
        else if (kind == 1) for (const auto& l : groove::lines()) m.addItem (++i, l.name);
        else for (const auto& k : groove::keys()) m.addItem (++i, k.name);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [safe = juce::Component::SafePointer<GroovePage> (this), kind] (int r)
                         { if (safe != nullptr && r > 0) { if (kind == 0) safe->proc.loadBeat (r - 1); else if (kind == 1) safe->proc.loadLine (r - 1); else safe->proc.loadKeys (r - 1); } });
    }
    juce::ToggleButton beatOn, seqOn;
    juce::TextButton beatMenu, lineMenu, keysMenu, beatDice, lineDice, beatClear, lineClear;
    groove::MidiButton beatMidi, lineMidi;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> toggleAtt;
    std::vector<std::unique_ptr<juce::Slider>> levels;
    std::vector<std::unique_ptr<APVTS::SliderAttachment>> levelAtt;
};
