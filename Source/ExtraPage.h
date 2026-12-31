#pragma once

#include "PluginEditor.h"

// Gemeinsamer Aufbau der Zusatzseiten: Felder mit Reglern und Auswahlboxen.
class PanelPage : public juce::Component
{
public:
    explicit PanelPage (NeonForgeProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        using namespace NeonColours;
        glass.draw (g, getWidth(), getHeight(), [this] (juce::Graphics& ig)
        {
            const auto* parent = getParentComponent();
            NeonGlass::backdrop (ig, (float) (parent ? parent->getWidth() : getWidth()), (float) (parent ? parent->getHeight() : getHeight()),
                                 (float) getX(), (float) getY());
            for (const auto& p : panels) NeonGlass::panel (ig, p.area.toFloat(), p.accent);
        });
        for (const auto& p : panels)
        {
            auto r = p.area.toFloat();
            const auto dot = juce::Rectangle<float> (r.getX() + 16.0f, r.getY() + 11.0f, 7.0f, 7.0f);
            g.setColour (p.accent.withAlpha (0.35f)); g.fillEllipse (dot.expanded (3.0f));
            g.setColour (p.accent); g.fillEllipse (dot);
            g.setColour (juce::Colours::white.withAlpha (0.92f));
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (p.title, p.area.getX() + 30, p.area.getY() + 5, 200, 19, juce::Justification::centredLeft);
        }
    }

protected:
    struct Panel { juce::Rectangle<int> area; juce::String title; juce::Colour accent; };
    NeonGlass::Cache glass;   // nach Aenderung der Felder glass.invalidate() aufrufen
    using APVTS = juce::AudioProcessorValueTreeState;

    void knob (const char* id, const char* name, juce::Colour c)
    {
        auto k = std::make_unique<Knob> (proc.apvts, id, name, c);
        addAndMakeVisible (*k);
        knobs[id] = std::move (k);
    }
    void combo (const juce::String& id)
    {
        auto c = std::make_unique<juce::ComboBox>();
        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
            c->addItemList (choice->choices, 1);
        addAndMakeVisible (*c);
        comboAtt.push_back (std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, id, *c));
        combos[id] = std::move (c);
    }
    void section (juce::Rectangle<int> r, const char* title, juce::Colour c, std::initializer_list<const char*> ids)
    {
        panels.push_back ({ r, title, c });
        auto a = r.reduced (8, 0).withTrimmedTop (30).withTrimmedBottom (6);
        const int w = a.getWidth() / (int) ids.size();
        for (auto id : ids)
        {
            auto cell = a.removeFromLeft (w);
            knobs[id]->setBounds (cell.withSizeKeepingCentre (juce::jmin (w, 110), juce::jmin (cell.getHeight(), 130)));
        }
    }

    NeonForgeProcessor& proc;
    std::vector<Panel> panels;
    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<APVTS::ComboBoxAttachment>> comboAtt;
};

// Seite MORE: alle zusaetzlichen Synth-Regler.
class ExtraPage : public PanelPage
{
public:
    explicit ExtraPage (NeonForgeProcessor& p) : PanelPage (p)
    {
        using namespace NeonColours;
        knob ("wheelVib", "MODWHEEL", cyan); knob ("tempo", "TEMPO", cyan);

        knob ("oscFm", "FM B>A", violet);    knob ("oscRing", "RING", violet);   knob ("pulseW", "PULSE W", violet);
        knob ("pitchEnv", "PITCH ENV", violet); knob ("pitchTime", "P.TIME", violet);

        combo ("lfoWave");
        knob ("lfoPwm", "> PWM", cyan);      knob ("lfoAmp", "> VOL", cyan);  knob ("lfoFade", "FADE IN", cyan);  combo ("lfoSync");

        knob ("eqLow", "LOW", magenta);      knob ("eqMid", "MID", magenta);     knob ("eqHigh", "HIGH", magenta);

        knob ("crush", "CRUSH", violet);     knob ("phsMix", "PHASER", violet);  knob ("phsRate", "PH.RATE", violet);
        knob ("choRate", "CH.RATE", violet); knob ("choDepth", "CH.DEPTH", violet); knob ("dlyTone", "DLY TONE", violet);
        knob ("revDamp", "REV DAMP", violet); knob ("comp", "COMP", violet);     knob ("stWidth", "STEREO", violet);
    }

    void resized() override
    {
        using namespace NeonColours;
        panels.clear(); glass.invalidate();
        auto area = getLocalBounds();
        const int gap = 10, W = area.getWidth();

        const int h = (area.getHeight() - 2 * gap) / 3;
        auto rowB = area.removeFromTop (h); area.removeFromTop (gap);
        auto rowC = area.removeFromTop (h); area.removeFromTop (gap);
        auto rowD = area;

        auto b1 = rowB.removeFromLeft (W * 68 / 100); rowB.removeFromLeft (gap);
        section (b1, "OSCILLATOR MOD", violet, { "oscFm", "oscRing", "pulseW", "pitchEnv", "pitchTime" });
        section (rowB, "LFO +", cyan, { "lfoPwm", "lfoAmp", "lfoFade" });
        combos["lfoWave"]->setBounds (rowB.getRight() - 108, rowB.getY() + 4, 98, 20);
        combos["lfoSync"]->setBounds (rowB.getRight() - 204, rowB.getY() + 4, 90, 20);

        auto c1 = rowC.removeFromLeft (W * 58 / 100); rowC.removeFromLeft (gap);
        section (c1, "EQUALIZER", magenta, { "eqLow", "eqMid", "eqHigh" });
        section (rowC, "PERFORMANCE", cyan, { "wheelVib", "tempo" });

        section (rowD, "FX +", violet, { "crush", "phsMix", "phsRate", "choRate", "choDepth", "dlyTone", "revDamp", "comp", "stWidth" });
    }
};

