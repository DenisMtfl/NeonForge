#pragma once

#include "GroovePage.h"

// Seite LIVE: alles, was man beim Spielen greift. Filter, Build-up, Repeat und Tape Stop wirken auf Synth und Beat zusammen.
namespace live
{
// Grosses Pad: wirkt, solange man es haelt. Mit HOLD bleibt es an, bis man es noch einmal drueckt.
class HoldPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    HoldPad (NeonForgeProcessor& p, juce::String id, int on, juce::String name, juce::Colour c, const bool& holdOn)
        : param (*p.apvts.getParameter (id)), value (on), label (std::move (name)), colour (c), hold (holdOn) {}

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (3.0f);
        g.setColour (juce::Colour (0xff0a0b14).withAlpha (0.5f).interpolatedWith (colour, lit ? 0.85f : 0.14f)); g.fillRoundedRectangle (r, 16.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (lit ? 0.34f : 0.14f), 0, r.getY(), juce::Colours::white.withAlpha (0.0f), 0, r.getCentreY(), false));
        g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.5f), 16.0f);
        if (isMouseOver() && ! lit) { g.setColour (colour); g.drawRoundedRectangle (r.reduced (0.5f), 16.0f, 1.4f); } else NeonGlass::specularRim (g, r, 16.0f, 0.8f);
        g.setColour (lit ? juce::Colours::black : NeonColours::text); g.setFont (juce::FontOptions (label.length() > 5 ? 14.0f : 20.0f, juce::Font::bold));
        g.drawFittedText (label, getLocalBounds().reduced (8), juce::Justification::centred, 2);
    }
    void refresh() { if (const bool now = isOn(); now != lit) { lit = now; repaint(); } }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { const bool was = isOn(); put (was ? 0 : value); held = ! was && ! hold; }
    void mouseUp (const juce::MouseEvent&) override    { if (held && isOn()) put (0); held = false; }

private:
    bool isOn() const { return juce::roundToInt (param.convertFrom0to1 (param.getValue())) == value; }
    void put (int v) { param.beginChangeGesture(); param.setValueNotifyingHost (param.convertTo0to1 ((float) v)); param.endChangeGesture(); refresh(); }
    juce::RangedAudioParameter& param; int value; juce::String label; juce::Colour colour; const bool& hold; bool lit = false, held = false;
};

// Fortschritt des Build-ups
class RiseBar : public juce::Component
{
public:
    explicit RiseBar (NeonForgeProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        if (shown > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (NeonColours::violet, r.getX(), 0, NeonColours::magenta, r.getRight(), 0, false));
            g.fillRoundedRectangle (r.withWidth (juce::jmax (r.getHeight(), r.getWidth() * shown)), r.getHeight() * 0.5f);
        }
    }
    void refresh() { const float v = proc.performer.progress.load(), now = v >= 0.0f && v <= 1.0f ? v : 0.0f; if (std::abs (now - shown) > 0.002f || (now <= 0.0f && shown > 0.0f)) { shown = now; repaint(); } }
private:
    NeonForgeProcessor& proc; float shown = 0;
};
}

