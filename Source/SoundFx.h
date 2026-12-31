#pragma once

#include "Live.h"

// Zweiter Filter und weitere Effekte des Synths, dazu die Regler des Klaviers. Alles gehoert zum Preset und ist in Grundstellung bitgenau unhoerbar.
namespace sound
{
enum Filter2 { f2Off, f2Low, f2High, f2Band, f2Notch, f2Comb, f2Vowel };
constexpr double lfoBeats[] { 8.0, 4.0, 2.0, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25 };

inline void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using namespace juce;
    auto F = [&] (const char* id, const char* name, NormalisableRange<float> r, float def) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 3 }, name, r, def)); };
    const NormalisableRange<float> unit { 0.0f, 1.0f }, both { -1.0f, 1.0f };
    NormalisableRange<float> hz (30.0f, 16000.0f); hz.setSkewForCentre (800.0f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "flt2Type", 3 }, "Filter 2 Type", StringArray { "Off", "Low Pass", "High Pass", "Band Pass", "Notch", "Comb", "Vowel" }, 0));
    F ("flt2Cut",  "Filter 2 Cutoff",    hz, 1000.0f);
    F ("flt2Reso", "Filter 2 Resonance", unit, 0.3f);
    F ("flt2Env",  "Filter 2 Follow",    both, 0.0f);
    F ("flt2Wob",  "Filter 2 Wobble",    unit, 0.0f);
    F ("flt2Mix",  "Filter 2 Mix",       unit, 1.0f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "fxRate", 3 }, "Wobble Rate", StringArray { "2 Bars", "1/1", "1/2", "1/4", "1/8 D", "1/8", "1/8 T", "1/16" }, 3));
    F ("fxGrit",   "Grit",      unit, 0.0f);
    F ("fxFlange", "Flanger",   unit, 0.0f);
    F ("fxPan",    "Auto Pan",  unit, 0.0f);
    F ("fxAir",    "Air",       unit, 0.0f);
    F ("fxMono",   "Mono Bass", unit, 0.0f);
    F ("pnoHammer", "Piano Hammer Noise", both, 0.0f);
    F ("pnoRing",   "Piano Ring",         both, 0.0f);
    F ("pnoBody",   "Piano Body",         both, 0.0f);
    F ("pnoMetal",  "Piano Metal",        unit, 0.0f);
}

class Effects
{
public:
    struct Settings { int type = 0, rate = 3; float cutoff = 1000, reso = 0.3f, follow = 0, wobble = 0, mix = 1, grit = 0, flange = 0, pan = 0, air = 0, mono = 0; };

    void prepare (double rate) { sr = rate; comb.setSize (2, (int) (rate / 28.0) + 8); flanger.setSize (2, (int) (rate * 0.012) + 8); reset(); }
    void reset()
    {
        comb.clear(); flanger.clear(); for (auto& f : bank) f.reset();
        for (auto* a : { split, high, side, damp }) a[0] = a[1] = 0;
        env = wet = 0; phase = 0; type = f2Off; write = writeF = 0; grit = flange = pan = air = mono = 0; follow = wobble = mix = 0; fresh = true;
    }

