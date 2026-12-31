#pragma once

#include "GroovePage.h"

// Seite SOUND: Filter und Effekte je Instrument. Oben jedes Drum einzeln, unten der Synth mit zweitem Filter, Effekten und Klavier.
namespace sound
{
// Auswahl eines Drums: leuchtet bei jedem Schlag, ein Punkt zeigt veraenderte Klaenge
class PadPick : public juce::Component
{
public:
    PadPick (NeonForgeProcessor& p, int i) : proc (p), pad (i), label (drum::padNames()[i]) {}
    std::function<void()> onPick;
    void paint (juce::Graphics& g) override
    {
        using namespace NeonColours;
        const juce::Colour c = std::array<juce::Colour, 4> { magenta, violet, cyan, juce::Colour (0xffffb340) }[(size_t) drum::groupOf (pad)];
        const auto r = getLocalBounds().toFloat().reduced (2.0f); const float rad = r.getHeight() * 0.5f;
        g.setColour (juce::Colour (0xff0a0b14).withAlpha (0.5f).interpolatedWith (c, chosen ? 0.85f : 0.12f + 0.5f * glow)); g.fillRoundedRectangle (r, rad);
        if (isMouseOver() && ! chosen) { g.setColour (c); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.3f); } else NeonGlass::specularRim (g, r, rad, 0.7f);
        g.setColour (chosen ? juce::Colours::black : text); g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawFittedText (label, getLocalBounds().reduced (10, 0), juce::Justification::centred, 1, 0.8f);
        if (edited) { g.setColour (chosen ? juce::Colours::black : c.brighter (0.4f)); g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ r.getX() + 8.0f, r.getCentreY() })); }
    }
    void refresh (bool isChosen)
    {
        const int now = proc.drums.hits[(size_t) pad].load() + proc.beatHits (pad); const bool e = proc.padIsEdited (pad); const float was = glow;
        if (now != seen) { seen = now; glow = 1.0f; } else glow = glow < 0.05f ? 0.0f : glow * 0.8f;
        if (e != edited || isChosen != chosen || ! juce::exactlyEqual (glow, was)) { edited = e; chosen = isChosen; repaint(); }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { if (onPick) onPick(); }
private:
    NeonForgeProcessor& proc; int pad; juce::String label; int seen = 0; bool chosen = false, edited = false; float glow = 0;
};
}

class SoundPage : public PanelPage, private juce::Timer
{
public:
    explicit SoundPage (NeonForgeProcessor& p) : PanelPage (p)
    {
        using namespace NeonColours;
        for (int i = 0; i < drum::numPads; ++i)
        {
            picks.push_back (std::make_unique<sound::PadPick> (p, i)); picks.back()->onPick = [this, i] { select (i); proc.editPad (i, true); }; addAndMakeVisible (*picks.back());
        }
        combo ("padEchoTime"); combos["padEchoTime"]->setTooltip ("Time between the echoes of all drums");
        play.setButtonText ("HEAR"); play.setTooltip ("Play this drum"); play.onClick = [this] { proc.editPad (pad, true); }; addAndMakeVisible (play);
        clear.setButtonText ("RESET"); clear.setTooltip ("Put this drum back to normal"); clear.onClick = [this] { proc.resetPad (pad); refresh(); }; addAndMakeVisible (clear);

        combo ("flt2Type"); combo ("fxRate");
        combos["fxRate"]->setTooltip ("Speed of WOBBLE and AUTO PAN, in time with the song");
        knob ("flt2Cut", "CUTOFF", cyan); knob ("flt2Reso", "RESO", cyan); knob ("flt2Env", "FOLLOW", cyan); knob ("flt2Wob", "WOBBLE", cyan); knob ("flt2Mix", "MIX", cyan);
        knob ("fxGrit", "GRIT", magenta); knob ("fxFlange", "FLANGER", magenta); knob ("fxPan", "AUTO PAN", magenta); knob ("fxAir", "AIR", magenta); knob ("fxMono", "MONO BASS", magenta);
        knob ("pnoHammer", "HAMMER", violet); knob ("pnoRing", "RING", violet); knob ("pnoBody", "BODY", violet); knob ("pnoMetal", "METAL", violet);
        auto tip = [this] (const char* id, const char* t) { knobs[id]->slider.setTooltip (t); };
        tip ("flt2Env", "Loud notes open the filter, turned left they close it"); tip ("flt2Wob", "Moves the cutoff in time with the song");
        tip ("fxGrit", "Distorts everything above the bass, the low end stays clean"); tip ("fxAir", "Fresh highs"); tip ("fxMono", "Pulls the low end to the centre");
        tip ("pnoHammer", "Noise of the hammers"); tip ("pnoRing", "How long the strings ring"); tip ("pnoBody", "Right: warm and round. Left: thin and bright."); tip ("pnoMetal", "Stretches the overtones towards bells and metal");
        select (0);
    }
    void visibilityChanged() override { if (isVisible()) { refresh(); startTimerHz (30); } else stopTimer(); }

