#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <cmath>
#include "FxPolish.h"

// Rein synthetische Drum-Maschine: jeder Schlag wird aus Sinus, Rauschen und Metall-Oszillatoren berechnet, es gibt keine Aufnahmen.
// 24 Klaenge ab C2 (MIDI 36, uebliche Drum-Belegung); alle zwei Oktaven wiederholt sich die Belegung, damit jede Taste klingt.
namespace drum
{
constexpr int numPads = 24, firstNote = 36;
enum Type { tKick, tSnare, tClap, tMetal, tTom, tRim, tBell, tShake, tZap, tBurst };
enum Group { gKick, gSnare, gHat, gPerc };

inline juce::StringArray padNames()
{
    return { "Kick", "Rim", "Snare", "Clap", "Snare 2", "Tom 1", "Hat Closed", "Tom 2", "Hat Pedal", "Tom 3", "Hat Open", "Tom 4",
             "Kick 2", "Crash", "Tom 5", "Ride", "Zap", "Ride Bell", "Tambourine", "Shaker", "Cowbell", "Noise Hit", "Conga High", "Conga Low" };
}
inline juce::StringArray kitNames() { return { "Drums Off", "909 Club", "808 Deep", "Warehouse Techno", "House Groove", "Industrial", "Minimal", "Rave 91", "Lo-Fi House" }; }
inline Group groupOf (int pad)
{
    static constexpr Group g[numPads] { gKick, gPerc, gSnare, gSnare, gSnare, gPerc, gHat, gPerc, gHat, gPerc, gHat, gPerc, gKick, gHat, gPerc, gHat, gPerc, gHat, gPerc, gPerc, gPerc, gPerc, gPerc, gPerc };
    return g[juce::jlimit (0, numPads - 1, pad)];
}

// f Grundton in Hz, sweep/sweepT Tonhoehenfall, decay Zeitkonstante in s, tone Filterfrequenz (Kick: Anteil Rumble), noise Rauschanteil
struct Hit { Type type; float f, sweep, sweepT, decay, tone, noise, drive, level, pan; };
using Kit = std::array<Hit, numPads>;

inline const Kit& kit (int number)
{
    static const std::array<Kit, 8> kits = []
    {
        const Kit club {{
            { tKick,  50, 3.6f, .028f, .20f, 0, .35f, .35f, 1.0f, 0 },       { tRim,  1720, 0, 0, .012f, 480, .25f, .3f, .7f, .1f },
            { tSnare, 185, .7f, .012f, .085f, 5200, .75f, .25f, .85f, 0 },   { tClap, 0, 0, 0, .10f, 1250, 1, .2f, .85f, 0 },
            { tSnare, 215, .9f, .010f, .06f, 6500, .9f, .35f, .8f, 0 },      { tTom,  82, .9f, .05f, .20f, 900, .12f, .2f, .85f, -.35f },
            { tMetal, 1.55f, 0, 0, .030f, 9500, .45f, 0, .6f, .12f },        { tTom, 105, .9f, .05f, .18f, 1000, .12f, .2f, .85f, -.2f },
            { tMetal, 1.50f, 0, 0, .018f, 8800, .45f, 0, .55f, .12f },       { tTom, 130, .9f, .045f, .16f, 1200, .12f, .2f, .85f, 0 },
            { tMetal, 1.55f, 0, 0, .23f, 9000, .45f, 0, .55f, .12f },        { tTom, 160, .9f, .045f, .15f, 1300, .12f, .2f, .8f, .2f },
            { tKick,  56, 5.0f, .018f, .13f, 0, .5f, .6f, .95f, 0 },         { tMetal, 1.9f, 0, 0, .60f, 6500, .75f, 0, .5f, -.2f },
            { tTom, 200, .9f, .04f, .14f, 1500, .12f, .2f, .8f, .35f },      { tMetal, 2.3f, 0, 0, .55f, 7800, .15f, 0, .42f, .25f },
            { tZap, 90, 30, .035f, .11f, 0, 0, .3f, .6f, 0 },                { tMetal, 3.1f, 0, 0, .45f, 5200, .05f, 0, .45f, .25f },
            { tShake, 0, 0, .003f, .09f, 8200, 1, 0, .5f, -.25f },           { tShake, 0, 0, .018f, .035f, 7000, 1, 0, .5f, .3f },
            { tBell, 545, 0, 0, .11f, 1400, 0, .3f, .55f, .2f },             { tBurst, 0, 0, .25f, .32f, 9000, 1, .2f, .55f, 0 },
            { tTom, 330, .25f, .012f, .09f, 2400, .2f, .1f, .7f, .3f },      { tTom, 220, .25f, .014f, .13f, 2000, .2f, .1f, .75f, .22f } }};
        std::array<Kit, 8> k; k.fill (club);
        auto metal = [] (Kit& x, float scale, float dec, float tone, float noise)
        { for (int p : { 6, 8, 10, 13, 15, 17 }) { auto& h = x[(size_t) p]; h.f *= scale; h.decay *= dec; h.tone *= tone; h.noise = juce::jlimit (0.0f, 1.0f, h.noise * noise); } };
        auto toms = [] (Kit& x, float scale, float dec, float sweep) { for (int p : { 5, 7, 9, 11, 14, 22, 23 }) { auto& h = x[(size_t) p]; h.f *= scale; h.decay *= dec; h.sweep *= sweep; } };

        // 808 Deep: langer Sinus-Bass, weiche Snare, duenne Becken
        k[1][0]  = { tKick, 44, 1.6f, .035f, .55f, 0, .12f, .12f, 1.0f, 0 };    k[1][12] = { tKick, 49, 2.2f, .025f, .28f, 0, .2f, .3f, .95f, 0 };
        k[1][2]  = { tSnare, 175, .25f, .01f, .10f, 3800, .5f, .05f, .85f, 0 };  k[1][4]  = { tSnare, 200, .3f, .01f, .07f, 5000, .75f, .1f, .8f, 0 };
        k[1][3]  = { tClap, 0, 0, 0, .13f, 1000, 1, 0, .85f, 0 };               k[1][1]  = { tRim, 1667, 0, 0, .009f, 455, .05f, 0, .75f, .1f };
        metal (k[1], .66f, 1.1f, .85f, .1f); toms (k[1], .95f, 1.7f, .5f);
        // Warehouse Techno: Kick mit Rumble, dunkle harte Hats
        k[2][0]  = { tKick, 47, 5.0f, .022f, .19f, .75f, .45f, .7f, 1.0f, 0 };   k[2][12] = { tKick, 51, 7.0f, .014f, .15f, .25f, .65f, .95f, .95f, 0 };
        k[2][2]  = { tSnare, 165, 1.1f, .012f, .06f, 4200, .8f, .6f, .85f, 0 };  k[2][3]  = { tClap, 0, 0, 0, .075f, 1500, 1, .55f, .8f, 0 };
        k[2][21] = { tBurst, 0, 0, .5f, .55f, 6000, 1, .4f, .55f, 0 };          metal (k[2], 1.15f, .85f, .82f, 1.4f); toms (k[2], .8f, 1.1f, 1.5f);
        // House Groove: runde Kick, breite Clap, offene Hats
        k[3][0]  = { tKick, 53, 2.8f, .030f, .17f, 0, .28f, .25f, 1.0f, 0 };     k[3][3]  = { tClap, 0, 0, 0, .15f, 1150, 1, .1f, .9f, 0 };
        k[3][2]  = { tSnare, 205, .6f, .012f, .075f, 5800, .7f, .15f, .8f, 0 };  k[3][19] = { tShake, 0, 0, .022f, .045f, 6200, 1, 0, .6f, .3f };
        metal (k[3], 1.0f, 1.15f, 1.1f, 1.0f); toms (k[3], 1.1f, 1.1f, .8f);
        // Industrial: verzerrt und metallisch
        k[4][0]  = { tKick, 52, 8.0f, .020f, .24f, .3f, .7f, 1.0f, 1.0f, 0 };    k[4][12] = { tKick, 62, 12, .012f, .18f, 0, .9f, 1.0f, .95f, 0 };
        k[4][2]  = { tSnare, 150, 2.0f, .015f, .09f, 3500, .9f, 1.0f, .85f, 0 }; k[4][4]  = { tSnare, 290, 2.5f, .02f, .10f, 4500, .8f, 1.0f, .8f, 0 };
        k[4][3]  = { tClap, 0, 0, 0, .09f, 1900, 1, 1.0f, .8f, 0 };             k[4][1]  = { tRim, 1150, 0, 0, .03f, 310, .5f, .9f, .75f, .1f };
        k[4][16] = { tZap, 60, 60, .06f, .2f, 0, 0, .9f, .6f, 0 };              k[4][20] = { tBell, 390, 0, 0, .22f, 1100, 0, .9f, .55f, .2f };
        metal (k[4], .82f, 1.2f, .7f, 1.2f); toms (k[4], .7f, 1.3f, 2.5f);
        // Minimal: kurz, trocken, klickend
        k[5][0]  = { tKick, 51, 2.4f, .016f, .11f, 0, .22f, .15f, 1.0f, 0 };     k[5][12] = { tKick, 58, 1.5f, .012f, .08f, 0, .1f, .1f, .95f, 0 };
        k[5][2]  = { tSnare, 240, .4f, .008f, .035f, 7000, .6f, .1f, .8f, 0 };   k[5][3]  = { tClap, 0, 0, 0, .045f, 1700, 1, .05f, .8f, 0 };
        k[5][1]  = { tRim, 2100, 0, 0, .007f, 690, .1f, 0, .75f, .1f };         metal (k[5], 1.3f, .55f, 1.15f, .8f); toms (k[5], 1.35f, .6f, .6f);
        // Rave 91: harte Breakbeat-Farbe
        k[6][0]  = { tKick, 58, 4.5f, .024f, .15f, 0, .6f, .8f, 1.0f, 0 };       k[6][2]  = { tSnare, 225, 1.0f, .012f, .11f, 6000, .9f, .6f, .9f, 0 };
        k[6][4]  = { tSnare, 265, 1.2f, .012f, .08f, 7200, 1.0f, .7f, .85f, 0 }; k[6][3]  = { tClap, 0, 0, 0, .12f, 1450, 1, .5f, .85f, 0 };
        k[6][16] = { tZap, 130, 22, .07f, .22f, 0, 0, .4f, .6f, 0 };            metal (k[6], 1.2f, 1.1f, .95f, 1.5f); toms (k[6], 1.2f, 1.0f, 1.6f);
        // Lo-Fi House: staubig und gedaempft
        k[7][0]  = { tKick, 49, 2.2f, .034f, .16f, 0, .3f, .55f, 1.0f, 0 };      k[7][2]  = { tSnare, 190, .5f, .012f, .08f, 3000, .7f, .5f, .85f, 0 };
        k[7][3]  = { tClap, 0, 0, 0, .12f, 900, 1, .45f, .9f, 0 };              k[7][4]  = { tSnare, 230, .5f, .012f, .05f, 3600, .8f, .5f, .8f, 0 };
        metal (k[7], .9f, .9f, .62f, 1.6f); toms (k[7], .95f, .9f, .8f);
        return k;
    }();
    return kits[(size_t) juce::jlimit (0, 7, number)];
}

// Eigene Regler jedes Klangs. Sie gelten in GROOVE und auf der Drum-Seite und bleiben beim Preset-Wechsel stehen.
enum PadValue { pKit, pFilter, pCut, pReso, pEnv, pDrive, pCrush, pEcho, pSpace, pTune, pDecay, pPunch, pPan, pLevel, numPadValues };
inline const char* padKey (int v) { static constexpr const char* k[numPadValues] { "padKit", "padFlt", "padCut", "padRes", "padEnv", "padDrv", "padCru", "padEch", "padSpc", "padTun", "padDec", "padPun", "padPan", "padLev" }; return k[v]; }
inline juce::String padId (int v, int pad) { return padKey (v) + juce::String (pad); }
constexpr double echoBeats[] { 0.75, 0.5, 1.0, 0.25, 1.0 / 3.0, 0.375 };
using PadValues = std::array<std::array<std::atomic<float>*, numPadValues>, numPads>;

inline void addPadParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using namespace juce;
    const NormalisableRange<float> unit { 0.0f, 1.0f }, both { -1.0f, 1.0f }; NormalisableRange<float> hz (30.0f, 16000.0f); hz.setSkewForCentre (800.0f);
    StringArray from { "Kit of the Beat" }; for (int i = 1; i < kitNames().size(); ++i) from.add (kitNames()[i]);
    for (int i = 0; i < numPads; ++i)
    {
        const String name = padNames()[i] + " ";
        auto F = [&] (int v, const char* n, NormalisableRange<float> r, float def) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { padId (v, i), 3 }, name + n, r, def)); };
        auto C = [&] (int v, const char* n, const StringArray& c) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { padId (v, i), 3 }, name + n, c, 0)); };
        C (pKit, "Sound From", from); C (pFilter, "Filter", { "No Filter", "Low Pass", "High Pass", "Band Pass", "Notch" });
        F (pCut, "Cutoff", hz, 1000.0f); F (pReso, "Resonance", unit, 0.2f); F (pEnv, "Filter Env", both, 0.0f);
        F (pDrive, "Drive", unit, 0.0f); F (pCrush, "Crush", unit, 0.0f); F (pEcho, "Echo", unit, 0.0f); F (pSpace, "Reverb", unit, 0.0f);
        F (pTune, "Tune", { -24.0f, 24.0f }, 0.0f); F (pDecay, "Decay", both, 0.0f); F (pPunch, "Punch", both, 0.0f); F (pPan, "Pan", both, 0.0f); F (pLevel, "Volume", unit, 0.8f);
    }
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "padEchoTime", 3 }, "Drum Echo Time", StringArray { "Echo 1/8 D", "Echo 1/8", "Echo 1/4", "Echo 1/16", "Echo 1/8 T", "Echo 1/16 D" }, 0));
}

