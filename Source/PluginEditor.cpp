#include "PluginEditor.h"
#include "Presets.h"
#include "ExtraPage.h"
#include "GroovePage.h"
#include "LivePage.h"
#include "SoundPage.h"
#include "PresetBrowser.h"

using namespace NeonColours;

//==============================================================================
NeonLookAndFeel::NeonLookAndFeel()
{
    setColour (juce::ComboBox::textColourId, text);
    setColour (juce::ComboBox::arrowColourId, cyan);
    setColour (juce::PopupMenu::backgroundColourId, panelHi);
    setColour (juce::PopupMenu::textColourId, text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, magenta.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::PopupMenu::headerTextColourId, cyan);
    setColour (juce::TextButton::textColourOffId, text);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::Label::textColourId, textDim);
    setColour (juce::BubbleComponent::backgroundColourId, panelHi);
    setColour (juce::BubbleComponent::outlineColourId, cyan);
    setColour (juce::TooltipWindow::textColourId, text);
}

void NeonLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& s)
{
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float size   = juce::jmin (bounds.getWidth(), bounds.getHeight());
    bounds = bounds.withSizeKeepingCentre (size, size);
    const auto c       = bounds.getCentre();
    const float radius = size * 0.5f;
    const float angle  = startAngle + pos * (endAngle - startAngle);
    const float trackW = juce::jmax (2.5f, radius * 0.13f);
    const float arcR   = radius - trackW;

    // body: Glaskugel mit Schatten, Farbschimmer und Glanzlicht
    const auto bodyR = bounds.reduced (trackW * 1.8f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (bodyR.translated (0.0f, 2.5f).expanded (1.0f));
    g.setColour (juce::Colour (0xff0b0c1a).withAlpha (0.55f));
    g.fillEllipse (bodyR);
    juce::ColourGradient body (juce::Colours::white.withAlpha (0.20f), c.x - radius * 0.4f, c.y - radius * 0.6f,
                               juce::Colours::white.withAlpha (0.03f), c.x + radius * 0.5f, c.y + radius, false);
    g.setGradientFill (body);
    g.fillEllipse (bodyR);
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.0f), c.x, c.y - bodyR.getHeight() * 0.1f,
                                             accent.withAlpha (0.18f), c.x, bodyR.getBottom(), false));
    g.fillEllipse (bodyR);
    {
        auto gloss = bodyR.reduced (bodyR.getWidth() * 0.14f, 0).withHeight (bodyR.getHeight() * 0.5f).translated (0.0f, bodyR.getHeight() * 0.04f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.30f), c.x, gloss.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), c.x, gloss.getBottom(), false));
        g.fillEllipse (gloss);
    }
    {   // Lichtkante: hell oben links, schwach unten rechts
        juce::ColourGradient rim (juce::Colours::white.withAlpha (0.75f), bodyR.getX(), bodyR.getY(),
                                  juce::Colours::white.withAlpha (0.28f), bodyR.getRight(), bodyR.getBottom(), false);
        rim.addColour (0.45, juce::Colours::white.withAlpha (0.06f));
        g.setGradientFill (rim);
        g.drawEllipse (bodyR.reduced (0.5f), 1.1f);
    }

    // track
    juce::Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.strokePath (track, juce::PathStrokeType (trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc (bipolar params start from the middle)
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from   = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;

    if (std::abs (angle - from) > 0.001f)
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, from, angle, true);

        for (int i = 3; i >= 1; --i)   // glow
        {
            g.setColour (accent.withAlpha (0.07f * (float) (4 - i)));
            g.strokePath (arc, juce::PathStrokeType (trackW + (float) i * 4.0f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }

        juce::ColourGradient grad (accent, c.x - radius, c.y, accent.interpolatedWith (magenta, 0.6f), c.x + radius, c.y, false);
        g.setGradientFill (grad);
        g.strokePath (arc, juce::PathStrokeType (trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Modulation aus der Matrix: duenner Bogen aussen
    if (const float amt = (float) s.getProperties().getWithDefault ("mod", 0.0f); std::abs (amt) > 0.001f)
    {
        const float to = juce::jlimit (startAngle, endAngle, angle + amt * (endAngle - startAngle));
        juce::Path ring; ring.addCentredArc (c.x, c.y, radius + 0.5f, radius + 0.5f, 0.0f, juce::jmin (angle, to), juce::jmax (angle, to), true);
        g.setColour (juce::Colour (0xffffb020)); g.strokePath (ring, juce::PathStrokeType (2.0f));
    }

    // pointer
    const float pr = arcR - trackW * 2.2f;
    const juce::Point<float> tip (c.x + pr * std::sin (angle), c.y - pr * std::cos (angle));
    const juce::Point<float> inner (c.x + pr * 0.35f * std::sin (angle), c.y - pr * 0.35f * std::cos (angle));
    g.setColour (accent.withAlpha (0.25f));
    g.drawLine ({ inner, tip }, 6.0f);
    g.setColour (juce::Colours::white);
    g.drawLine ({ inner, tip }, 2.0f);
}

void NeonLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto accent = s.findColour (juce::Slider::trackColourId);
    const float cy = (float) y + (float) h * 0.5f, mid = s.getMinimum() < 0.0 ? (float) x + (float) w * 0.5f : (float) x;      // Pegel fuellen sich von links
    g.setColour (outline);
    g.fillRoundedRectangle ((float) x, cy - 2.5f, (float) w, 5.0f, 2.5f);
    g.fillRect (mid - 0.5f, cy - 6.0f, 1.0f, 12.0f);
    g.setColour (accent);
    g.fillRoundedRectangle (juce::jmin (mid, pos), cy - 2.5f, std::abs (pos - mid), 5.0f, 2.5f);
    g.setColour (accent.withAlpha (0.25f));
    g.fillEllipse (pos - 9.0f, cy - 9.0f, 18.0f, 18.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (pos - 5.0f, cy - 5.0f, 10.0f, 10.0f);
}

void NeonLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    NeonGlass::pill (g, r, 6.0f, cyan, box.isMouseOver() ? 0.10f : 0.0f,
                     box.isMouseOver() ? cyan : juce::Colours::white.withAlpha (0.16f));

    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (cyan);
    g.fillPath (arrow);
}

void NeonLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 0, box.getWidth() - 24, box.getHeight());
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

void NeonLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.5f);
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::ToggleButton::tickColourId);

    if (on)
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (accent.withAlpha (0.07f * (float) (4 - i)));
            g.fillRoundedRectangle (r.expanded ((float) i * 0.8f), 7.0f + (float) i * 0.8f);
        }
    NeonGlass::pill (g, r, 7.0f, accent, on ? 0.38f : (highlighted ? 0.06f : 0.0f),
                     on ? accent : (highlighted ? textDim : juce::Colours::white.withAlpha (0.16f)));

    g.setColour (on ? juce::Colours::white : textDim);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

void NeonLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    NeonGlass::pill (g, r, 6.0f, cyan, down ? 0.30f : (highlighted ? 0.10f : 0.0f),
                     highlighted ? cyan : juce::Colours::white.withAlpha (0.16f));
}

void NeonLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    if (e.findParentComponentOfClass<juce::AlertWindow>() != nullptr) { LookAndFeel_V4::fillTextEditorBackground (g, w, h, e); return; }
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (e.findColour (juce::TextEditor::backgroundColourId));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
}

void NeonLookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& e)
{
    if (e.findParentComponentOfClass<juce::AlertWindow>() != nullptr) { LookAndFeel_V4::drawTextEditorOutline (g, w, h, e); return; }
    const auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    const float rad = r.getHeight() * 0.5f;
    NeonGlass::specularRim (g, r, rad, 0.8f);
    if (e.hasKeyboardFocus (true)) { g.setColour (e.findColour (juce::TextEditor::focusedOutlineColourId).withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (1.0f), rad - 1.0f, 1.4f); }
}

void NeonLookAndFeel::drawCornerResizer (juce::Graphics& g, int w, int h, bool over, bool dragging)
{
    g.setColour (over || dragging ? cyan : juce::Colours::white.withAlpha (0.45f));
    for (float d : { 0.25f, 0.55f })
        g.drawLine ((float) w * d, (float) h - 2.0f, (float) w - 2.0f, (float) h * d, 1.6f);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& name, juce::Colour accent)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setPopupDisplayEnabled (true, true, nullptr);
    slider.setDoubleClickReturnValue (true, (double) s.getParameterRange (id).convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.setMouseDragSensitivity (220);
    addAndMakeVisible (slider);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    label.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);

    // lesbare Werte mit Einheit
    const auto range = s.getParameterRange (id);
    if (range.interval < 0.99f || id == "tempo")
    {
        const bool time = juce::StringArray { "fltA", "fltD", "fltR", "ampA", "ampD", "ampR", "modA", "modD", "modR", "pitchTime", "lfoFade" }.contains (id);
        const bool hz = id == "fltCutoff" || id.endsWithIgnoreCase ("Rate"), dB = id == "master" || id.startsWith ("eq"), unit = range.end <= 2.0f && ! time && ! hz;
        slider.textFromValueFunction = [=] (double v) -> juce::String
        {
            if (time)  return v < 1.0 ? juce::String (v * 1000.0, v < 0.01 ? 1 : 0) + " ms" : juce::String (v, 2) + " s";
            if (hz)    return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " kHz" : juce::String (v, v < 20.0 ? 2 : 0) + " Hz";
            if (dB)    return juce::String (v, 1) + " dB";
            if (unit)  return juce::String (juce::roundToInt (v * 100.0)) + " %";
            if (id == "tempo") return juce::String (juce::roundToInt (v)) + " BPM";
            return juce::String (v, 1);
        };
        slider.updateText();
    }
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromBottom (15));
    slider.setBounds (r);
}

//==============================================================================
void ScopeView::refresh()
{
    const int wp = proc.scopeWritePos.load();
    constexpr int N = NeonForgeProcessor::scopeSize;
    const int span = (int) display.size();

    // find a rising zero crossing for a stable picture
    int start = (wp - span - 1 + N) % N;
    for (int k = 0; k < N - span * 2; ++k)
    {
        const int i0 = (wp - span - 2 - k + 2 * N) % N;
        const int i1 = (i0 + 1) % N;
        if (proc.scopeData[(size_t) i0] <= 0.0f && proc.scopeData[(size_t) i1] > 0.0f)
        {
            start = i1;
            break;
        }
    }

    for (int i = 0; i < span; ++i)
        display[(size_t) i] = proc.scopeData[(size_t) ((start + i) % N)];

    level = juce::jmax (proc.outputLevel.load(), level * 0.9f);
    phase += 0.012f + 0.03f * level;           // das Licht im Glas fliesst schneller, wenn es lauter wird
    if (phase > juce::MathConstants<float>::twoPi * 100.0f) phase = 0.0f;

    // bei Stille nur einmal zeichnen, sonst kostet die Anzeige dauernd Rechenzeit
    const bool silent = level < 0.0005f && std::all_of (display.begin(), display.end(), [] (float v) { return std::abs (v) < 0.0005f; });
    if (! (silent && wasSilent)) repaint();
    wasSilent = silent;
}

