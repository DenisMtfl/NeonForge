#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>

// Seite LIVE: DJ-Filter, Build-up mit Drop, Beat Repeat und Tape Stop fuer Synth und Beat zusammen, dazu der Tape-Effekt des Synths.
namespace live
{
constexpr std::array<double, 5> repeatBeats { 0.0, 1.0, 0.5, 0.25, 0.125 };
constexpr std::array<int, 4> riseBars { 0, 2, 4, 8 };
constexpr double longestSeconds = 3.2;                     // ein Viertel bei 20 BPM passt hinein

inline void addParameters (juce::AudioProcessorValueTreeState::ParameterLayout& l)
{
    using namespace juce;
    auto F = [&] (const char* id, const char* name, NormalisableRange<float> r, float def) { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 3 }, name, r, def)); };
    const NormalisableRange<float> unit { 0.0f, 1.0f };
    F ("liveFilter", "Live Filter", { -1.0f, 1.0f }, 0.0f);
    F ("liveReso",   "Live Filter Resonance", unit, 0.35f);
    F ("liveBuild",  "Live Build", unit, 0.0f);
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "liveRise", 3 },   "Live Build-up", StringArray { "Off", "2 Bars", "4 Bars", "8 Bars" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "liveRepeat", 3 }, "Live Repeat", StringArray { "Off", "1/4", "1/8", "1/16", "1/32" }, 0));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "liveStop", 3 }, "Live Tape Stop", false));
    F ("tapeAge",   "Tape Age",    unit, 0.0f);
    F ("tapeWow",   "Tape Wobble", unit, 0.0f);
    F ("tapeNoise", "Tape Noise",  unit, 0.0f);
}

// Zustandsvariables Filter, 12 dB
struct Svf
{
    float a1 = 0, a2 = 0, a3 = 0, k = 1.4f, s1[2] {}, s2[2] {};
    void reset() { s1[0] = s1[1] = s2[0] = s2[1] = 0; }
    void set (double sr, float hz, float damping)
    {
        const float g = (float) std::tan (juce::MathConstants<double>::pi * juce::jlimit (15.0, sr * 0.45, (double) hz) / sr);
        k = damping; a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    struct Out { float low, band, high; };
    Out operator() (float x, int c) noexcept
    {
        const float v3 = x - s2[c], v1 = a1 * s1[c] + a2 * v3, v2 = s2[c] + a2 * s1[c] + a3 * v3;
        s1[c] = 2.0f * v1 - s1[c]; s2[c] = 2.0f * v2 - s2[c];
        return { v2, v1, x - k * v1 - v2 };
    }
};

//==============================================================================
class Performer
{
public:
    struct Settings { float filter = 0, reso = 0.35f, build = 0; int rise = 0, repeat = 0; bool stop = false; };

    // fuer die Anzeige: -1 nichts, 0..1 der Build-up laeuft, 2 er ist fertig
    std::atomic<float> progress { -1.0f };

    void prepare (double rate)
    {
        sr = rate; size = (int) (rate * longestSeconds) + 8;
        for (auto* b : { &history, &loop, &tape }) b->setSize (2, size);
        reset();
    }
    void reset()
    {
        for (auto* b : { &history, &loop, &tape }) b->clear();
        for (auto* f : { &low1, &low2, &high1, &high2, &wind }) f->reset();
        write = filled = 0; looping = stopping = false; wetLoop = wetStop = 0; filterNow = buildNow = windNow = 0; left = 0; riseSeen = 0; armed = false; progress.store (-1.0f);
    }