struct Settings
{
    int kit = 0, solo = 0;                                     // kit 0 = aus; solo 0 = ganzes Kit, sonst spielt jede Taste diesen Klang in ihrer Tonhoehe
    float tune = 0, decay = .5f, punch = .5f, tone = .5f, crunch = 0, level[4] { .8f, .8f, .8f, .8f }, velAmp = .6f;
    const float* padGain = nullptr;                            // Beat-Sequencer: Lautstaerke je Spur
    const PadValues* pads = nullptr;                           // eigene Regler je Klang
    double echoSeconds = 0.375;
};

class Engine
{
public:
    std::array<std::atomic<int>, numPads> hits {};             // Zaehler fuer die Anzeige

    void prepare (double rate) { sr = (float) rate; rnd.setSeed (909); plate.prepare (rate); for (auto& e : echo) e.init ((int) (rate * 1.6) + 8); tail = 0; for (auto& v : voices) v = {}; dc[0] = dc[1] = 0; dcK = 1.0f - std::exp (-6.2832f * 8.0f / sr); }
    bool active() const { if (tail > 0) return true; for (auto& v : voices) if (v.on) return true; return false; }
    void stopAll() { for (auto& v : voices) v.fadeStep = 1.0f / (.004f * sr); if (tail > 0) wetFade = 1.0f; }