void ScopeView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // die Glasflaeche darunter zeichnet der Editor (zwischengespeichert)

    // fliessendes Licht im Glas, heller beim Spielen
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (r.reduced (1.0f), 20.0f);
        g.reduceClipRegion (clip);
        const float lv = juce::jlimit (0.0f, 1.0f, level * 1.6f);
        auto light = [&] (juce::Colour c, float x, float a)
        {
            const float cx = r.getX() + r.getWidth() * x, cy = r.getCentreY();
            g.setGradientFill (juce::ColourGradient (c.withAlpha (a), cx, cy, c.withAlpha (0.0f), cx + r.getWidth() * 0.22f, cy, true));
            g.fillRect (r);
        };
        light (cyan,    0.5f + 0.42f * std::sin (phase * 0.7f),        0.05f + 0.30f * lv);
        light (magenta, 0.5f + 0.42f * std::sin (phase * 0.53f + 2.1f), 0.04f + 0.28f * lv);
        light (violet,  0.5f + 0.42f * std::sin (phase * 0.31f + 4.0f), 0.03f + 0.20f * lv);
    }

    // grid
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (int i = 1; i < 12; ++i)
        g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / 12.0f), r.getY() + 6, r.getBottom() - 6);
    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) i / 4.0f), r.getX() + 6, r.getRight() - 6);

    // waveform
    juce::Path wave;
    const float midY = r.getCentreY(), amp = r.getHeight() * 0.42f;
    for (size_t i = 0; i < display.size(); ++i)
    {
        const float px = r.getX() + r.getWidth() * (float) i / (float) (display.size() - 1);
        const float py = midY - juce::jlimit (-1.0f, 1.0f, display[i]) * amp;
        if (i == 0) wave.startNewSubPath (px, py); else wave.lineTo (px, py);
    }

    juce::ColourGradient grad (cyan, r.getX(), 0, magenta, r.getRight(), 0, false);
    grad.addColour (0.5, violet);
    const float boost = 1.0f + 1.5f * juce::jlimit (0.0f, 1.0f, level * 1.6f);
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (cyan.interpolatedWith (magenta, 0.5f).withAlpha (juce::jmin (0.5f, 0.06f * boost * (float) (5 - i))));
        g.strokePath (wave, juce::PathStrokeType ((float) i * 3.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setGradientFill (grad);
    g.strokePath (wave, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // level meter
    auto meter = r.removeFromRight (10.0f).reduced (2.0f, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRoundedRectangle (meter, 3.0f);
    auto lvl = meter.withTop (meter.getBottom() - meter.getHeight() * juce::jlimit (0.0f, 1.0f, level));
    g.setGradientFill (juce::ColourGradient (magenta, meter.getX(), meter.getY(), cyan, meter.getX(), meter.getBottom(), false));
    g.fillRoundedRectangle (lvl, 3.0f);
}

//==============================================================================
void StepButton::paintButton (juce::Graphics& g, bool highlighted, bool)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();
    const bool playing = playingStep.load() == index;
    const auto accent = (index % 4 == 0) ? magenta : violet;

    if (on)
    {
        g.setColour ((playing ? cyan : accent).withAlpha (playing ? 0.45f : 0.18f));
        g.fillRoundedRectangle (r.expanded (playing ? 2.0f : 1.0f), 9.0f);
    }

    // Glaswuerfel: farbige Fuellung, Glanz oben, helle Kante
    g.setColour (on ? (playing ? cyan : accent).withAlpha (0.85f) : juce::Colour (0xff0a0b14).withAlpha (0.55f));
    g.fillRoundedRectangle (r, 8.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (on ? 0.40f : 0.14f), 0, r.getY(),
                                             juce::Colours::white.withAlpha (0.0f), 0, r.getCentreY() + 2.0f, false));
    g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.55f), 8.0f);
    if (playing) { g.setColour (juce::Colours::white); g.drawRoundedRectangle (r, 8.0f, 1.6f); }
    else NeonGlass::specularRim (g, r, 8.0f, highlighted ? 1.0f : (on ? 0.8f : 0.5f));
}