    void process (float* L, float* R, int n, const Settings& wanted, double beat, double beatsPerSample, bool running)
    {
        auto s = wanted; if (! running) s.repeat = 0;          // haelt der Song an, darf keine Schleife weiterlaufen
        // --- Build-up: endet immer auf einer Takteins, die Laenge zaehlt in Vierteln und ueberlebt so Schleifen im Song
        if (s.rise != riseSeen) { riseSeen = s.rise; armed = s.rise > 0; left = 0; progress.store (-1.0f); }
        if (armed && running)
        {
            armed = false; const double bars = riseBars[(size_t) juce::jlimit (0, 3, s.rise)];
            left = whole = (std::floor ((beat + 1.0) / 4.0) + bars) * 4.0 - beat;
        }
        if (! running && left > 0) { left = 0; progress.store (2.0f); }

        const bool idle = left <= 0 && s.repeat == 0 && ! looping && ! s.stop && ! stopping && std::abs (s.filter) < 0.004f && s.build < 0.004f
                          && std::abs (filterNow) < 0.002f && buildNow < 0.002f && windNow < 1.0e-5f;
        if (idle)                                              // unberuehrt: nur mitschreiben, das Signal bleibt bitgenau
        {
            filterNow = buildNow = windNow = 0;
            for (int i = 0; i < n; ++i) remember (L[i], R[i]);
            return;
        }

        const float slow = coefficient (0.02f), fast = coefficient (0.004f);
        const float loopStep = 1.0f / (0.003f * (float) sr), stopStep = 1.0f / (0.008f * (float) sr);
        for (int i = 0; i < n; ++i)
        {
            const double at = beat + beatsPerSample * i;
            float x[2] { L[i], R[i] };

            float build = s.build; int repeat = s.repeat;
            if (left > 0)
            {
                const double done = 1.0 - left / whole;
                build = juce::jmax (build, (float) std::pow (done, 1.3));
                if (repeat == 0 && left <= 2.0) repeat = left <= 1.0 ? 3 : 2;      // die letzten zwei Schlaege stottern
                left -= beatsPerSample;
                if (left <= beatsPerSample * 0.5) { left = 0; progress.store (2.0f); } else progress.store ((float) done);
            }

            // --- Repeat: die Schleife beginnt am letzten Rasterpunkt, darum sitzt sie auch bei spaetem Druck im Takt
            if (repeat > 0 && (! looping || releasing)) startLoop (repeatBeats[(size_t) repeat], at, beatsPerSample);
            if (looping)
            {
                releasing = repeat == 0;
                if (! releasing) { const double len = repeatBeats[(size_t) repeat] / beatsPerSample; if (std::abs (len - loopLen) > 1.0) { loopWas = loopLen; loopFade = 0; } loopLen = juce::jmin (len, (double) size - 8); }
                if (loopFill < size) { loop.setSample (0, loopFill, x[0]); loop.setSample (1, loopFill, x[1]); ++loopFill; }
                wetLoop = juce::jlimit (0.0f, 1.0f, wetLoop + (releasing ? -loopStep : loopStep));
                loopFade = juce::jmin (1.0f, loopFade + loopStep);
            }
            remember (x[0], x[1]);
            if (looping)
            {
                for (int c = 0; c < 2; ++c)
                {
                    float y = readLoop (c, loopLen);
                    if (loopFade < 1.0f) y = readLoop (c, loopWas) * (1.0f - loopFade) + y * loopFade;
                    x[c] += (y - x[c]) * wetLoop;
                }
                loopTime += 1.0;
                if (releasing && wetLoop <= 0) looping = false;
            }

            // --- Tape Stop: die Wiedergabe wird langsamer, bis sie steht; Loslassen springt zurueck in den Song
            if (s.stop && (! stopping || leaving)) { stopping = true; stopTime = 0; stopLag = 0; wetStop = leaving ? wetStop : 0; stopLen = juce::jlimit (0.35, 1.0, 1.0 / (beatsPerSample * sr)) * sr; }
            if (stopping)
            {
                leaving = ! s.stop;
                wetStop = juce::jlimit (0.0f, 1.0f, wetStop + (leaving ? -stopStep : stopStep));
                const double rate = juce::jmax (0.0, 1.0 - stopTime / stopLen);
                if (stopTime < (double) size - 4) for (int c = 0; c < 2; ++c) tape.setSample (c, (int) stopTime, x[c]);
                const double from = juce::jmax (0.0, stopTime - stopLag); const int i0 = (int) from; const float frac = (float) (from - i0), gain = (float) juce::jmin (1.0, rate / 0.2);
                for (int c = 0; c < 2; ++c)
                {
                    const float a = tape.getSample (c, juce::jmin (i0, size - 1)), b = tape.getSample (c, juce::jmin (i0 + 1, (int) juce::jmin (stopTime, (double) size - 1)));
                    x[c] += ((a + (b - a) * frac) * gain - x[c]) * wetStop;
                }
                stopLag += 1.0 - rate; if (stopTime < stopLen + 8) stopTime += 1.0;
                if (leaving && wetStop <= 0) stopping = leaving = false;
            }

            // --- Filter: links Tiefpass, rechts Hochpass; der Build-up hebt den Hochpass mit an
            filterNow += (s.filter - filterNow) * slow; buildNow += (build - buildNow) * (build < buildNow ? fast : slow);
            const float lowAmt = juce::jmax (0.0f, -filterNow), highAmt = juce::jmax (0.0f, filterNow, buildNow * 0.62f);
            if ((tick++ & 15) == 0)
            {
                const float damp = 1.5f - 1.25f * s.reso;
                low1.set (sr, 20000.0f * std::pow (0.0045f, lowAmt), damp); low2.set (sr, 20000.0f * std::pow (0.0045f, lowAmt), 1.4f);
                high1.set (sr, 20.0f * std::pow (450.0f, highAmt), damp);   high2.set (sr, 20.0f * std::pow (450.0f, highAmt), 1.4f);
                wind.set (sr, 500.0f * std::pow (16.0f, buildNow), 0.9f);
            }
            const float lowMix = juce::jmin (1.0f, lowAmt * 25.0f), highMix = juce::jmin (1.0f, highAmt * 25.0f);
            for (int c = 0; c < 2; ++c)
            {
                x[c] += (low2 (low1 (x[c], c).low, c).low - x[c]) * lowMix;
                x[c] += (high2 (high1 (x[c], c).high, c).high - x[c]) * highMix;
            }

            // --- Rauschen des Build-ups, ab der Haelfte im Takt gehackt, immer schneller
            float want = running ? buildNow * buildNow * 0.2f : 0.0f;
            if (buildNow > 0.5f) { const double step = buildNow > 0.75f ? 0.25 : 0.5, in = at / step - std::floor (at / step); want *= in < 0.55 ? 1.0f : 0.35f; }
            windNow += (want - windNow) * fast;
            if (windNow > 1.0e-5f)
                for (int c = 0; c < 2; ++c) x[c] += wind (random.nextFloat() * 2.0f - 1.0f, c).band * windNow;

            L[i] = x[0]; R[i] = x[1];
        }
    }

private:
    float coefficient (float seconds) const { return 1.0f - std::exp (-1.0f / (seconds * (float) sr)); }
    void remember (float l, float r)
    {
        history.setSample (0, write, l); history.setSample (1, write, r);
        write = write + 1 == size ? 0 : write + 1; if (filled < size) ++filled;
    }
    void startLoop (double beats, double at, double beatsPerSample)
    {
        const double since = (at - beats * std::floor (at / beats + 1.0e-7)) / beatsPerSample;
        const int back = juce::jlimit (0, juce::jmin (filled, size - 8), (int) std::floor (juce::jmax (0.0, since) + 0.5));
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < back; ++k) loop.setSample (c, k, history.getSample (c, (write - back + k + size) % size));
        loopFill = back; loopTime = back; loopLen = loopWas = juce::jmin (beats / beatsPerSample, (double) size - 8); loopFade = 1.0f; looping = true; releasing = false;
    }
    float readLoop (int c, double len) const
    {
        const double round = std::floor (loopTime / len), in = loopTime - round * len;
        float gain = (float) juce::jmin (1.0, (len - in) / (0.002 * sr));                       // Naht ohne Knacken
        if (round > 0) gain = juce::jmin (gain, (float) ((in + 1.0) / (0.0004 * sr)));
        return loop.getSample (c, juce::jlimit (0, juce::jmax (0, loopFill - 1), (int) in)) * gain;
    }

