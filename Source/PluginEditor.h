#pragma once

#include "PluginProcessor.h"

//==============================================================================
namespace NeonColours
{
    const juce::Colour bg       { 0xff07080d };
    const juce::Colour panel    { 0xff11131c };
    const juce::Colour panelHi  { 0xff1a1d2b };
    const juce::Colour outline  { 0xff262a3d };
    const juce::Colour cyan     { 0xff00e5ff };
    const juce::Colour magenta  { 0xffff2bd6 };
    const juce::Colour violet   { 0xff8a5cff };
    const juce::Colour text     { 0xffd8dcf0 };
    const juce::Colour textDim  { 0xff7c8199 };
}

//==============================================================================
// Glas-Optik: farbige Lichtflecken im Hintergrund, darueber halbdurchsichtige Glasflaechen
// mit Glanzkante oben. Der Hintergrund wird einmal pro Groesse in ein Bild gerechnet.
namespace NeonGlass
{
    // Hintergrund wie ein iOS-Hintergrundbild: kraeftige, weiche Farbflaechen; ox/oy verschieben ihn fuer Unterseiten.
    inline void backdrop (juce::Graphics& g, float W, float H, float ox = 0.0f, float oy = 0.0f)
    {
        using namespace NeonColours;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0e0c22), 0, -oy, juce::Colour (0xff05060d), 0, H - oy, false));
        g.fillAll();
        auto blob = [&] (juce::Colour c, float x, float y, float rad, float a)
        {
            juce::ColourGradient gr (c.withAlpha (a), x - ox, y - oy, c.withAlpha (0.0f), x - ox + rad, y - oy, true);
            gr.addColour (0.45, c.withAlpha (a * 0.45f));
            g.setGradientFill (gr);
            g.fillAll();
        };
        blob (magenta, W * 0.88f, H * 0.04f, W * 0.46f, 0.36f);
        blob (cyan,    W * 0.04f, H * 0.28f, W * 0.40f, 0.28f);
        blob (violet,  W * 0.50f, H * 0.58f, W * 0.52f, 0.34f);
        blob (juce::Colour (0xff2b6bff), W * 0.30f, H * 0.02f, W * 0.30f, 0.22f);
        blob (cyan,    W * 0.98f, H * 0.86f, W * 0.30f, 0.20f);
        blob (magenta, W * 0.14f, H * 0.98f, W * 0.34f, 0.22f);
    }

    // Lichtkante wie bei Liquid Glass: hell oben links, schwaecher unten rechts.
    inline void specularRim (juce::Graphics& g, juce::Rectangle<float> r, float radius, float strength = 1.0f)
    {
        juce::Path rim; rim.addRoundedRectangle (r.reduced (0.6f), radius);
        juce::ColourGradient gr (juce::Colours::white.withAlpha (0.75f * strength), r.getX(), r.getY(),
                                 juce::Colours::white.withAlpha (0.32f * strength), r.getRight(), r.getBottom(), false);
        gr.addColour (0.30, juce::Colours::white.withAlpha (0.10f * strength));
        gr.addColour (0.70, juce::Colours::white.withAlpha (0.06f * strength));
        g.setGradientFill (gr);
        g.strokePath (rim, juce::PathStrokeType (1.2f));
    }

    // Liquid-Glass-Flaeche: weicher Schatten, klare Fuellung, Lichtbrechung am Rand, Glanz und Lichtkante.
    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, float radius = 22.0f, bool shadow = true)
    {
        r = r.reduced (2.0f);    // etwas mehr Luft zwischen den Flaechen
        juce::Path shape; shape.addRoundedRectangle (r, radius);
        if (shadow) juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 34, { 0, 12 }).drawForPath (g, shape);

        g.setColour (juce::Colour (0xff0b0c1a).withAlpha (0.38f));
        g.fillPath (shape);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.13f), 0, r.getY(),
                                                 juce::Colours::white.withAlpha (0.035f), 0, r.getBottom(), false));
        g.fillPath (shape);
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.16f), r.getX(), r.getY(),
                                                 accent.withAlpha (0.0f), r.getX() + r.getWidth() * 0.6f, r.getY() + r.getHeight() * 0.4f, true));
        g.fillPath (shape);

        {   // Lichtbrechung: der Rand wirkt dicker und heller als die Mitte
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (shape);
            for (int i = 0; i < 4; ++i)
            {
                const float inset = 1.5f + (float) i * 2.5f;
                g.setColour (juce::Colours::white.withAlpha (0.035f - 0.007f * (float) i));
                g.drawRoundedRectangle (r.reduced (inset), juce::jmax (2.0f, radius - inset), 3.0f);
            }
            auto top = r.withHeight (juce::jmin (r.getHeight() * 0.42f, 64.0f));
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.09f), 0, top.getY(),
                                                     juce::Colours::white.withAlpha (0.0f), 0, top.getBottom(), false));
            g.fillRect (top);
        }
        specularRim (g, r, radius);
    }

    // Kapsel fuer Knoepfe und Auswahlboxen (iOS-Stil, voll gerundet).
    inline void pill (juce::Graphics& g, juce::Rectangle<float> r, float /*radius*/, juce::Colour tint, float tintAlpha, juce::Colour border)
    {
        const float rad = r.getHeight() * 0.5f;
        g.setColour (juce::Colour (0xff0b0c1a).withAlpha (0.35f));
        g.fillRoundedRectangle (r, rad);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), 0, r.getY(),
                                                 juce::Colours::white.withAlpha (0.05f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        if (tintAlpha > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (tint.withAlpha (tintAlpha), 0, r.getY(), tint.withAlpha (tintAlpha * 0.6f), 0, r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
        }
        specularRim (g, r, rad, 0.8f);
        if (border.getAlpha() > 60) { g.setColour (border.withAlpha (0.55f)); g.drawRoundedRectangle (r.reduced (1.4f), rad - 1.4f, 1.0f); }
    }

    // Zwischenspeicher fuer Hintergrund und Glasflaechen (doppelte Aufloesung fuer scharfe Kanten).
    struct Cache
    {
        juce::Image img;
        int factor = 2;
        void invalidate() { img = {}; }
        template <typename Render>
        void draw (juce::Graphics& g, int w, int h, Render&& render)
        {
            if (w <= 0 || h <= 0) return;
            const float pixels = g.getInternalContext().getPhysicalPixelScaleFactor();      // grosses Fenster auf feinem Bildschirm: dreifach
            if (const int want = pixels > 2.05f ? 3 : 2; want != factor) { factor = want; img = {}; }
            if (img.isNull() || img.getWidth() != w * factor || img.getHeight() != h * factor)
            {
                img = juce::Image (juce::Image::ARGB, w * factor, h * factor, true);
                juce::Graphics ig (img);
                ig.addTransform (juce::AffineTransform::scale ((float) factor));
                render (ig);
            }
            g.drawImage (img, juce::Rectangle<float> (0, 0, (float) w, (float) h));
        }
    };
}

class NeonLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeonLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawCornerResizer (juce::Graphics&, int w, int h, bool over, bool dragging) override;
    juce::Font getTextButtonFont (juce::TextButton&, int height) override { return juce::FontOptions (juce::jmin (16.0f, (float) height * (height < 20 ? 0.7f : 0.6f))); }
    juce::Font getComboBoxFont (juce::ComboBox&) override       { return juce::FontOptions (13.0f, juce::Font::bold); }
    juce::Font getPopupMenuFont() override                      { return juce::FontOptions (14.0f); }
};

//==============================================================================
struct Knob : public juce::Component
{
    Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& name, juce::Colour accent);
    void resized() override;

    juce::Slider slider;
    juce::Label  label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

//==============================================================================
class ScopeView : public juce::Component
{
public:
    explicit ScopeView (NeonForgeProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void refresh();

private:
    NeonForgeProcessor& proc;
    std::array<float, 512> display {};
    float level = 0.0f, phase = 0.0f;
    bool wasSilent = false;
};

//==============================================================================
class StepButton : public juce::Button
{
public:
    StepButton (int idx, const std::atomic<int>& playing) : juce::Button ("step"), index (idx), playingStep (playing)
    {
        setClickingTogglesState (true);
    }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    int index;
    const std::atomic<int>& playingStep;
};

//==============================================================================
// Die ganze Oberflaeche in fester Entwurfsgroesse; das Fenster darum (NeonForgeEditor) vergroessert oder verkleinert sie.
class NeonForgeView : public juce::Component, private juce::Timer
{
public:
    explicit NeonForgeView (NeonForgeProcessor&);
    ~NeonForgeView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    juce::TextButton sizeButton;          // zeigt die Groesse in Prozent und oeffnet die Auswahl

private:
    void timerCallback() override;
    Knob* addKnob (const juce::String& id, const juce::String& name, juce::Colour accent);
    juce::ComboBox* addCombo (const juce::String& id);
    juce::ToggleButton* addToggle (const juce::String& id, const juce::String& text);
    void showPresetName();
    void showPage (int page);        // 0 Hauptseite, 1 Regler, 2 Matrix, 3 Presets, 4 Drums, 5 Groove, 6 Live, 7 Sound
    void updateModRings();