//==============================================================================
NeonForgeView::NeonForgeView (NeonForgeProcessor& p)
    : proc (p), scope (p)
{
    setLookAndFeel (&lnf);

    addAndMakeVisible (scope);

    // --- preset bar
    pages[0] = std::make_unique<ExtraPage> (proc);
    pages[1] = std::make_unique<ModPage> (proc);
    auto browser = std::make_unique<PresetBrowser> (proc);
    auto* br = browser.get();
    br->onClose = [this, br] { br->clearSearch(); showPage (proc.drumsOn() ? 4 : 0); };
    pages[2] = std::move (browser);
    auto drumsPage = std::make_unique<DrumPage> (proc); auto groovePage = std::make_unique<GroovePage> (proc); auto soundPage = std::make_unique<SoundPage> (proc);
    auto edit = [this, sp = soundPage.get()] (int pad) { sp->select (pad); showPage (7); };
    drumsPage->onEdit = edit; groovePage->beat.onEdit = edit;
    pages[3] = std::move (drumsPage); pages[4] = std::move (groovePage); pages[6] = std::move (soundPage);
    pages[5] = std::make_unique<LivePage> (proc);

    for (auto* b : { &presetButton, &prevButton, &nextButton, &undoButton, &redoButton, &diceButton, &sizeButton }) addAndMakeVisible (*b);
    presetButton.onClick = [this, br] { const bool open = activePage != 3; if (open) br->refresh(); else br->clearSearch(); showPage (open ? 3 : proc.drumsOn() ? 4 : 0); if (open && isShowing()) br->focusSearch(); };
    prevButton.onClick = [br] { br->step (-1); };
    nextButton.onClick = [br] { br->step (1); };
    undoButton.onClick = [this] { proc.undo(); };
    redoButton.onClick = [this] { proc.redo(); };
    diceButton.onClick = [this] { proc.randomise(); };
    presetButton.setTooltip ("Search, load and save presets");
    undoButton.setTooltip ("Undo the last step");
    redoButton.setTooltip ("Redo what you have undone");
    sizeButton.setTooltip ("Window size. You can also drag the bottom right corner.");
    sizeButton.setButtonText ("100 %");
    diceButton.setTooltip ("Randomize the current sound");
    tips = std::make_unique<juce::TooltipWindow> (this, 600);

    // --- oscillators
    for (int o = 1; o <= 2; ++o)
    {
        const juce::String pre = "osc" + juce::String (o);
        const auto accent = o == 1 ? cyan : magenta;
        addCombo (pre + "Wave");
        addKnob (pre + "Oct",    "OCT",    accent);
        addKnob (pre + "Semi",   "SEMI",   accent);
        addKnob (pre + "Voices", "VOICES", accent);
        addKnob (pre + "Detune", "DETUNE", accent);
        addKnob (pre + "Spread", "WIDTH",  accent);
        addKnob (pre + "Level",  "LEVEL",  accent);
        addKnob (pre + "Pos",    "WAVE",   accent);
    }

    addKnob ("subLevel",   "SUB",   violet);
    addKnob ("noiseLevel", "NOISE", violet);
    addKnob ("glide",      "GLIDE", violet);
    addKnob ("lfoRate",    "RATE",  violet);
    addKnob ("lfoCut",     "> CUT", violet);
    addKnob ("lfoPitch",   "> PITCH", violet);

    addCombo ("fltMode");
    addKnob ("fltCutoff", "CUTOFF", cyan);
    addKnob ("fltReso",   "RESO",   cyan);
    addKnob ("fltDrive",  "DRIVE",  cyan);
    addKnob ("fltEnv",    "ENV",    cyan);
    addKnob ("keyTrack",  "KEY",    cyan);

    for (auto id : { "fltA", "fltD", "fltS", "fltR" })
        addKnob (id, juce::String::charToString (id[3]), violet);
    for (auto id : { "ampA", "ampD", "ampS", "ampR" })
        addKnob (id, juce::String::charToString (id[3]), magenta);

    addToggle ("arpOn", "ARP");
    addCombo ("arpMode");
    addCombo ("arpRate");
    addKnob ("arpOct",  "OCTAVES", cyan);
    addKnob ("arpGate", "GATE",    cyan);
    addToggle ("arpLatch", "LATCH");
    addKnob ("arpSwing", "SWING", cyan);
    addKnob ("arpLen",   "STEPS", cyan);
    addCombo ("arpVel");
    addCombo ("chordMode");
    addCombo ("arpStart");
    combos["arpStart"]->setTooltip ("Key: the arp starts when you press a key. Song Grid: while the song plays, its steps follow the song's beat.");
    for (int i = 0; i < 16; ++i)
    {
        auto b = std::make_unique<StepButton> (i, proc.currentArpStep);
        addAndMakeVisible (*b);
        buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            proc.apvts, "arpStep" + juce::String (i), *b));
        arpSteps.push_back (std::move (b));
    }

    addToggle ("gateOn", "GATE");
    addCombo ("gateRate");
    addKnob ("gateDepth",  "DEPTH",  magenta);
    addKnob ("gateLen",    "LENGTH", magenta);
    addKnob ("gateSmooth", "SMOOTH", magenta);

    for (int i = 0; i < 16; ++i)
    {
        auto b = std::make_unique<StepButton> (i, proc.currentGateStep);
        addAndMakeVisible (*b);
        buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            proc.apvts, "gateStep" + juce::String (i), *b));
        steps.push_back (std::move (b));
    }

    addKnob ("distDrive", "DRIVE",  magenta);
    addKnob ("distMix",   "DIST",   magenta);
    addKnob ("chorusMix", "CHORUS", violet);
    addCombo ("dlyTime");
    addKnob ("dlyFb",     "FEEDBK", cyan);
    addKnob ("dlyMix",    "DELAY",  cyan);
    addKnob ("revSize",   "SIZE",   violet);
    addKnob ("revMix",    "REVERB", violet);

    addKnob ("master", "MASTER", cyan);

    addCombo ("voiceMode");
    addCombo ("revMode");

    const bool standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    if (standalone)
    {
        keyboard = std::make_unique<juce::MidiKeyboardComponent> (proc.keyboardState,
                                                                  juce::MidiKeyboardComponent::horizontalKeyboard);
        keyboard->setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd8dcf0));
        keyboard->setColour (juce::MidiKeyboardComponent::blackNoteColourId, bg);
        keyboard->setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, outline);
        keyboard->setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, magenta.withAlpha (0.8f));
        keyboard->setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, cyan.withAlpha (0.35f));
        keyboard->setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
        keyboard->setOctaveForMiddleC (4);
        keyboard->setKeyPressBaseOctave (keyOctave);   // PC keys A W S E D F T G Y H U J K = C4..C5
        keyboard->setAvailableRange (24, 108);
        keyboard->setLowestVisibleKey (36);
        keyboard->setWantsKeyboardFocus (true);
        addAndMakeVisible (*keyboard);

        midiStatus.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        midiStatus.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (midiStatus);
    }

    for (auto& pg : pages) addChildComponent (*pg);
    for (int i = 0; i < 6; ++i)
    {
        pageButtons[i].setButtonText (i == 0 ? "MORE +" : i == 1 ? "MATRIX" : i == 2 ? "DRUMS" : i == 3 ? "GROOVE" : i == 4 ? "LIVE" : "SOUND");
        pageButtons[i].setClickingTogglesState (false);
        pageButtons[i].setColour (juce::ToggleButton::tickColourId, i == 2 || i == 4 ? magenta : i == 3 || i == 5 ? cyan : violet);
        pageButtons[i].onClick = [this, i, br] { br->clearSearch(); showPage (activePage == buttonPage[i] ? 0 : buttonPage[i]); };
        addAndMakeVisible (pageButtons[i]);
    }
    pageButtons[3].setTooltip ("Beat, bass line, chords and pump");
    pageButtons[4].setTooltip ("DJ filter, build-up, repeat, tape stop, mutes and tape sound");
    pageButtons[5].setTooltip ("Filter and effects for every single drum, second filter and more effects for the synth, piano controls");
    showPresetName();

    setSize (1100, 772 + (standalone ? keyboardHeight : 0));
    if (keyboard)
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<juce::MidiKeyboardComponent> (keyboard.get())]
                                         { if (sp != nullptr && sp->isShowing()) sp->grabKeyboardFocus(); });
    startTimerHz (30);
}

NeonForgeView::~NeonForgeView()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