    void select (int newPad)
    {
        using namespace NeonColours;
        pad = juce::jlimit (0, drum::numPads - 1, newPad);
        static constexpr const char* names[drum::numPadValues] { "", "", "CUTOFF", "RESO", "ENV", "DRIVE", "CRUSH", "ECHO", "REVERB", "TUNE", "DECAY", "PUNCH", "PAN", "VOLUME" };
        for (int v = drum::pCut; v < drum::numPadValues; ++v)
        {
            auto& k = padKnobs[(size_t) v]; k = std::make_unique<Knob> (proc.apvts, drum::padId (v, pad), names[v], v <= drum::pEnv ? cyan : v <= drum::pSpace ? violet : magenta); addAndMakeVisible (*k);
        }
        padKnobs[drum::pEnv]->slider.setTooltip ("The filter starts higher or lower and moves back as the drum fades");
        for (int v : { drum::pKit, drum::pFilter })
        {
            auto& c = padCombos[(size_t) v]; padAtt[(size_t) v].reset(); c = std::make_unique<juce::ComboBox>();
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (drum::padId (v, pad)))) c->addItemList (choice->choices, 1);
            addAndMakeVisible (*c); padAtt[(size_t) v] = std::make_unique<APVTS::ComboBoxAttachment> (proc.apvts, drum::padId (v, pad), *c);
        }
        padCombos[drum::pKit]->setTooltip ("Take this drum from another kit");
        if (! getLocalBounds().isEmpty()) resized();
        refresh(); repaint();
    }
    int selected() const { return pad; }

    void refresh()
    {
        for (int i = 0; i < drum::numPads; ++i) picks[(size_t) i]->refresh (i == pad);
        auto value = [this] (const juce::String& id) { return proc.apvts.getRawParameterValue (id)->load(); };
        auto dim = [] (juce::Component& c, bool on) { const float a = on ? 1.0f : 0.35f; if (std::abs (c.getAlpha() - a) > 0.01f) c.setAlpha (a); };      // Regler ohne Wirkung abblenden
        const bool f = value (drum::padId (drum::pFilter, pad)) > 0.5f, f2 = value ("flt2Type") > 0.5f, piano = value ("osc1Wave") > (float) pianoWave - 0.5f || value ("osc2Wave") > (float) pianoWave - 0.5f;
        for (int v : { drum::pCut, drum::pReso, drum::pEnv }) dim (*padKnobs[(size_t) v], f);
        for (auto id : { "flt2Cut", "flt2Reso", "flt2Env", "flt2Wob", "flt2Mix" }) dim (*knobs[id], f2);
        for (auto id : { "pnoHammer", "pnoRing", "pnoBody", "pnoMetal" }) dim (*knobs[id], piano);
    }

    void resized() override
    {
        using namespace NeonColours;
        panels.clear(); glass.invalidate();
        auto area = getLocalBounds(); const int gap = 10;
        auto top = area.removeFromTop (area.getHeight() * 60 / 100); area.removeFromTop (gap);

        auto list = top.removeFromLeft (336); top.removeFromLeft (gap);
        panels.push_back ({ list, "DRUMS", magenta });
        auto in = list.reduced (12, 0).withTrimmedTop (34).withTrimmedBottom (12);
        const int cw = in.getWidth() / 3, ch = in.getHeight() / 8;
        for (int i = 0; i < drum::numPads; ++i) picks[(size_t) i]->setBounds (in.getX() + (i % 3) * cw, in.getY() + (i / 3) * ch, cw, ch);

        panels.push_back ({ top, drum::padNames()[pad].toUpperCase(), magenta });
        auto h = top.withHeight (32).withTrimmedLeft (130).withTrimmedRight (12).withSizeKeepingCentre (top.getWidth() - 142, 24).translated (0, 1);
        auto place = [&h] (juce::Component& c, int w) { c.setBounds (h.removeFromLeft (w)); h.removeFromLeft (6); };
        place (*padCombos[drum::pKit], 156); place (*padCombos[drum::pFilter], 108); place (*combos["padEchoTime"], 116); clear.setBounds (h.removeFromRight (66)); h.removeFromRight (6); play.setBounds (h.removeFromRight (58));
        in = top.reduced (12, 0).withTrimmedTop (40).withTrimmedBottom (8);
        auto row = [this] (juce::Rectangle<int> r, std::initializer_list<int> ids)
        { const int w = r.getWidth() / (int) ids.size(); for (int v : ids) padKnobs[(size_t) v]->setBounds (r.removeFromLeft (w).withSizeKeepingCentre (juce::jmin (w, 100), juce::jmin (r.getHeight(), 130))); };
        row (in.removeFromTop (in.getHeight() / 2), { drum::pCut, drum::pReso, drum::pEnv, drum::pDrive, drum::pCrush, drum::pEcho, drum::pSpace });
        row (in, { drum::pTune, drum::pDecay, drum::pPunch, drum::pPan, drum::pLevel });

        const int unit = (area.getWidth() - 2 * gap) / 14;
        auto a = area.removeFromLeft (unit * 5); area.removeFromLeft (gap); auto b = area.removeFromLeft (unit * 5); area.removeFromLeft (gap);
        section (a, "SYNTH FILTER 2", cyan, { "flt2Cut", "flt2Reso", "flt2Env", "flt2Wob", "flt2Mix" });
        combos["flt2Type"]->setBounds (a.getRight() - 212, a.getY() + 5, 106, 22); combos["fxRate"]->setBounds (a.getRight() - 100, a.getY() + 5, 90, 22);
        section (b, "SYNTH EFFECTS", magenta, { "fxGrit", "fxFlange", "fxPan", "fxAir", "fxMono" });
        section (area, "PIANO", violet, { "pnoHammer", "pnoRing", "pnoBody", "pnoMetal" });
    }

private:
    void timerCallback() override { refresh(); }
    int pad = 0;
    std::vector<std::unique_ptr<sound::PadPick>> picks;
    std::array<std::unique_ptr<Knob>, drum::numPadValues> padKnobs;
    std::array<std::unique_ptr<juce::ComboBox>, 2> padCombos; std::array<std::unique_ptr<APVTS::ComboBoxAttachment>, 2> padAtt;      // Attachment stirbt vor der Box
    juce::TextButton play, clear;
};