//==============================================================================
class LivePage : public PanelPage, private juce::Timer
{
public:
    explicit LivePage (NeonForgeProcessor& p) : PanelPage (p), patterns (p), rise (p)
    {
        using namespace NeonColours;
        knob ("liveFilter", "LOW PASS  |  HIGH PASS", cyan); knob ("liveReso", "RESO", cyan); knob ("liveBuild", "BUILD", magenta);
        knobs["liveFilter"]->slider.setTooltip ("Turn left to take the highs away, right to take the bass away. Double-click for off.");
        knobs["liveBuild"]->slider.setTooltip ("Thins out the bass and adds rising noise");
        knob ("tapeAge", "AGE", violet); knob ("tapeWow", "WOBBLE", violet); knob ("tapeNoise", "NOISE", violet);
        knobs["tapeAge"]->slider.setTooltip ("Saturation and duller highs, like a worn cassette. Part of the preset.");
        knobs["tapeWow"]->slider.setTooltip ("Unsteady tape speed. Part of the preset.");
        knobs["tapeNoise"]->slider.setTooltip ("Crackle and hiss while something sounds. Part of the preset.");

        for (int i = 1; i <= 4; ++i)
            pad ("liveRepeat", i, juce::StringArray { "1/4", "1/8", "1/16", "1/32" }[i - 1], cyan, "Repeats the last moment in time while you hold the pad");
        pad ("liveStop", 1, "TAPE STOP", magenta, "Slows everything down to a halt while you hold the pad");
        holdButton.setButtonText ("HOLD"); holdButton.setColour (juce::ToggleButton::tickColourId, cyan); holdButton.setTooltip ("Pads stay on until you press them again");
        holdButton.onClick = [this] { hold = holdButton.getToggleState(); }; addAndMakeVisible (holdButton);

        for (int i = 0; i < 3; ++i)
        {
            auto& b = riseButton[(size_t) i]; b.setClickingTogglesState (false); b.setButtonText (juce::StringArray { "2 BARS", "4 BARS", "8 BARS" }[i]); b.setColour (juce::ToggleButton::tickColourId, magenta);
            b.setTooltip ("Automatic build-up that ends with the drop on the first beat of a bar. Press again to cancel.");
            b.onClick = [this, i] { const bool runs = riseNow() == i + 1; sawRise = false; putRise (runs ? 0 : i + 1); refresh(); }; addAndMakeVisible (b);
        }
        dropButton.setButtonText ("DROP"); dropButton.setTooltip ("Filter, build-up, repeat and tape stop off at once"); dropButton.onClick = [this] { proc.drop(); }; addAndMakeVisible (dropButton);
        addAndMakeVisible (rise);

        toggle (beatOn, "beatOn", "BEAT", magenta, "Start the beat. In a DAW it runs while the song plays."); toggle (seqOn, "seqOn", "LINE", cyan, "Play the line or the chords with the current sound");
        addAndMakeVisible (patterns);
        for (int t = 0; t < groove::numTracks; ++t) { mutes.push_back (std::make_unique<juce::ToggleButton>()); toggle (*mutes.back(), groove::trackId ("beatMute", t), groove::tracks()[(size_t) t].name, juce::Colour (0xffffb340), "Mute this drum. PUMP keeps following a muted kick."); }
    }
    void visibilityChanged() override { if (isVisible()) { refresh(); startTimerHz (30); } else { stopTimer(); } }

    void refresh()
    {
        patterns.refresh(); rise.refresh(); for (auto& p : pads) p->refresh();
        const float v = proc.performer.progress.load();
        if (v >= 0.0f && v <= 1.0f) sawRise = true;
        else if (v > 1.0f && sawRise) { sawRise = false; putRise (0); }          // fertig: der Knopf geht aus
        for (int i = 0; i < 3; ++i) riseButton[(size_t) i].setToggleState (riseNow() == i + 1, juce::dontSendNotification);
    }