Knob* NeonForgeView::addKnob (const juce::String& id, const juce::String& name, juce::Colour accent)
{
    auto k = std::make_unique<Knob> (proc.apvts, id, name, accent);
    addAndMakeVisible (*k);
    auto* raw = k.get();
    knobs[id] = std::move (k);
    return raw;
}

juce::ComboBox* NeonForgeView::addCombo (const juce::String& id)
{
    auto c = std::make_unique<juce::ComboBox>();
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c->addItemList (choice->choices, 1);
    addAndMakeVisible (*c);
    comboAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, *c));
    auto* raw = c.get();
    combos[id] = std::move (c);
    return raw;
}

juce::ToggleButton* NeonForgeView::addToggle (const juce::String& id, const juce::String& textOn)
{
    auto t = std::make_unique<juce::ToggleButton> (textOn);
    t->setColour (juce::ToggleButton::tickColourId, id.startsWith ("arp") ? cyan : magenta);
    addAndMakeVisible (*t);
    buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, *t));
    auto* raw = t.get();
    toggles[id] = std::move (t);
    return raw;
}

void NeonForgeView::showPage (int page)
{
    activePage = page;
    for (int k = 0; k < 7; ++k) pages[k]->setVisible (page == k + 1);
    for (int k = 0; k < 6; ++k) pageButtons[k].setToggleState (page == buttonPage[k], juce::dontSendNotification);
    if (page > 0)
    {
        auto& pg = *pages[page - 1];
        pg.toFront (false);
        if (isShowing())    // weich einblenden und leicht hochgleiten, wie bei iOS
        {
            auto& anim = juce::Desktop::getInstance().getAnimator();
            anim.cancelAnimation (&pg, true);        // erst ans Ziel, sonst rutscht die Seite bei schnellem Wechsel nach unten
            const auto target = pg.getBounds();
            pg.setAlpha (0.0f);
            pg.setBounds (target.translated (0, 18));
            anim.animateComponent (&pg, target, 1.0f, 240, false, 0.2, 1.6);
        }
    }
    else if (keyboard && isShowing()) keyboard->grabKeyboardFocus();      // PC-Tasten spielen wieder Noten
}

void NeonForgeView::showPresetName()
{
    const auto n = proc.displayName();
    if (presetButton.getButtonText() != n) presetButton.setButtonText (n);
    undoButton.setEnabled (proc.canUndo());
    undoButton.setAlpha (proc.canUndo() ? 1.0f : 0.4f);
    redoButton.setEnabled (proc.canRedo());
    redoButton.setAlpha (proc.canRedo() ? 1.0f : 0.4f);
}

// Z und X verschieben die Oktave der PC-Tasten; die Notentasten selbst nimmt die Klaviatur
bool NeonForgeView::keyPressed (const juce::KeyPress& key)
{
    if (keyboard == nullptr || key.getModifiers().isAnyModifierKeyDown()) return false;
    const auto c = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) key.getKeyCode());
    if (c != 'z' && c != 'x') return false;
    proc.keyboardState.allNotesOff (1);                 // eine gehaltene Taste wuerde sonst in der alten Oktave haengen
    keyOctave = juce::jlimit (1, 8, keyOctave + (c == 'x' ? 1 : -1));
    keyboard->setKeyPressBaseOctave (keyOctave);
    return true;
}

// zeigt an jedem Regler, wie weit die Matrix ihn verschiebt
void NeonForgeView::updateModRings()
{
    static const std::pair<int, const char*> target[] { { mod::dCutoff, "fltCutoff" }, { mod::dReso, "fltReso" }, { mod::dFltEnv, "fltEnv" }, { mod::dPosA, "osc1Pos" }, { mod::dPosB, "osc2Pos" },
        { mod::dLevelA, "osc1Level" }, { mod::dLevelB, "osc2Level" }, { mod::dSub, "subLevel" }, { mod::dNoise, "noiseLevel" }, { mod::dDetune, "osc1Detune" }, { mod::dRate1, "lfoRate" } };
    float sum[mod::numDests] {};
    for (int i = 1; i <= mod::slots; ++i)
    {
        const auto m = "m" + juce::String (i);
        auto v = [&] (const char* x) { return proc.apvts.getRawParameterValue (m + x)->load(); };
        if (v ("Src") > 0.5f) sum[(int) v ("Dst")] += v ("Amt");
    }
    for (auto [dst, id] : target)
    {
        auto& s = knobs[id]->slider;
        if (std::abs ((float) s.getProperties().getWithDefault ("mod", 0.0f) - sum[dst]) > 0.001f) { s.getProperties().set ("mod", sum[dst]); s.repaint(); }
    }
}

void NeonForgeView::timerCallback()
{
    scope.refresh();
    updateLights();
    if (const bool d = proc.drumsOn(); d != drumsShown)              // ein Drum-Preset zeigt gleich die Pads
    {
        drumsShown = d;
        if (d && activePage == 0) showPage (4); else if (! d && activePage == 4) showPage (0);
    }
    // Regler ohne Wirkung abblenden: WAVE nur bei Wavetables und Piano, RATE nicht bei Tempo-Sync
    auto dim = [this] (const char* id, bool active) { knobs[id]->setAlpha (active ? 1.0f : 0.35f); };
    dim ("osc1Pos", proc.apvts.getRawParameterValue ("osc1Wave")->load() > 3.5f);
    dim ("osc2Pos", proc.apvts.getRawParameterValue ("osc2Wave")->load() > 3.5f);
    dim ("lfoRate", proc.apvts.getRawParameterValue ("lfoSync")->load() < 0.5f);

    toggles["arpOn"]->setAlpha (proc.apvts.getRawParameterValue ("seqOn")->load() > 0.5f ? 0.35f : 1.0f);      // der Sequencer ersetzt den Arp

    if (keyboard)
    {
        const auto devs = proc.getConnectedMidiDevices();
        midiStatus.setText (devs.isEmpty() ? "MIDI: no device found - play the computer keys A..K, octave " + juce::String (keyOctave) + " (Z / X)"
                                           : "MIDI: " + devs, juce::dontSendNotification);
        midiStatus.setColour (juce::Label::textColourId, devs.isEmpty() ? textDim : cyan);
    }

    auto follow = [] (auto& list, int now, int& shown)          // nur die beiden Felder neu zeichnen, die sich aendern
    {
        if (now == shown) return;
        for (int i : { now, shown }) if (juce::isPositiveAndBelow (i, (int) list.size())) list[(size_t) i]->repaint();
        shown = now;
    };
    follow (steps, proc.currentGateStep.load(), shownGateStep);
    follow (arpSteps, proc.currentArpStep.load(), shownArpStep);

    showPresetName();
    updateModRings();
}

