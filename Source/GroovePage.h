#pragma once

#include "ExtraPage.h"
#include "Groove.h"

// Seite GROOVE: Beat-Sequencer, Melodie-Sequencer und Pump.
namespace groove
{
// Schrittraster der Drums. Klick wechselt aus > an > betont, Ziehen malt weiter, Rechtsklick loescht.
class BeatGrid : public juce::Component
{
public:
    explicit BeatGrid (NeonForgeProcessor& p) : proc (p) {}
    static constexpr int labelWidth = 78;

    void paint (juce::Graphics& g) override
    {
        using namespace NeonColours;
        const auto clip = g.getClipBounds();
        for (int t = 0; t < numTracks; ++t)
        {
            const juce::Colour c = std::array<juce::Colour, 4> { magenta, violet, cyan, juce::Colour (0xffffb340) }[(size_t) (t == 0 ? 0 : t < 3 ? 1 : t < 6 ? 2 : 3)];
            g.setColour (text.withAlpha (0.85f)); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
            g.drawText (tracks()[(size_t) t].name, 4, rowY (t), labelWidth - 8, rowY (t + 1) - rowY (t), juce::Justification::centredLeft);
            for (int s = 0; s < numSteps; ++s)
            {
                const auto r = cell (t, s); if (! r.getSmallestIntegerContainer().intersects (clip)) continue;
                const int v = state (t, s); const bool now = s == shownStep;
                g.setColour (v > 0 ? c.withAlpha (v == 2 ? 0.95f : 0.5f) : juce::Colour (0xff0a0b14).withAlpha (s / 4 % 2 == 0 ? 0.62f : 0.42f));
                g.fillRoundedRectangle (r, 6.0f);
                if (now) { g.setColour (juce::Colours::white.withAlpha (v > 0 ? 0.45f : 0.12f)); g.fillRoundedRectangle (r, 6.0f); }
                if (v == 2) { g.setColour (juce::Colours::white.withAlpha (0.9f)); g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (r.getCentre())); }
                g.setColour (juce::Colours::white.withAlpha (v > 0 ? 0.42f : 0.10f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
            }
        }
    }
    void refresh()
    {
        const int now = proc.currentBeatStep.load(); int sum = 0;
        for (int t = 0; t < numTracks; ++t) sum = sum * 31 + mask ("beatHit", t) * 7 + mask ("beatAcc", t);
        if (sum != shownSum) { shownSum = sum; shownStep = now; repaint(); return; }
        if (now == shownStep) return;
        for (int s : { shownStep, now }) if (s >= 0) repaint (juce::Rectangle<int> (labelWidth + s * stepWidth(), 0, stepWidth() + 1, getHeight()));
        shownStep = now;
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        paintState = -1;
        int t, s; if (! at (e.getPosition(), t, s)) return;
        paintState = e.mods.isPopupMenu() ? 0 : (state (t, s) + 1) % 3;
        proc.pushUndo(); put (t, s, paintState);
    }
    void mouseDrag (const juce::MouseEvent& e) override { int t, s; if (paintState >= 0 && at (e.getPosition(), t, s)) put (t, s, paintState); }

    int state (int t, int s) const { return (mask ("beatHit", t) >> s & 1) == 0 ? 0 : (mask ("beatAcc", t) >> s & 1) != 0 ? 2 : 1; }
    juce::Rectangle<float> cell (int t, int s) const
    { return juce::Rectangle<int> (labelWidth + s * stepWidth(), rowY (t), stepWidth(), rowY (t + 1) - rowY (t)).toFloat().reduced (2.0f); }

private:
    int stepWidth() const { return (getWidth() - labelWidth) / numSteps; }
    int rowY (int t) const { return t * getHeight() / numTracks; }
    int mask (const char* what, int t) const { return (int) proc.apvts.getRawParameterValue (trackId (what, t))->load(); }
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
            if (auto* rp = proc.apvts.getParameter (trackId (what, t))) rp->setValueNotifyingHost (rp->convertTo0to1 ((float) m));
        };
        write ("beatHit", v > 0); write ("beatAcc", v == 2);
        refresh();
    }
    NeonForgeProcessor& proc; int shownStep = -1, shownSum = 0, paintState = -1;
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
        const int lane = laneHeight(), w = stepWidth(), root = (int) value ("seqRoot"), length = (int) value ("seqLen");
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
                g.drawText (juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, root + note (s)), true, true, 4), pill, juce::Justification::centred);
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
        const int now = proc.currentSeqStep.load();
        int sum = (int) value ("seqHit") + 31 * (int) value ("seqAcc") + 131 * (int) value ("seqSlide") + 7919 * (int) value ("seqRoot") + 104729 * (int) value ("seqLen");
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
    float value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    bool bit (const char* id, int s) const { return ((int) value (id) >> s & 1) != 0; }
    int note (int s) const { return (int) proc.apvts.getRawParameterValue ("seqNote" + juce::String (s))->load(); }
    void write (const juce::String& id, int v) { if (auto* rp = proc.apvts.getParameter (id)) rp->setValueNotifyingHost (rp->convertTo0to1 ((float) v)); refresh(); }
    void setBit (const char* id, int s, bool on) { if (bit (id, s) != on) write (id, on ? (int) value (id) | 1 << s : (int) value (id) & ~(1 << s)); }
    void setNote (int s, int v) { if (note (s) != v) write ("seqNote" + juce::String (s), v); }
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
    explicit GroovePage (NeonForgeProcessor& p) : PanelPage (p), beat (p), line (p),
        beatMidi ("NeonForge Beat.mid", [&p] (const juce::File& f) { return p.exportBeat (f); }),
        lineMidi ("NeonForge Line.mid", [&p] (const juce::File& f) { return p.exportLine (f); })
    {
        using namespace NeonColours;
        addAndMakeVisible (beat); addAndMakeVisible (line);
        toggle (beatOn, "beatOn", magenta, "Start the beat. In a DAW it runs while the song plays.");
        toggle (seqOn, "seqOn", cyan, "Play the line with the current sound. It replaces the arp.");
        combo ("beatKit"); combo ("seqPlay"); combo ("seqRate"); combo ("pumpRate");
        combos["seqPlay"]->setTooltip ("Hold a key: the line plays while you hold a key and follows its pitch. Always run: it also plays without a key, from ROOT.");
        combos["pumpRate"]->setTooltip ("How often the sound ducks. Beat Kick follows the kicks of the beat, even with the kick turned down.");
        knob ("beatLevel", "LEVEL", magenta); knob ("beatDecay", "DECAY", magenta); knob ("beatTone", "TONE", magenta); knob ("beatDrive", "DRIVE", magenta); knob ("grooveSwing", "SWING", magenta);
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
        button (beatMenu, "BEATS", "Choose a ready-made beat", [this] { menu (beatMenu, true); });
        button (lineMenu, "LINES", "Choose a ready-made line", [this] { menu (lineMenu, false); });
        button (beatDice, "RANDOM", "Create a new beat", [this] { proc.randomBeat(); });
        button (lineDice, "RANDOM", "Create a new line", [this] { proc.randomLine(); });
        button (beatClear, "CLEAR", "Remove all hits", [this] { proc.clearBeat(); });
        button (lineClear, "CLEAR", "Remove all notes", [this] { proc.clearLine(); });
       #ifndef __EMSCRIPTEN__
        addAndMakeVisible (beatMidi); addAndMakeVisible (lineMidi);
       #endif
    }
    void visibilityChanged() override { if (isVisible()) { refresh(); startTimerHz (30); } else stopTimer(); }
    void refresh() { beat.refresh(); line.refresh(); }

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
        auto place = [&h] (juce::Component& c, int w) { c.setBounds (h.removeFromLeft (w)); h.removeFromLeft (8); };
        place (beatOn, 74); place (*combos["beatKit"], 160); place (beatMenu, 80); place (beatDice, 86); place (beatClear, 74); place (beatMidi, 64);
        auto body = top.reduced (12, 0).withTrimmedTop (36).withTrimmedBottom (8);
        beat.setBounds (body.removeFromLeft (gridWidth)); body.removeFromLeft (6);
        auto lv = body.removeFromLeft (84);
        for (int t = 0; t < groove::numTracks; ++t) levels[(size_t) t]->setBounds (lv.getX(), body.getY() + t * body.getHeight() / groove::numTracks, 84, body.getHeight() / groove::numTracks);
        body.removeFromLeft (8);
        cells (body.removeFromTop (body.getHeight() / 2), { "beatLevel", "beatDecay", "beatTone" });
        cells (body, { "beatDrive", "grooveSwing" });

        auto pump = area.removeFromRight (196); area.removeFromRight (gap);
        panels.push_back ({ area, "LINE", cyan });
        h = head (area);
        place (seqOn, 74); place (*combos["seqPlay"], 112); place (*combos["seqRate"], 74); place (lineMenu, 80); place (lineDice, 86); place (lineClear, 74); place (lineMidi, 64);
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
    void menu (juce::Component& target, bool beats)
    {
        juce::PopupMenu m; int i = 0;
        if (beats) for (const auto& b : groove::beats()) m.addItem (++i, b.name); else for (const auto& l : groove::lines()) m.addItem (++i, l.name);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [safe = juce::Component::SafePointer<GroovePage> (this), beats] (int r)
                         { if (safe != nullptr && r > 0) { if (beats) safe->proc.loadBeat (r - 1); else safe->proc.loadLine (r - 1); } });
    }
    juce::ToggleButton beatOn, seqOn;
    juce::TextButton beatMenu, lineMenu, beatDice, lineDice, beatClear, lineClear;
    groove::MidiButton beatMidi, lineMidi;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> toggleAtt;
    std::vector<std::unique_ptr<juce::Slider>> levels;
    std::vector<std::unique_ptr<APVTS::SliderAttachment>> levelAtt;
};