// Seite MATRIX: Macros, Dynamik, LFO 2, Mod-Huellkurve und acht freie Modulationswege.
class ModPage : public PanelPage
{
public:
    explicit ModPage (NeonForgeProcessor& p) : PanelPage (p)
    {
        using namespace NeonColours;
        knob ("mac1", "MACRO 1", magenta); knob ("mac2", "MACRO 2", magenta); knob ("mac3", "MACRO 3", magenta); knob ("mac4", "MACRO 4", magenta);
        knob ("velAmp", "VEL > VOL", cyan); knob ("velCut", "VEL > CUT", cyan); knob ("drift", "DRIFT", cyan);
        knob ("lfo2Rate", "RATE", violet); combo ("lfo2Wave"); combo ("lfo2Sync");
        knob ("modA", "A", violet); knob ("modD", "D", violet); knob ("modS", "S", violet); knob ("modR", "R", violet);
        for (int i = 1; i <= mod::slots; ++i)
        {
            const auto id = "m" + juce::String (i);
            combo (id + "Src"); combo (id + "Dst");
            auto s = std::make_unique<juce::Slider> (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox);
            s->setPopupDisplayEnabled (true, true, nullptr);
            s->setDoubleClickReturnValue (true, 0.0);
            s->setColour (juce::Slider::trackColourId, i % 2 ? cyan : magenta);
            addAndMakeVisible (*s);
            amountAtt.push_back (std::make_unique<APVTS::SliderAttachment> (proc.apvts, id + "Amt", *s));
            amounts.push_back (std::move (s));
        }
    }

    void resized() override
    {
        using namespace NeonColours;
        panels.clear(); glass.invalidate();
        auto area = getLocalBounds();
        const int gap = 10, W = area.getWidth(), h = (area.getHeight() - 2 * gap) * 28 / 100;
        auto r1 = area.removeFromTop (h); area.removeFromTop (gap);
        auto r2 = area.removeFromTop (h); area.removeFromTop (gap);

        auto a = r1.removeFromLeft (W * 57 / 100); r1.removeFromLeft (gap);
        section (a, "MACROS", magenta, { "mac1", "mac2", "mac3", "mac4" });
        section (r1, "VELOCITY + DRIFT", cyan, { "velAmp", "velCut", "drift" });

        auto b = r2.removeFromLeft (W * 38 / 100); r2.removeFromLeft (gap);
        section (b, "LFO 2", violet, { "lfo2Rate" });
        combos["lfo2Wave"]->setBounds (b.getRight() - 118, b.getY() + 4, 108, 20);
        combos["lfo2Sync"]->setBounds (b.getRight() - 220, b.getY() + 4, 96, 20);
        section (r2, "MOD ENV", violet, { "modA", "modD", "modS", "modR" });

        panels.push_back ({ area, "MATRIX", cyan });
        auto grid = area.reduced (12, 0).withTrimmedTop (32).withTrimmedBottom (8);
        const int cw = grid.getWidth() / 2, ch = grid.getHeight() / 4;
        for (int i = 0; i < mod::slots; ++i)
        {
            auto c = juce::Rectangle<int> (grid.getX() + (i / 4) * cw, grid.getY() + (i % 4) * ch, cw, ch).reduced (6, 0).withSizeKeepingCentre (cw - 16, 26);
            const auto id = "m" + juce::String (i + 1);
            combos[id + "Src"]->setBounds (c.removeFromLeft (150)); c.removeFromLeft (8);
            combos[id + "Dst"]->setBounds (c.removeFromLeft (150)); c.removeFromLeft (8);
            amounts[(size_t) i]->setBounds (c);
        }
    }

private:
    std::vector<std::unique_ptr<juce::Slider>> amounts;
    std::vector<std::unique_ptr<APVTS::SliderAttachment>> amountAtt;
};

// Ein Pad der Drum-Seite: spielt beim Anklicken, leuchtet bei jedem Schlag, weiter oben angeklickt schlaegt es fester.
class DrumPad : public juce::Component
{
public:
    DrumPad (NeonForgeProcessor& p, int i) : proc (p), pad (i), label (drum::padNames()[i]), seen (p.drums.hits[(size_t) i].load())
    { key = juce::MidiMessage::getMidiNoteName (drum::firstNote + i, true, true, 4); }