//==============================================================================
void NeonForgeView::paint (juce::Graphics& g)
{
    // Hintergrund mit Lichtflecken und Glasflaechen (zwischengespeichert)
    glass.draw (g, getWidth(), getHeight(), [this] (juce::Graphics& ig)
    {
        NeonGlass::backdrop (ig, (float) getWidth(), (float) getHeight());
        NeonGlass::panel (ig, { 6.0f, 4.0f, (float) getWidth() - 12.0f, 72.0f }, violet, 26.0f);   // Kopfleiste
        NeonGlass::panel (ig, scope.getBounds().toFloat().expanded (2.0f), cyan, 22.0f);
        for (const auto& pnl : panels)
            NeonGlass::panel (ig, pnl.area.toFloat(), pnl.accent);
        if (keyboard)
            NeonGlass::panel (ig, keyboard->getBounds().toFloat().expanded (6.0f, 6.0f), cyan, 18.0f);
    });

    // logo
    auto logoArea = juce::Rectangle<float> (20, 14, 300, 44);
    g.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (cyan.withAlpha ((0.08f + 0.10f * glow) * (float) (4 - i)));
        g.drawText ("NEONFORGE", logoArea.translated (0, (float) i), juce::Justification::centredLeft);
    }
    if (glow > 0.003f)   // Logo leuchtet mit dem Klang
        for (int i = 1; i <= 3; ++i)
        {
            g.setColour (magenta.withAlpha (0.10f * glow));
            g.drawText ("NEONFORGE", logoArea.translated ((float) -i, 0), juce::Justification::centredLeft);
            g.drawText ("NEONFORGE", logoArea.translated ((float) i, 0), juce::Justification::centredLeft);
        }
    g.setGradientFill (juce::ColourGradient (cyan, logoArea.getX(), 0, magenta, logoArea.getX() + 230, 0, false));
    g.drawText ("NEONFORGE", logoArea, juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("SUPERSAW  SYNTHESIZER", juce::Rectangle<float> (22, 52, 300, 14), juce::Justification::centredLeft);

    // panels
    for (const auto& pnl : panels)
    {
        auto r = pnl.area.toFloat();

        // accent line + title
        // Titel im iOS-Stil: leuchtender Punkt, helle Schrift
        const auto dot = juce::Rectangle<float> (r.getX() + 16.0f, r.getY() + 11.0f, 7.0f, 7.0f);
        g.setColour (pnl.accent.withAlpha (0.35f)); g.fillEllipse (dot.expanded (3.0f));
        g.setColour (pnl.accent); g.fillEllipse (dot);
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (pnl.title, (int) r.getX() + 30, (int) r.getY() + 5, 200, 19, juce::Justification::centredLeft);

        // Lichtlauf auf der oberen Glaskante, so hell wie der Klang
        if (const float l = lightOf (pnl); l > 0.003f)
        {
            const auto e = r.reduced (2.0f);
            const float span = e.getWidth() - 44.0f, pos = std::fmod (flow + (float) (&pnl - panels.data()) * 0.37f, 1.0f);
            const float cx = e.getX() + 22.0f + span * pos;
            juce::ColourGradient lg (pnl.accent.withAlpha (0.0f), cx - 110.0f, 0, pnl.accent.withAlpha (0.0f), cx + 110.0f, 0, false);
            lg.addColour (0.5, juce::Colours::white.interpolatedWith (pnl.accent, 0.35f).withAlpha (juce::jmin (1.0f, l)));
            g.setGradientFill (lg);
            g.fillRect (juce::Rectangle<float> (e.getX() + 22.0f, e.getY() + 0.2f, span, 1.8f));
            g.setGradientFill (juce::ColourGradient (pnl.accent.withAlpha (0.35f * juce::jmin (1.0f, l)), cx, e.getY(),
                                                     pnl.accent.withAlpha (0.0f), cx + 60.0f, e.getY(), true));
            g.fillRect (juce::Rectangle<float> (cx - 60.0f, e.getY(), 120.0f, 8.0f));
        }
        // Titelpunkt pulsiert
        if (const float l = lightOf (pnl); l > 0.003f)
        {
            const auto d = juce::Rectangle<float> (r.getX() + 16.0f, r.getY() + 11.0f, 7.0f, 7.0f);
            g.setColour (pnl.accent.withAlpha (0.5f * juce::jmin (1.0f, l)));
            g.fillEllipse (d.expanded (3.0f + 4.0f * juce::jmin (1.0f, l)));
            g.setColour (juce::Colours::white.withAlpha (0.8f * juce::jmin (1.0f, l)));
            g.fillEllipse (d.reduced (1.5f));
        }
    }
}

float NeonForgeView::lightOf (const Panel& p) const
{
    if (p.title.startsWith ("ARP")) return arpFlash;
    if (p.title.startsWith ("TRANCE")) return gateFlash;
    return glow;
}

void NeonForgeView::repaintLights()
{
    repaint (16, 12, 210, 60);                                    // Logo
    if (activePage != 0) return;                                  // Unterseiten decken die Felder ab
    for (const auto& p : panels)
    {
        repaint (p.area.getX(), p.area.getY(), p.area.getWidth(), 12);   // obere Kante
        repaint (p.area.getX() + 6, p.area.getY() + 2, 30, 26);          // Titelpunkt
    }
}