    void resized() override
    {
        using namespace NeonColours;
        panels.clear(); glass.invalidate();
        auto area = getLocalBounds(); const int gap = 10;
        auto top = area.removeFromTop (area.getHeight() * 58 / 100); area.removeFromTop (gap);

        auto a = top.removeFromLeft (320); top.removeFromLeft (gap); panels.push_back ({ a, "FILTER", cyan });
        auto in = a.reduced (14, 0).withTrimmedTop (34).withTrimmedBottom (10);
        knobs["liveReso"]->setBounds (in.removeFromBottom (96).withSizeKeepingCentre (90, 94));
        knobs["liveFilter"]->setBounds (in.withSizeKeepingCentre (juce::jmin (220, in.getWidth()), juce::jmin (220, in.getHeight())));

        auto b = top.removeFromLeft (330); top.removeFromLeft (gap); panels.push_back ({ b, "BUILD-UP", magenta });
        in = b.reduced (18, 0).withTrimmedTop (34).withTrimmedBottom (14);
        dropButton.setBounds (in.removeFromBottom (52)); in.removeFromBottom (12);
        rise.setBounds (in.removeFromBottom (8)); in.removeFromBottom (10);
        auto row = in.removeFromBottom (32); in.removeFromBottom (4);
        for (auto& r : riseButton) r.setBounds (row.removeFromLeft (in.getWidth() / 3).reduced (2, 0));
        knobs["liveBuild"]->setBounds (in.withSizeKeepingCentre (juce::jmin (180, in.getWidth()), juce::jmin (180, in.getHeight())));

        panels.push_back ({ top, "REPEAT  +  STOP", cyan });
        holdButton.setBounds (top.getRight() - 86, top.getY() + 4, 76, 26);
        in = top.reduced (14, 0).withTrimmedTop (38).withTrimmedBottom (12);
        pads[4]->setBounds (in.removeFromBottom (in.getHeight() / 3));
        const int cw = in.getWidth() / 2, ch = in.getHeight() / 2;
        for (int i = 0; i < 4; ++i) pads[(size_t) i]->setBounds (in.getX() + (i % 2) * cw, in.getY() + (i / 2) * ch, cw, ch);

        auto t = area.removeFromRight (360); area.removeFromRight (gap);
        section (t, "TAPE", violet, { "tapeAge", "tapeWow", "tapeNoise" });
        panels.push_back ({ area, "MUTES  +  PATTERNS", juce::Colour (0xffffb340) });
        in = area.reduced (16, 0).withTrimmedTop (40).withTrimmedBottom (14);
        row = in.removeFromBottom (34);
        beatOn.setBounds (row.removeFromLeft (90)); row.removeFromLeft (8); seqOn.setBounds (row.removeFromLeft (90)); row.removeFromLeft (16);
        patterns.setBounds (row.removeFromLeft (juce::jmin (row.getWidth(), 440)));
        in.removeFromBottom (12);
        const int mw = in.getWidth() / 4, mh = in.getHeight() / 2;
        for (int i = 0; i < groove::numTracks; ++i) mutes[(size_t) i]->setBounds (juce::Rectangle<int> (in.getX() + (i % 4) * mw, in.getY() + (i / 4) * mh, mw, mh).reduced (3));
    }

private:
    void timerCallback() override { refresh(); }
    int riseNow() const { return (int) proc.apvts.getRawParameterValue ("liveRise")->load(); }
    void putRise (int v) { if (auto* rp = proc.apvts.getParameter ("liveRise")) { rp->beginChangeGesture(); rp->setValueNotifyingHost (rp->convertTo0to1 ((float) v)); rp->endChangeGesture(); } }
    void pad (const char* id, int on, const juce::String& name, juce::Colour c, const char* tip)
    { pads.push_back (std::make_unique<live::HoldPad> (proc, id, on, name, c, hold)); pads.back()->setTooltip (tip); addAndMakeVisible (*pads.back()); }
    void toggle (juce::ToggleButton& b, const juce::String& id, const char* name, juce::Colour c, const char* tip)
    {
        b.setButtonText (name); b.setColour (juce::ToggleButton::tickColourId, c); b.setTooltip (tip); addAndMakeVisible (b);
        toggleAtt.push_back (std::make_unique<APVTS::ButtonAttachment> (proc.apvts, id, b));
    }

    bool hold = false, sawRise = false;
    groove::PatternBar patterns; live::RiseBar rise;
    std::vector<std::unique_ptr<live::HoldPad>> pads;
    std::array<juce::ToggleButton, 3> riseButton;
    juce::ToggleButton holdButton, beatOn, seqOn; juce::TextButton dropButton;
    std::vector<std::unique_ptr<juce::ToggleButton>> mutes;
    std::vector<std::unique_ptr<APVTS::ButtonAttachment>> toggleAtt;
};
