#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <cmath>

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

struct Settings
{
    int kit = 0, solo = 0;                                     // kit 0 = aus; solo 0 = ganzes Kit, sonst spielt jede Taste diesen Klang in ihrer Tonhoehe
    float tune = 0, decay = .5f, punch = .5f, tone = .5f, crunch = 0, level[4] { .8f, .8f, .8f, .8f }, velAmp = .6f;
    const float* padGain = nullptr;                            // Beat-Sequencer: Lautstaerke je Spur
};

class Engine
{
public:
    std::array<std::atomic<int>, numPads> hits {};             // Zaehler fuer die Anzeige

    void prepare (double rate) { sr = (float) rate; for (auto& v : voices) v = {}; dc[0] = dc[1] = 0; dcK = 1.0f - std::exp (-6.2832f * 8.0f / sr); }
    bool active() const { for (auto& v : voices) if (v.on) return true; return false; }
    void stopAll() { for (auto& v : voices) v.fadeStep = 1.0f / (.004f * sr); }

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
    };

    void start (int note, float vel, const Settings& s)
    {
        const int pad = s.solo > 0 ? s.solo - 1 : ((note - firstNote) % numPads + numPads) % numPads;
        for (auto& v : voices)                                  // derselbe Klang und offene gegen geschlossene Hat loesen sich ab
            if (v.on && (v.pad == pad || (groupOf (pad) == gHat && (pad == 6 || pad == 8) && v.pad == 10))) v.fadeStep = 1.0f / (.003f * sr);
        Voice* v = nullptr;
        for (auto& x : voices) if (! x.on) { v = &x; break; }
        if (v == nullptr) { v = &voices[0]; for (auto& x : voices) if (x.order < v->order) v = &x; }

        *v = {}; v->on = true; v->pad = pad; v->order = ++counter; v->h = kit (s.kit - 1)[(size_t) pad]; auto& h = v->h;
        v->vel = vel;
        v->pitch = std::exp2 ((s.tune + (s.solo > 0 ? (float) (note - 60) : 0.0f)) / 12.0f);
        v->bright = std::exp2 ((s.tone - .5f) * 2.6f + (vel - .8f) * 1.2f) * (s.solo > 0 ? std::sqrt (v->pitch) : 1.0f);
        v->len = std::exp2 ((s.decay - .5f) * 4.0f);
        const float lv = s.level[groupOf (pad)] / .8f;
        v->gain = h.level * lv * lv * (s.padGain != nullptr ? s.padGain[pad] : 1.0f) * .87f * std::pow (juce::jmax (.02f, vel) / .8f, s.velAmp * 1.6f);
        h.sweep *= .35f + 1.3f * s.punch;
        const float a = (h.pan + 1.0f) * .7853982f; v->panL = std::cos (a) * 1.414f; v->panR = std::sin (a) * 1.414f;
        auto k = [this] (float tau) { return std::exp (-1.0f / (juce::jmax (.0004f, tau) * sr)); };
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
            done += c;
        }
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
            const float g = v.gain * juce::jmax (0.0f, v.fade);
            L[i] += x[0] * g * v.panL; R[i] += x[1] * g * v.panR;
            if (v.fade <= 0) { v.on = false; return; }
        }
        const bool quiet = juce::jmax (v.body, h.type == tSnare ? v.air : 0.0f) < 1.0e-4f;
        if (v.t > .06f && quiet && ! (h.type == tKick && h.tone > 0 && v.t < 2.4f * v.len)) v.on = false;
    }

    std::array<Voice, 20> voices {};
    float sr = 96000, dc[2] {}, dcK = 0; int counter = 0;
    juce::Random rnd { 909 };
};
}