void NeonForgeView::updateLights()
{
    const float target = juce::jlimit (0.0f, 1.0f, proc.outputLevel.load() * 2.2f);
    glow = target > glow ? glow + (target - glow) * 0.6f : glow * 0.90f;
    if (const int a = proc.currentArpStep.load(); a != lastArpStep) { lastArpStep = a; if (a >= 0) arpFlash = 1.0f; }
    if (const int t = proc.currentGateStep.load(); t != lastGateStep) { lastGateStep = t; if (t >= 0) gateFlash = juce::jmax (gateFlash, 0.8f * glow + 0.2f); }
    arpFlash *= 0.82f; gateFlash *= 0.82f;
    flow += 0.006f + 0.02f * glow; if (flow > 1000.0f) flow = 0.0f;

    const bool on = glow > 0.003f || arpFlash > 0.003f || gateFlash > 0.003f;
    if (on || lightsOn) repaintLights();      // in Stille nichts neu zeichnen
    if (! on) glow = arpFlash = gateFlash = 0.0f;
    lightsOn = on;
}

void NeonForgeView::resized()
{
    panels.clear();
    glass.invalidate();
    const int m = 12, gap = 10;
    const int contentHeight = keyboard ? getHeight() - keyboardHeight : getHeight();

    midiStatus.setBounds (330, 57, 370, 16);

    if (keyboard)
    {
        keyboard->setBounds (m, contentHeight, getWidth() - 2 * m, keyboardHeight - m);
        keyboard->setKeyWidth ((float) (getWidth() - 2 * m) / 50.0f);
    }

    auto placeRow = [this] (juce::Rectangle<int> area, std::initializer_list<const char*> ids)
    {
        const int w = area.getWidth() / (int) ids.size();
        for (auto id : ids)
        {
            auto cell = area.removeFromLeft (w).reduced (2, 0);
            knobs[id]->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth(), 76),
                                                              juce::jmin (cell.getHeight(), 92)));
        }
    };

    // --- header
    auto header = juce::Rectangle<int> (0, 0, getWidth(), 76);
    knobs["master"]->setBounds (header.getRight() - 84, 6, 70, 66);
    auto presetArea = juce::Rectangle<int> (330, 22, 370, 32);
    prevButton.setBounds (presetArea.removeFromLeft (32));
    nextButton.setBounds (presetArea.removeFromRight (32));
    presetButton.setBounds (presetArea.reduced (6, 0));
    diceButton.setBounds (222, 14, 92, 24);
    undoButton.setBounds (222, 44, 45, 24);
    redoButton.setBounds (269, 44, 45, 24);
    sizeButton.setBounds (166, 52, 48, 17);
    combos["voiceMode"]->setBounds (712, 11, 92, 24);
    toggles["arpOn"]->setBounds (808, 10, 62, 26);
    toggles["gateOn"]->setBounds (872, 10, 62, 26);
    pageButtons[5].setBounds (938, 10, 72, 26);
    for (int i = 0; i < 5; ++i) pageButtons[std::array<size_t, 5> { 3, 4, 2, 0, 1 }[(size_t) i]].setBounds (711 + i * 60, 42, i == 1 ? 56 : 60, 26);
    for (auto& pg : pages) if (pg) pg->setBounds (m, 160, getWidth() - 2 * m, contentHeight - 160 - m);

    // --- scope
    scope.setBounds (m, 80, getWidth() - 2 * m, 70);

    // --- row 1: oscillators + mod
    int y = 160, h = 160;
    auto oscPanel = [&] (int x, int w, int o)
    {
        const juce::String pre = "osc" + juce::String (o);
        panels.push_back ({ { x, y, w, h }, o == 1 ? "OSC A" : "OSC B", o == 1 ? cyan : magenta });
        combos[pre + "Wave"]->setBounds (x + w - 152, y + 6, 140, 22);
        auto area = juce::Rectangle<int> (x + 8, y + 40, w - 16, h - 52);
        const int kw = area.getWidth() / 7;
        for (auto suffix : { "Pos", "Oct", "Semi", "Voices", "Detune", "Spread", "Level" })
            knobs[pre + suffix]->setBounds (area.removeFromLeft (kw).reduced (1, 6));
    };
    oscPanel (m, 400, 1);
    oscPanel (m + 400 + gap, 400, 2);

    {
        const int x = m + 2 * (400 + gap), w = getWidth() - m - x;
        panels.push_back ({ { x, y, w, h }, "SUB  /  LFO", violet });
        auto area = juce::Rectangle<int> (x + 8, y + 32, w - 16, h - 40);
        placeRow (area.removeFromTop (area.getHeight() / 2), { "subLevel", "noiseLevel", "glide" });
        placeRow (area, { "lfoRate", "lfoCut", "lfoPitch" });
    }

    // --- row 2: filter, envelopes, arp
    y += h + gap; h = 150;
    {
        const int x = m, w = 360;
        panels.push_back ({ { x, y, w, h }, "FILTER", cyan });
        combos["fltMode"]->setBounds (x + w - 102, y + 6, 90, 22);
        placeRow ({ x + 8, y + 40, w - 16, h - 50 }, { "fltCutoff", "fltReso", "fltDrive", "fltEnv", "keyTrack" });
    }
    {
        const int x = m + 360 + gap, w = 230;
        panels.push_back ({ { x, y, w, h }, "FILTER ENV", violet });
        placeRow ({ x + 8, y + 40, w - 16, h - 50 }, { "fltA", "fltD", "fltS", "fltR" });
    }
    {
        const int x = m + 360 + 230 + 2 * gap, w = 230;
        panels.push_back ({ { x, y, w, h }, "AMP ENV", magenta });
        placeRow ({ x + 8, y + 40, w - 16, h - 50 }, { "ampA", "ampD", "ampS", "ampR" });
    }
    {
        const int x = m + 360 + 2 * 230 + 3 * gap, w = getWidth() - m - x;
        panels.push_back ({ { x, y, w, h }, "ARPEGGIATOR", cyan });
        combos["arpMode"]->setBounds (x + 12, y + 36, (w - 34) / 2, 22);
        combos["arpRate"]->setBounds (x + 22 + (w - 34) / 2, y + 36, (w - 34) / 2, 22);
        placeRow ({ x + 8, y + 64, w - 16, h - 72 }, { "arpOct", "arpGate" });
    }

    // --- row 3: arp pattern + chord memory
    y += h + gap; h = 90;
    {
        const int x = m, w = getWidth() - 2 * m;
        panels.push_back ({ { x, y, w, h }, "ARP PATTERN  /  CHORD", cyan });
        auto stepArea = juce::Rectangle<int> (x + 12, y + 32, 520, 34);
        const int sw = stepArea.getWidth() / 16;
        for (auto& s : arpSteps)
            s->setBounds (stepArea.removeFromLeft (sw));
        const int kx = x + 548;
        knobs["arpLen"]->setBounds (kx, y + 4, 70, 82);
        knobs["arpSwing"]->setBounds (kx + 74, y + 4, 70, 82);
        toggles["arpLatch"]->setBounds (kx + 156, y + 10, 90, 24);
        combos["arpVel"]->setBounds (kx + 156, y + 52, 120, 22);
        combos["chordMode"]->setBounds (x + w - 172, y + 11, 160, 22);
        combos["arpStart"]->setBounds (x + w - 172, y + 52, 160, 22);
    }

    // --- row 4: trance gate + FX
    y += h + gap; h = contentHeight - y - m;
    {
        const int x = m, w = 470;
        panels.push_back ({ { x, y, w, h }, "TRANCE GATE", magenta });
        combos["gateRate"]->setBounds (x + w - 92, y + 6, 80, 22);
        auto stepArea = juce::Rectangle<int> (x + 12, y + 36, w - 24, 34);
        const int sw = stepArea.getWidth() / 16;
        for (auto& s : steps)
            s->setBounds (stepArea.removeFromLeft (sw));
        placeRow ({ x + 60, y + 76, w - 120, h - 84 }, { "gateDepth", "gateLen", "gateSmooth" });
    }
    {
        const int x = m + 470 + gap, w = getWidth() - m - x;
        panels.push_back ({ { x, y, w, h }, "FX RACK", violet });
        combos["dlyTime"]->setBounds (x + w - 92, y + 6, 80, 22);
        combos["revMode"]->setBounds (x + w - 216, y + 6, 116, 22);
        placeRow ({ x + 8, y + 40, w - 16, h - 50 },
                  { "distDrive", "distMix", "chorusMix", "dlyFb", "dlyMix", "revSize", "revMix" });
    }
}