    void process (float* L, float* R, int n, const Settings& s, double beat, double beatsPerSample, bool running)
    {
        const bool idle = s.type == f2Off && wet <= 0 && s.grit + s.flange + s.pan + s.air + s.mono < 0.001f && grit + flange + pan + air + mono < 0.0005f;
        if (idle) { grit = flange = pan = air = mono = 0; fresh = true; return; }
        if (fresh) { cutoff = std::log2 (s.cutoff); follow = s.follow; wobble = s.wobble; mix = s.mix; reso = s.reso; fresh = false; }

        const float slow = k (0.02f), fast = k (0.004f), fade = 1.0f / (0.006f * (float) sr), release = k (0.12f);
        const float splitK = pole (180.0f), airK = pole (5200.0f), sideK = pole (260.0f), want = std::log2 (s.cutoff);
        const double period = lfoBeats[(size_t) juce::jlimit (0, 7, s.rate)];
        if (running) phase = beat / period - std::floor (beat / period);
        const double step = beatsPerSample / period;
        constexpr float tau = juce::MathConstants<float>::twoPi;
        for (int i = 0; i < n; ++i)
        {
            float x[2] { L[i], R[i] };
            auto glide = [slow] (float& v, float to) { v += (to - v) * slow; };
            glide (grit, s.grit); glide (flange, s.flange); glide (pan, s.pan); glide (air, s.air); glide (mono, s.mono);
            glide (cutoff, want); glide (reso, s.reso); glide (follow, s.follow); glide (wobble, s.wobble); glide (mix, s.mix);
            phase += step; if (phase >= 1.0) phase -= 1.0;
            const float loud = juce::jmax (std::abs (x[0]), std::abs (x[1])); env += (loud - env) * (loud > env ? fast : release);

            // --- Grit: verzerrt nur oberhalb des Basses, das Fundament bleibt sauber
            if (grit > 0.0005f)
            {
                const float g = 1.0f + 24.0f * grit * grit, m = juce::jmin (1.0f, 4.0f * grit), level = 0.9f / std::pow (g, 0.55f);
                for (int c = 0; c < 2; ++c)
                {
                    split[c] += (x[c] - split[c]) * splitK; const float top = x[c] - split[c];
                    x[c] = split[c] + top + m * (std::tanh (g * top) * level - top);
                }
            }

            // --- Filter 2: beim Wechsel der Art kurz ueberblenden
            if (type != s.type) { wet -= fade; if (wet <= 0) { wet = 0; type = s.type; for (auto& f : bank) f.reset(); comb.clear(); damp[0] = damp[1] = 0; tick = 0; } }
            else if (type != f2Off) wet = juce::jmin (1.0f, wet + fade);
            if (type != f2Off)
            {
                if ((tick++ & 15) == 0) tune();
                const float amount = wet * mix;
                for (int c = 0; c < 2; ++c) { const float y = filter (x[c], c); x[c] += (y - x[c]) * amount; }
                write = write + 1 == comb.getNumSamples() ? 0 : write + 1;
            }

            // --- Flanger
            if (flange > 0.0005f)
            {
                slowPhase += 0.17 / sr; slowPhase -= std::floor (slowPhase);
                for (int c = 0; c < 2; ++c)
                {
                    const float ms = 0.4f + 2.6f * (1.0f + std::sin (tau * ((float) slowPhase + 0.22f * (float) c)));
                    const float y = read (flanger, writeF, c, ms * 0.001f * (float) sr);
                    flanger.setSample (c, writeF, x[c] + y * -0.62f * flange);
                    x[c] = (x[c] + y * flange) * (1.0f - 0.22f * flange);
                }
                writeF = writeF + 1 == flanger.getNumSamples() ? 0 : writeF + 1;
            }

            // --- Air: hebt die Hoehen und fuegt feine Obertoene hinzu
            if (air > 0.0005f)
                for (int c = 0; c < 2; ++c) { high[c] += (x[c] - high[c]) * airK; const float h = x[c] - high[c]; x[c] += air * (0.9f * h + 0.35f * std::tanh (4.0f * h)); }

            if (pan > 0.0005f)
            {
                const float p = pan * std::sin (tau * (float) phase);
                x[0] *= juce::jmin (1.0f, 1.0f - p); x[1] *= juce::jmin (1.0f, 1.0f + p);
            }

            // --- Mono Bass: die Tiefen ruecken in die Mitte
            if (mono > 0.0005f)
            {
                const float mid = 0.5f * (x[0] + x[1]); float d = 0.5f * (x[0] - x[1]);
                side[0] += (d - side[0]) * sideK; side[1] += (side[0] - side[1]) * sideK; d -= side[1] * mono;
                x[0] = mid + d; x[1] = mid - d;
            }
            L[i] = x[0]; R[i] = x[1];
        }
    }

private:
    float k (float seconds) const { return 1.0f - std::exp (-1.0f / (seconds * (float) sr)); }
    float pole (float hz) const { return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / (float) sr); }
    static float read (const juce::AudioBuffer<float>& b, int w, int c, float d)
    {
        const int size = b.getNumSamples(); d = juce::jlimit (1.0f, (float) size - 3.0f, d);
        const int whole = (int) d; const float f = d - (float) whole;
        const float a = b.getSample (c, (w - whole + size) % size), e = b.getSample (c, (w - whole - 1 + size) % size);
        return a + (e - a) * f;
    }
    void tune()
    {
        const float wob = wobble * std::sin (juce::MathConstants<float>::twoPi * (float) phase);
        const float oct = cutoff + follow * 5.0f * juce::jmin (1.0f, env * 2.5f) + 2.5f * wob, hz = juce::jlimit (30.0f, 17000.0f, std::exp2 (oct));
        damping = 1.6f - 1.52f * std::pow (reso, 0.7f);
        if (type == f2Comb) { combLength = (float) sr / juce::jmin (4000.0f, hz); combBack = 0.5f + 0.43f * reso; combGain = 0.85f * std::sqrt (1.0f - combBack * combBack); return; }
        if (type != f2Vowel) { bank[0].set (sr, hz, damping); bank[1].set (sr, hz, 1.35f); return; }
        // CUTOFF wandert durch A E I O U
        static constexpr float formant[5][3] { { 800, 1150, 2900 }, { 400, 1700, 2600 }, { 300, 2250, 3000 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
        const float at = juce::jlimit (0.0f, 3.999f, (std::log2 (hz) - 5.5f) / 8.0f * 4.0f); const int v = (int) at; const float f = at - (float) v;
        for (int q = 0; q < 3; ++q) bank[q].set (sr, formant[v][q] * std::pow (formant[v + 1][q] / formant[v][q], f), 0.28f - 0.2f * reso);
    }
    float filter (float x, int c)
    {
        switch (type)
        {
            case f2Low:   return bank[1] (bank[0] (x, c).low, c).low;
            case f2High:  return bank[1] (bank[0] (x, c).high, c).high;
            case f2Band:  return bank[0] (x, c).band * damping * (1.5f + 2.0f * reso);
            case f2Notch: { const auto o = bank[0] (x, c); return o.low + o.high; }
            case f2Comb:
            {
                const float y = read (comb, write, c, combLength);
                damp[c] += (y - damp[c]) * pole6500();
                comb.setSample (c, write, x + damp[c] * combBack);
                return (x + y) * combGain;
            }
            case f2Vowel: return (1.3f + 1.8f * reso) * (bank[0] (x, c).band * bank[0].k * 1.6f + bank[1] (x, c).band * bank[1].k * 1.3f + bank[2] (x, c).band * bank[2].k * 0.8f);
            default:      return x;
        }
    }
    float pole6500() { if (combK <= 0 || ! juce::exactlyEqual (combRate, sr)) { combK = pole (6500.0f); combRate = sr; } return combK; }

    double sr = 44100, phase = 0, slowPhase = 0, combRate = 0;
    juce::AudioBuffer<float> comb, flanger; live::Svf bank[3];
    int type = f2Off, write = 0, writeF = 0; unsigned tick = 0; bool fresh = true;
    float split[2] {}, high[2] {}, side[2] {}, damp[2] {}, env = 0, wet = 0, combLength = 100, combBack = 0.5f, combGain = 0.7f, damping = 1, combK = 0;
    float grit = 0, flange = 0, pan = 0, air = 0, mono = 0, cutoff = 10, reso = 0.3f, follow = 0, wobble = 0, mix = 1;
};
}