    void paint (juce::Graphics& g) override
    {
        using namespace NeonColours;
        const juce::Colour c = std::array<juce::Colour, 4> { magenta, cyan, violet, juce::Colour (0xffffb340) }[(size_t) drum::groupOf (pad)];
        auto r = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colour (0xff0a0b14).withAlpha (0.5f).interpolatedWith (c, 0.12f + 0.75f * glow)); g.fillRoundedRectangle (r, 14.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.14f + 0.2f * glow), 0, r.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), 0, r.getCentreY(), false));
        g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.5f), 14.0f);
        if (isMouseOver()) { g.setColour (c); g.drawRoundedRectangle (r.reduced (0.5f), 14.0f, 1.4f); }
        else NeonGlass::specularRim (g, r, 14.0f, 0.8f);
        g.setColour (glow > 0.6f ? juce::Colours::black : text); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (label, getLocalBounds().withTrimmedBottom (12), juce::Justification::centred);
        g.setColour (glow > 0.6f ? juce::Colours::black : textDim); g.setFont (juce::FontOptions (10.5f));
        g.drawText (key, getLocalBounds().withTrimmedTop (getHeight() / 2 + 4), juce::Justification::centred);
    }
    void refresh()
    {
        const int now = proc.drums.hits[(size_t) pad].load();
        if (now != seen) { seen = now; glow = 1.0f; repaint(); }
        else if (glow > 0.0f) { glow = glow < 0.05f ? 0.0f : glow * 0.8f; repaint(); }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    std::function<void (int)> onEdit;
    void mouseDown (const juce::MouseEvent& e) override
    { if (e.mods.isPopupMenu()) { if (onEdit) onEdit (pad); return; } proc.keyboardState.noteOn (1, down = drum::firstNote + pad, juce::jlimit (0.35f, 1.0f, 1.05f - 0.7f * (float) e.y / (float) getHeight())); }
    void mouseUp (const juce::MouseEvent&) override { if (down >= 0) proc.keyboardState.noteOff (1, down, 0.0f); down = -1; }

private:
    NeonForgeProcessor& proc;
    int pad; juce::String label, key; int seen, down = -1; float glow = 0.0f;
};

// Seite DRUMS: 24 Pads, Kit-Auswahl und die Regler der Drum-Maschine.
class DrumPage : public PanelPage, private juce::Timer
{
public:
    explicit DrumPage (NeonForgeProcessor& p) : PanelPage (p)
    {
        using namespace NeonColours;
        combo ("drumKit"); combo ("drumSolo");
        for (int i = 0; i < drum::numPads; ++i) { pads.push_back (std::make_unique<DrumPad> (p, i)); pads.back()->onEdit = [this] (int k) { if (onEdit) onEdit (k); }; addAndMakeVisible (*pads.back()); }
        knob ("drumTune", "TUNE", cyan); knob ("drumDecay", "DECAY", cyan); knob ("drumPunch", "PUNCH", cyan); knob ("drumTone", "TONE", cyan); knob ("drumCrunch", "CRUNCH", cyan);
        knob ("drumLv0", "KICK", magenta); knob ("drumLv1", "SNARE", magenta); knob ("drumLv2", "HATS", magenta); knob ("drumLv3", "PERC", magenta);
    }
    std::function<void (int)> onEdit;            // Rechtsklick auf ein Pad: eigene Regler dieses Klangs
    void visibilityChanged() override { if (isVisible()) startTimerHz (30); else stopTimer(); }

    void resized() override
    {
        using namespace NeonColours;
        panels.clear(); glass.invalidate();
        auto area = getLocalBounds(); const int gap = 10;
        auto low = area.removeFromBottom (area.getHeight() * 28 / 100); area.removeFromBottom (gap);
        panels.push_back ({ area, "DRUMS", magenta });
        combos["drumKit"]->setBounds (area.getRight() - 356, area.getY() + 4, 170, 22);
        combos["drumSolo"]->setBounds (area.getRight() - 178, area.getY() + 4, 166, 22);
        auto grid = area.reduced (10, 0).withTrimmedTop (34).withTrimmedBottom (8);
        const int cw = grid.getWidth() / 8, ch = grid.getHeight() / 3;
        for (int i = 0; i < drum::numPads; ++i)                 // tiefste Taste unten links
            pads[(size_t) i]->setBounds (grid.getX() + (i % 8) * cw, grid.getY() + (2 - i / 8) * ch, cw, ch);
        auto a = low.removeFromLeft (low.getWidth() * 55 / 100); low.removeFromLeft (gap);
        section (a, "SOUND", cyan, { "drumTune", "drumDecay", "drumPunch", "drumTone", "drumCrunch" });
        section (low, "LEVELS", magenta, { "drumLv0", "drumLv1", "drumLv2", "drumLv3" });
    }

private:
    void timerCallback() override
    {
        const bool on = proc.drumsOn(); const float want = on ? 1.0f : 0.4f;
        for (auto& p : pads) { if (p->getAlpha() < want - 0.01f || p->getAlpha() > want + 0.01f) p->setAlpha (want); p->refresh(); }
    }
    std::vector<std::unique_ptr<DrumPad>> pads;
};