    double sr = 44100; int size = 0, write = 0, filled = 0;
    juce::AudioBuffer<float> history, loop, tape;
    bool looping = false, releasing = false, stopping = false, leaving = false, armed = false;
    double loopTime = 0, loopLen = 1, loopWas = 1; int loopFill = 0; float wetLoop = 0, loopFade = 1;
    double stopTime = 0, stopLag = 0, stopLen = 1; float wetStop = 0;
    double left = 0, whole = 1; int riseSeen = 0;
    float filterNow = 0, buildNow = 0, windNow = 0; unsigned tick = 0;
    Svf low1, low2, high1, high2, wind;
    juce::Random random;
};

//==============================================================================
// Tape: abgenutztes Band. AGE saettigt und nimmt Hoehen, WOBBLE laesst die Tonhoehe eiern, NOISE knistert und rauscht, solange etwas klingt.
class Tape
{
public:
    void prepare (double rate) { sr = rate; line.setSize (2, (int) (rate * 0.02) + 8); reset(); }
    void reset()
    {
        line.clear(); write = 0; wowOn = ageOn = 0; env = 0; pop[0] = pop[1] = 0; for (auto* a : { lp1, lp2, dcX, dcY, hiss }) a[0] = a[1] = 0;
    }
    void process (float* L, float* R, int n, float age, float wow, float noise)
    {
        if (age < 0.001f && wow < 0.001f && noise < 0.001f && wowOn <= 0 && ageOn <= 0) { env = 0; return; }
        const float ramp = 1.0f / (0.03f * (float) sr), glide = 1.0f - std::exp (-1.0f / (0.05f * (float) sr));
        const float gain = 1.0f + 3.5f * age, back = 1.0f / std::pow (gain, 0.75f), bias = 0.15f * age, zero = std::tanh (bias);
        const float lp = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (18000.0f * std::pow (0.2f, age), 0.45f * (float) sr) / (float) sr);
        const float dc = 1.0f - 60.0f / (float) sr, release = std::exp (-1.0f / (0.5f * (float) sr));
        const double tau = juce::MathConstants<double>::twoPi;
        const int size = line.getNumSamples(); float* ch[2] { L, R };
        for (int i = 0; i < n; ++i)
        {
            ageOn = juce::jlimit (0.0f, 1.0f, ageOn + (age >= 0.001f ? ramp : -ramp)); wowOn = juce::jlimit (0.0f, 1.0f, wowOn + (wow >= 0.001f ? ramp : -ramp));
            wowNow += (wow - wowNow) * glide;
            if ((i & 63) == 0) { const float k = 1.0f - std::exp (-64.0f / (0.4f * (float) sr)); wander += (random.nextFloat() * 2.0f - 1.0f - wander) * k; }
            wanderNow += (wander - wanderNow) * glide;
            slow += 0.55 / sr; slow -= std::floor (slow); quick += 6.3 / sr; quick -= std::floor (quick);

            float x[2] { ch[0][i], ch[1][i] };
            for (int c = 0; c < 2; ++c) line.setSample (c, write, x[c]);
            if (wowOn > 0)
            {
                const float depth = wowNow * wowNow;
                for (int c = 0; c < 2; ++c)                   // links und rechts leicht versetzt, das macht den Klang weit
                {
                    const double ms = 1.0 + depth * (4.6 + 3.4 * std::sin (tau * (slow + 0.06 * c)) + 1.0 * wanderNow + 0.12 * std::sin (tau * (quick + 0.1 * c)));
                    const double d = juce::jlimit (2.0, (double) size - 4, ms * 0.001 * sr); const int whole = (int) d; const float f = (float) (d - whole);
                    auto at = [&] (int back2) { return line.getSample (c, (write - back2 + 2 * size) % size); };
                    const float a = at (whole - 1), b = at (whole), e = at (whole + 1), g = at (whole + 2);          // kubisch, damit die Hoehen bleiben
                    const float y = b + 0.5f * f * (e - a + f * (2.0f * a - 5.0f * b + 4.0f * e - g + f * (3.0f * (b - e) + g - a)));
                    x[c] += (y - x[c]) * wowOn;
                }
            }
            write = write + 1 == size ? 0 : write + 1;

            const float loud = juce::jmax (std::abs (x[0]), std::abs (x[1])); env = juce::jmax (loud, env * release);
            if (noise >= 0.001f)
            {
                const float open = juce::jmin (1.0f, env * 6.0f) * noise * (env > 1.0e-4f ? 1.0f : 0.0f);
                if (random.nextFloat() < 14.0f / (float) sr) { const float p = (random.nextFloat() - 0.5f) * 0.22f * random.nextFloat(), pan = random.nextFloat(); pop[0] += p * pan; pop[1] += p * (1.0f - pan); }
                for (int c = 0; c < 2; ++c)
                {
                    const float w = random.nextFloat() * 2.0f - 1.0f; hiss[c] += (w - hiss[c]) * 0.35f;
                    x[c] += (hiss[c] * 0.012f + pop[c]) * open; pop[c] *= 0.72f;
                }
            }
            if (ageOn > 0)
                for (int c = 0; c < 2; ++c)
                {
                    const float y = (std::tanh (gain * x[c] + bias) - zero) * back;
                    lp1[c] += (y - lp1[c]) * lp; lp2[c] += (lp1[c] - lp2[c]) * lp;
                    const float o = lp2[c] - dcX[c] + dc * dcY[c]; dcX[c] = lp2[c]; dcY[c] = o;
                    x[c] += (o - x[c]) * ageOn;
                }
            ch[0][i] = x[0]; ch[1][i] = x[1];
        }
    }

private:
    double sr = 44100, slow = 0, quick = 0; juce::AudioBuffer<float> line; int write = 0;
    float wowOn = 0, ageOn = 0, wowNow = 0, wander = 0, wanderNow = 0, env = 0, pop[2] {}, hiss[2] {}, lp1[2] {}, lp2[2] {}, dcX[2] {}, dcY[2] {};
    juce::Random random;
};
}