//==============================================================================
NeonForgeEditor::NeonForgeEditor (NeonForgeProcessor& p)
    : AudioProcessorEditor (&p), view (p), proc (p)
{
    setLookAndFeel (&view.getLookAndFeel());
    addAndMakeVisible (view);
    const int w = view.getWidth(), h = view.getHeight();
   #ifdef __EMSCRIPTEN__
    view.sizeButton.setVisible (false);               // die Seite passt die Groesse selbst an
    setSize (w, h);
   #else
    view.sizeButton.onClick = [this] { showSizeMenu(); };
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) w / (double) h);
    setResizeLimits (juce::roundToInt ((float) w * minScale), juce::roundToInt ((float) h * minScale),
                     juce::roundToInt ((float) w * maxScale), juce::roundToInt ((float) h * maxScale));
    setScale (juce::jmin (proc.loadUiScale(), largestScale()));
   #endif
    openedAt = scale();
    ready = true;
}

void NeonForgeEditor::save()
{
    // Hosts setzen die Groesse beim Oeffnen selbst noch einmal; auf einem kleinen Bildschirm wuerde das die gewaehlte Groesse ueberschreiben
    if (std::abs (scale() - openedAt) < 0.01f) return;
    openedAt = scale();
    proc.saveUiScale (openedAt);
}

NeonForgeEditor::~NeonForgeEditor()
{
    if (isTimerRunning()) { stopTimer(); save(); }
    setLookAndFeel (nullptr);
}

float NeonForgeEditor::largestScale() const
{
    const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    if (display == nullptr) return maxScale;
    const auto area = display->userArea;                                // Platz fuer Titelleiste und Rahmen des Hosts lassen
    return juce::jlimit (minScale, maxScale, juce::jmin ((float) area.getWidth() * 0.98f / (float) view.getWidth(),
                                                         ((float) area.getHeight() - 70.0f) / (float) view.getHeight()));
}

void NeonForgeEditor::setScale (float s)
{
    s = juce::jlimit (minScale, maxScale, s);
    setSize (juce::roundToInt ((float) view.getWidth() * s), juce::roundToInt ((float) view.getHeight() * s));
}

void NeonForgeEditor::resized()
{
    const float s = scale();
    view.setTransform (juce::AffineTransform::scale (s, (float) getHeight() / (float) view.getHeight()));
    view.sizeButton.setButtonText (juce::String (juce::roundToInt (s * 100.0f)) + " %");
    if (ready) startTimer (500);
}

void NeonForgeEditor::timerCallback()
{
    stopTimer();
    save();
}

void NeonForgeEditor::showSizeMenu()
{
    juce::PopupMenu m;
    const int now = juce::roundToInt (scale() * 100.0f);
    for (int percent : { 50, 75, 100, 125, 150, 175, 200, 250 })
        m.addItem (percent, juce::String (percent) + " %", (float) percent * 0.01f <= largestScale() + 0.005f, percent == now);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (view.sizeButton),
                     [safe = juce::Component::SafePointer<NeonForgeEditor> (this)] (int r) { if (safe != nullptr && r > 0) safe->setScale ((float) r * 0.01f); });
}