    struct Panel { juce::Rectangle<int> area; juce::String title; juce::Colour accent; };

    NeonForgeProcessor& proc;
    NeonLookAndFeel lnf;

    ScopeView scope;
    juce::TextButton presetButton, prevButton { "<" }, nextButton { ">" }, undoButton { "UNDO" }, redoButton { "REDO" }, diceButton { "VARIATION" };
    std::unique_ptr<juce::TooltipWindow> tips;

    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<juce::ComboBox>> combos;
    std::map<juce::String, std::unique_ptr<juce::ToggleButton>> toggles;
    std::vector<std::unique_ptr<StepButton>> steps, arpSteps;

    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;

    std::unique_ptr<juce::MidiKeyboardComponent> keyboard;
    juce::Label midiStatus;
    static constexpr int keyboardHeight = 80;
    int keyOctave = 4;                    // Oktave der PC-Tasten, Z und X verschieben sie

    std::vector<Panel> panels;
    NeonGlass::Cache glass;

    // Licht, das auf den Klang reagiert: Logo, Titelpunkte und ein Lichtlauf auf den Glaskanten
    void updateLights();
    void repaintLights();
    float lightOf (const Panel&) const;
    float glow = 0.0f, flow = 0.0f, arpFlash = 0.0f, gateFlash = 0.0f;
    int lastArpStep = -1, lastGateStep = -1;
    bool lightsOn = false;
    int activePage = 0, shownGateStep = -1, shownArpStep = -1;
    std::unique_ptr<juce::Component> pages[7];        // Regler, Matrix (ExtraPage.h), Presets (PresetBrowser.h), Drums (ExtraPage.h), Groove (GroovePage.h), Live (LivePage.h), Sound (SoundPage.h)
    static constexpr int buttonPage[6] { 1, 2, 4, 5, 6, 7 };
    juce::ToggleButton pageButtons[6];
    bool drumsShown = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeonForgeView)
};

//==============================================================================
// Das Fenster: beliebig gross ziehbar bei festem Seitenverhaeltnis, die Groesse bleibt gespeichert.
class NeonForgeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit NeonForgeEditor (NeonForgeProcessor&);
    ~NeonForgeEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (NeonColours::bg); }
    void resized() override;

    static constexpr float minScale = 0.5f, maxScale = 2.5f;
    float scale() const { return (float) getWidth() / (float) view.getWidth(); }
    void setScale (float newScale);
    float largestScale() const;           // was auf den Bildschirm passt
    NeonForgeView view;

private:
    void timerCallback() override;        // speichert die Groesse, sobald das Ziehen aufhoert
    void showSizeMenu();
    NeonForgeProcessor& proc;
    void save();
    bool ready = false;
    float openedAt = 1.0f;                // nur was der Nutzer aendert, wird gespeichert

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NeonForgeEditor)
};