    void render (juce::AudioBuffer<float>& out, const juce::MidiBuffer& midi, const Settings& s)
    {
        const int n = out.getNumSamples(); int pos = 0;
        auto upTo = [&] (int end) { if (end > pos && active()) mix (out, pos, end - pos, s); pos = juce::jmax (pos, end); };
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn() && s.kit > 0)      { upTo (juce::jlimit (0, n, meta.samplePosition)); start (m.getNoteNumber(), m.getFloatVelocity(), s); }
            else if (m.isAllSoundOff())         { upTo (juce::jlimit (0, n, meta.samplePosition)); stopAll(); }
        }
        upTo (n);
    }

private:
    struct Svf                                                  // Zustandsfilter: Tief-, Band- und Hochpass zugleich
    {
        float a = 0, b = 0, g = 0, k = 1, lp = 0, bp = 0, hp = 0;
        void set (float hz, float q, float rate) { g = std::tan (3.14159265f * juce::jlimit (10.0f, rate * .45f, hz) / rate); k = 1.0f / q; }
        void operator() (float x) { hp = (x - (g + k) * a - b) / (1.0f + g * (g + k)); bp = g * hp + a; a = g * hp + bp; lp = g * bp + b; b = g * bp + lp; }
    };
    struct Voice
    {
        bool on = false; Hit h {}; int pad = 0; float t = 0, gain = 0, vel = 1, fade = 1, fadeStep = 0, pitch = 1, bright = 1, panL = 1, panR = 1;
        float ph[6] {}, body = 1, kBody = 0, air = 1, kAir = 0, sw = 1, kSw = 0, click = 1, kClick = 0; float len = 1; Svf f1[2], f2[2]; int order = 0;
        int filter = 0; float cut = 1000, reso = 1, env = 0, drive = 0, every = 1, levels = 0, count = 0, held[2] {}, echo = 0, space = 0, punch = 0, punchK = 0; Svf own[2];
    };

    void start (int note, float vel, const Settings& s)
    {
        const int pad = s.solo > 0 ? s.solo - 1 : ((note - firstNote) % numPads + numPads) % numPads;
        for (auto& v : voices)                                  // derselbe Klang und offene gegen geschlossene Hat loesen sich ab
            if (v.on && (v.pad == pad || (groupOf (pad) == gHat && (pad == 6 || pad == 8) && v.pad == 10))) v.fadeStep = 1.0f / (.003f * sr);
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.on) { v = &x; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& x : voices) if (x.order < v->order) v = &x; }

        *v = {}; v->on = true; v->pad = pad; v->order = ++counter; auto own = [&] (int k, float def) { return s.pads != nullptr ? (*s.pads)[(size_t) pad][(size_t) k]->load (std::memory_order_relaxed) : def; };
        const int from = (int) own (pKit, 0); v->h = kit ((from > 0 ? from : s.kit) - 1)[(size_t) pad]; auto& h = v->h;
        h.pan = juce::jlimit (-1.0f, 1.0f, h.pan + own (pPan, 0));
        v->filter = (int) own (pFilter, 0); v->cut = own (pCut, 1000); v->env = own (pEnv, 0) * 5.0f; v->drive = own (pDrive, 0); v->echo = own (pEcho, 0); v->space = own (pSpace, 0);
        if (const float c = own (pCrush, 0); c > .001f) { v->levels = std::exp2 (11.0f - 8.5f * c); v->every = 1.0f + c * c * 40.0f * sr / 96000.0f; v->count = v->every; }
        v->reso = 1.0f / (1.6f - 1.5f * std::pow (own (pReso, .2f), .7f));
        const float punch = own (pPunch, 0); v->punch = punch > 0 ? 1.4f * punch : .92f * punch;
        v->vel = vel;
        v->pitch = std::exp2 ((s.tune + own (pTune, 0) + (s.solo > 0 ? (float) (note - 60) : 0.0f)) / 12.0f);
        v->bright = std::exp2 ((s.tone - .5f) * 2.6f + (vel - .8f) * 1.2f) * (s.solo > 0 ? std::sqrt (v->pitch) : 1.0f);
        v->len = std::exp2 ((s.decay - .5f) * 4.0f + own (pDecay, 0) * 2.5f);
        const float lv = s.level[groupOf (pad)] / .8f;
        const float pl = own (pLevel, .8f) / .8f;
        v->gain = pl * pl * h.level * lv * lv * (s.padGain != nullptr ? s.padGain[pad] : 1.0f) * .87f * std::pow (juce::jmax (.02f, vel) / .8f, s.velAmp * 1.6f);
        h.sweep *= .35f + 1.3f * s.punch;
        const float a = (h.pan + 1.0f) * .7853982f; v->panL = std::cos (a) * 1.414f; v->panR = std::sin (a) * 1.414f;
        auto k = [this] (float tau) { return std::exp (-1.0f / (juce::jmax (.0004f, tau) * sr)); };
        v->punchK = k (.012f);
        v->kBody = k (h.decay * v->len); v->kSw = k (h.sweepT); v->kClick = k (.0022f); v->kAir = v->kBody;
        for (auto& p : v->ph) p = rnd.nextFloat();
        auto filt = [&] (int which, float hz, float q) { for (int c = 0; c < 2; ++c) (which == 0 ? v->f1 : v->f2)[c].set (juce::jmin (hz, 18000.0f), q, sr); };
        switch (h.type)
        {
            case tKick:  v->ph[0] = 0; v->click = s.punch * 2.0f * v->bright; filt (0, 2600 * v->bright, .7f); filt (1, 105, 1.4f); break;
            case tSnare: v->ph[0] = v->ph[1] = 0; v->kBody = k (.6f * h.decay * v->len); v->kAir = k (1.25f * h.decay * v->len); filt (0, h.tone * v->bright, .8f); filt (1, 1100 * v->bright, .7f); break;
            case tClap:  filt (0, h.tone * v->bright * v->pitch, 1.7f); filt (1, 650, .7f); break;
            case tMetal: filt (0, h.tone * v->bright, 1.1f); filt (1, .72f * h.tone * v->bright, .75f); break;
            case tTom:   v->ph[0] = 0; v->kAir = k (.012f); filt (0, h.tone * v->bright, .8f); break;
            case tRim:   v->ph[0] = v->ph[1] = 0; filt (0, 900, .7f); break;
            case tBell:  filt (0, h.tone * v->bright, 1.0f); v->kAir = k (.012f); break;
            case tShake: filt (0, h.tone * v->bright, 1.3f); filt (1, .6f * h.tone, .7f); break;
            case tZap:   v->ph[0] = 0; break;
            case tBurst: v->kSw = k (h.sweepT * v->len); break;
        }
        hits[(size_t) pad].fetch_add (1);
    }

    void mix (juce::AudioBuffer<float>& out, int from, int n, const Settings& s)
    {
        auto* L = out.getWritePointer (0) + from; auto* R = out.getWritePointer (1) + from;
        std::array<float, 256> l, r;
        for (int done = 0; done < n;)
        {
            const int c = juce::jmin (256, n - done);
            std::fill_n (l.begin(), c, 0.0f); std::fill_n (r.begin(), c, 0.0f);
            bool sends = false; for (auto& v : voices) sends = sends || (v.on && v.echo + v.space > .001f);
            if (sends || tail > 0) { std::fill_n (toEcho.begin(), c, 0.0f); std::fill_n (toSpace.begin(), c, 0.0f); }
            for (auto& v : voices) if (v.on) one (v, l.data(), r.data(), c);
            const float drive = 1.0f + 9.0f * s.crunch * s.crunch, norm = s.crunch > .001f ? 1.0f / std::tanh (juce::jmin (3.0f, .9f * drive)) : 1.0f;
            for (int i = 0; i < c; ++i)
            {
                float x[2] { l[(size_t) i], r[(size_t) i] };
                for (int ch = 0; ch < 2; ++ch)
                {
                    if (s.crunch > .001f) x[ch] += juce::jmin (1.0f, 3.0f * s.crunch) * (std::tanh (drive * (x[ch] + .12f * x[ch] * x[ch])) * norm * .8f - x[ch]);
                    dc[ch] += (x[ch] - dc[ch]) * dcK; x[ch] -= dc[ch];
                }
                L[done + i] += x[0]; R[done + i] += x[1];
            }
            if (sends || tail > 0) wet (L + done, R + done, c, sends, s);
            done += c;
        }
    }

    // Echo (Ping-Pong) und Hall, gemeinsam fuer alle Klaenge; rechnet nur, solange etwas darin klingt
    void wet (float* L, float* R, int n, bool sends, const Settings& s)
    {
        if (tail <= 0) { for (auto& e : echo) e.clear(); plate.reset(); echoLp[0] = echoLp[1] = 0; echoNow = 0; wetFade = 0; }
        const float want = juce::jlimit (32.0f, 1.6f * sr, (float) s.echoSeconds * sr); if (echoNow <= 0) echoNow = want;
        if (sends) tail = (int) (3.5f * sr + 9.0f * want);
        const float glide = 1.0f - std::exp (-1.0f / (.05f * sr)), damp = 1.0f - std::exp (-6.2832f * 4200.0f / sr), low = 1.0f - std::exp (-6.2832f * 180.0f / sr), fadeStep = 1.0f / (.004f * sr);
        std::array<float, 256> a, b;
        for (int i = 0; i < n; ++i) a[(size_t) i] = b[(size_t) i] = toSpace[(size_t) i];
        plate.process (a.data(), b.data(), n, .42f, .4f, 1.0f);
        for (int i = 0; i < n; ++i)
        {
            echoNow += (want - echoNow) * glide; float y[2];
            for (int c = 0; c < 2; ++c) { y[c] = echo[c].cubic (echoNow); echoLp[c] += (y[c] - echoLp[c]) * damp; }
            echoHp += (toEcho[(size_t) i] - echoHp) * low;                       // der Bass bleibt trocken
            echo[0].write (toEcho[(size_t) i] - echoHp + .45f * echoLp[1]); echo[1].write (.9f * echoLp[0]);
            float f = 1.0f; if (wetFade > 0) { wetFade -= fadeStep; f = juce::jmax (0.0f, wetFade); if (wetFade <= 0) { wetFade = 0; tail = 0; return; } }
            L[i] += (a[(size_t) i] - 1.3f * toSpace[(size_t) i] + y[0]) * f; R[i] += (b[(size_t) i] - 1.3f * toSpace[(size_t) i] + y[1]) * f;
        }
        tail -= n;
    }

    float white() { return rnd.nextFloat() * 2.0f - 1.0f; }
    static float shape (float x, float d) { const float g = 1.0f + 7.0f * d; return std::tanh (g * x) / std::tanh (g); }

    void one (Voice& v, float* L, float* R, int n)
    {
        const auto& h = v.h; const float dt = 1.0f / sr; constexpr float tau = 6.2831853f;
        static constexpr float metal[6] { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
        auto step = [dt] (float& p, float hz) { p += hz * dt; if (p >= 1.0f) p -= std::floor (p); };
        for (int i = 0; i < n; ++i)
        {
            float x[2] {};
            switch (h.type)
            {
                case tKick:
                {
                    const float hold = .012f, env = v.t < hold ? 1.0f : (v.body *= v.kBody);
                    step (v.ph[0], h.f * v.pitch * (1.0f + h.sweep * v.sw)); v.sw *= v.kSw;
                    const float b = shape (std::sin (tau * v.ph[0]) * env, h.drive);
                    v.f1[0] (white() * h.noise * v.click); v.click *= v.kClick;
                    float rum = 0;
                    if (h.tone > 0) { v.f2[0] (white() * .5f + std::sin (tau * v.ph[0]) * .35f); rum = v.f2[0].lp * h.tone * 2.4f * (1.0f - std::exp (-v.t / .07f)) * std::exp (-v.t / (.24f * v.len)); }
                    x[0] = x[1] = b * .95f + v.f1[0].bp * .8f + rum;
                    break;
                }
                case tSnare:
                {
                    step (v.ph[0], h.f * v.pitch * (1.0f + h.sweep * v.sw)); step (v.ph[1], 1.78f * h.f * v.pitch * (1.0f + h.sweep * v.sw)); v.sw *= v.kSw;
                    const float b = (std::sin (tau * v.ph[0]) * .75f + std::sin (tau * v.ph[1]) * .4f) * v.body; v.body *= v.kBody; v.air *= v.kAir;
                    for (int c = 0; c < 2; ++c) { v.f1[c] (white()); v.f2[c] (v.f1[c].lp * .8f + v.f1[c].bp * .5f); x[c] = shape (b + v.f2[c].hp * v.air * h.noise * 1.3f, h.drive * .6f) * .8f; }
                    break;
                }
                case tClap:
                {
                    float e = 0; for (int q = 0; q < 3; ++q) { const float d = v.t - .0105f * (float) q; if (d >= 0) e = juce::jmax (e, d < .0105f || q == 2 ? std::exp (-d / .0035f) : 0.0f); }
                    if (v.t > .031f) e = juce::jmax (e, .75f * (v.body *= v.kBody));
                    for (int c = 0; c < 2; ++c) { v.f1[c] (white()); v.f2[c] (v.f1[c].bp); x[c] = shape (v.f2[c].hp * e * 1.7f, h.drive * .7f); }
                    break;
                }
                case tMetal:
                {
                    float q = 0; for (int k = 0; k < 6; ++k) { step (v.ph[k], metal[k] * h.f * v.pitch * (h.decay > .4f ? 1.0f + .37f * (float) (k % 3) : 1.0f)); q += v.ph[k] < .5f ? 1.0f : -1.0f; }
                    v.body *= v.kBody; const float att = juce::jmin (1.0f, v.t / .0006f);
                    for (int c = 0; c < 2; ++c) { v.f1[c] (q * .3f * (1.0f - .6f * h.noise) + white() * 1.3f * h.noise); v.f2[c] (v.f1[c].bp * .8f + v.f1[c].hp * .55f); x[c] = v.f2[c].hp * v.body * att * 1.2f; }
                    break;
                }
                case tTom:
                {
                    step (v.ph[0], h.f * v.pitch * (1.0f + h.sweep * v.sw)); v.sw *= v.kSw; v.body *= v.kBody; v.air *= v.kAir;
                    v.f1[0] (white()); x[0] = x[1] = shape (std::sin (tau * v.ph[0]) * v.body, h.drive) * .85f + v.f1[0].bp * v.air * h.noise * 3.0f;
                    break;
                }
                case tRim:
                {
                    step (v.ph[0], h.f * v.pitch); step (v.ph[1], h.tone * v.pitch); v.body *= v.kBody;
                    v.f1[0] (white() * h.noise); x[0] = x[1] = shape ((std::sin (tau * v.ph[0]) * .7f + std::sin (tau * v.ph[1]) * .6f + v.f1[0].hp * .5f) * v.body * juce::jmin (1.0f, v.t / .0003f), h.drive);
                    break;
                }
                case tBell:
                {
                    step (v.ph[0], h.f * v.pitch); step (v.ph[1], 1.482f * h.f * v.pitch); v.body *= v.kBody; v.air *= v.kAir;
                    v.f1[0] ((v.ph[0] < .5f ? 1.0f : -1.0f) + (v.ph[1] < .5f ? 1.0f : -1.0f)); x[0] = x[1] = shape (v.f1[0].bp * (.45f * v.body + .45f * v.air), h.drive) * .7f;
                    break;
                }
                case tShake:
                {
                    const float e = v.t < h.sweepT ? v.t / h.sweepT : (v.body *= v.kBody);
                    for (int c = 0; c < 2; ++c) { v.f1[c] (white()); v.f2[c] (v.f1[c].bp); x[c] = v.f2[c].hp * e * e * 1.6f; }
                    break;
                }
                case tZap:
                    step (v.ph[0], h.f * v.pitch * (1.0f + h.sweep * v.sw)); v.sw *= v.kSw; v.body *= v.kBody;
                    x[0] = x[1] = shape (std::sin (tau * v.ph[0]) * v.body * juce::jmin (1.0f, v.t / .0005f), h.drive) * .8f;
                    break;
                case tBurst:
                    if ((v.order + i) % 16 == 0 || v.t <= 0) for (auto& f : v.f1) f.set (juce::jmin (17000.0f, 180.0f + h.tone * v.bright * v.pitch * v.sw), 1.6f, sr);
                    v.sw *= v.kSw; v.body *= v.kBody;
                    for (int c = 0; c < 2; ++c) { v.f1[c] (white()); x[c] = shape (v.f1[c].lp * v.body * juce::jmin (1.0f, v.t / .002f), h.drive * .5f) * .8f; }
                    break;
            }
            v.t += dt;
            if (v.fadeStep > 0) v.fade -= v.fadeStep;
            if (v.punch != 0) { const float e = 1.0f + v.punch; x[0] *= e; x[1] *= e; v.punch = std::abs (v.punch) < .001f ? 0.0f : v.punch * v.punchK; }
            if (v.filter > 0)
            {
                if ((i & 15) == 0 || v.t <= dt) { const float hz = juce::jlimit (30.0f, 17000.0f, v.cut * std::exp2 (v.env * std::exp (-v.t / (.09f * v.len)))); for (auto& f : v.own) f.set (hz, v.reso, sr); }
                for (int c = 0; c < 2; ++c) { auto& f = v.own[c]; f (x[c]); x[c] = v.filter == 1 ? f.lp : v.filter == 2 ? f.hp : v.filter == 3 ? f.bp * f.k * juce::jmin (4.0f, 1.2f + .5f / f.k) : f.lp + f.hp; }
            }
            if (v.drive > .001f)
            {
                const float d = v.drive, m = juce::jmin (1.0f, 4.0f * d), a = 1.0f + 14.0f * d * d, out = 1.0f / std::pow (a, .45f);
                for (auto& q : x) q += m * (std::tanh (a * q + .15f * d) * out - std::tanh (.15f * d) * out - q);
            }
            if (v.levels > 0)
            {
                v.count += 1.0f; if (v.count >= v.every) { v.count -= v.every; for (int c = 0; c < 2; ++c) v.held[c] = std::round (x[c] * v.levels) / v.levels; }
                x[0] = v.held[0]; x[1] = v.held[1];
            }
            const float g = v.gain * juce::jmax (0.0f, v.fade);
            if (v.echo + v.space > .001f) { const float m = .5f * (x[0] + x[1]) * g; toEcho[(size_t) i] += m * v.echo * .8f; toSpace[(size_t) i] += m * v.space * .55f; }
            L[i] += x[0] * g * v.panL; R[i] += x[1] * g * v.panR;
            if (v.fade <= 0) { v.on = false; return; }
        }
        const bool quiet = juce::jmax (v.body, h.type == tSnare ? v.air : 0.0f) < 1.0e-4f;
        if (v.t > .06f && quiet && ! (h.type == tKick && h.tone > 0 && v.t < 2.4f * v.len)) v.on = false;
    }

    std::array<Voice, 20> voices {};
    fx::Plate plate; fx::DelayLine echo[2]; std::array<float, 256> toEcho {}, toSpace {};
    float echoNow = 0, echoLp[2] {}, echoHp = 0, wetFade = 0; int tail = 0;           // tail: so lange klingen Echo und Hall noch
    float sr = 96000, dc[2] {}, dcK = 0; int counter = 0;
    juce::Random rnd { 909 };
};
}
