#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>

// Synthetisches Klavier: Summe leicht gestreckter Obertoene, jeder mit eigenem Ausklingen, zwei leicht verstimmte Saiten und Hammergeraeusch.
// Der WAVE-Regler ist die Haerte des Hammers. Keine Aufnahmen.
class PianoTone
{
public:
    struct Colour { float hammer = 0, ring = 0, body = 0, metal = 0; };       // Seite SOUND, 0 = wie immer
    void strike (const Colour& col, float note, float vel, float hard, float detune, float spread, float rate, juce::Random& rnd)
    {
        sr = rate; const float f0 = 440.0f * std::exp2 ((note - 69.0f) / 12.0f); basis = note; bend = 0;
        const float B = (std::exp (.0926f * note - 13.64f) + .3f * std::exp (-.0847f * note - 3.73f)) * (1.0f + 45.0f * col.metal * col.metal);
        const float h = juce::jlimit (0.0f, 1.0f, .15f + .6f * hard + .45f * (vel - .5f));
        const float fc = 650.0f * std::exp2 (3.6f * h) * std::exp2 ((note - 60.0f) / 40.0f);      // harter Hammer regt hohe Obertoene an
        const float slow = std::exp2 (2.0f * col.ring) * 5.5f * std::exp2 (-(note - 45.0f) / 15.0f);                             // tiefe Saiten klingen lange
        const float cents = .5f + 14.0f * detune * detune;
        count = 0; float energy = 0;
        for (int n = 1; n <= 64; ++n)
        {
            const float N = (float) n, f = f0 * N * std::sqrt ((1.0f + B * N * N) / (1.0f + B));
            if (f > juce::jmin (15500.0f, .45f * rate)) break;
            const float point = std::sin (3.14159265f * N * .118f), low = f * f / (f * f + 55.0f * 55.0f);
            float a = (point + (point < 0 ? -.12f : .12f)) * std::exp (-f / fc) * low / std::pow (N, .55f);
            if (col.body != 0) a *= std::pow (N, -.75f * col.body);
            a *= 1.0f + .25f * std::sin (N * 2.39f + note * 1.7f);                                 // jede Taste etwas anders
            const float tau = 1.0f / (1.0f / slow + std::exp2 (-1.2f * col.ring) * .32f * std::pow (f / 1000.0f, 1.25f) + .15f);
            const float side = spread * .55f * std::sin (N * 1.9f + note * .31f);
            for (int s = 0; s < (n <= 32 ? 2 : 1); ++s)
            {
                const int i = count++;
                hz[i] = f * std::exp2 ((s == 0 ? -.3f : .7f) * cents * (1.0f + .3f * std::sin (N * 3.7f)) / 1200.0f);
                keep[i] = std::exp (-1.0f / ((s == 0 ? .55f : 1.9f) * tau * rate));
                const float amp = a * (n <= 32 ? (s == 0 ? .72f : .42f) : .9f), pan = juce::jlimit (-1.0f, 1.0f, side + (s == 0 ? -.3f : .3f) * spread);
                re[i] = amp; im[i] = 0; gl[i] = std::sqrt (1.0f - pan); gr[i] = std::sqrt (1.0f + pan);
                energy += amp * amp * .5f;
            }
        }
        while (count % 4) { re[count] = im[count] = hz[count] = gl[count] = gr[count] = 0; keep[count] = 0; ++count; }
        const float norm = .5f / std::sqrt (energy + 1e-9f); for (int i = 0; i < count; ++i) re[i] *= norm;
        full = count; tune (0);
        knock = (.30f + .5f * h) * (col.hammer > 0 ? 1.0f + 5.0f * col.hammer : 1.0f + col.hammer); kKnock = std::exp (-1.0f / (.007f * rate)); lpK = 1.0f - std::exp (-6.2832f * (500.0f + 3200.0f * h) / rate); lp = lp2 = 0;
        rise = 0; riseStep = 1.0f / (juce::jmap (h, .0022f, .0005f) * rate); seed = rnd.nextInt();
    }

    void render (float* L, float* R, int n, float semis)
    {
        if (count == 0) { std::fill_n (L, n, 0.0f); std::fill_n (R, n, 0.0f); return; }
        if (std::abs (semis - bend) > .004f) tune (semis);
        for (int i = 0; i < n; ++i)
        {
            float l[4] {}, r[4] {};
            for (int k = 0; k < count; k += 4)
                for (int j = 0; j < 4; ++j)
                {
                    const int q = k + j; const float x = re[q] * c[q] - im[q] * s[q], y = re[q] * s[q] + im[q] * c[q];
                    re[q] = x; im[q] = y; l[j] += y * gl[q]; r[j] += y * gr[q];
                }
            seed = (int) ((unsigned) seed * 1664525u + 1013904223u);
            const float w = (float) seed * 4.6566e-10f * knock; knock *= kKnock; lp += (w - lp) * lpK; lp2 += (lp - lp2) * lpK;
            rise = juce::jmin (1.0f, rise + riseStep);
            L[i] = (l[0] + l[1] + l[2] + l[3] + lp2) * rise; R[i] = (r[0] + r[1] + r[2] + r[3] + lp2) * rise;
        }
        // verklungene hohe Obertoene weglassen
        auto quiet = [this] (int k) { float e = 0; for (int j = 0; j < 4; ++j) e += re[k + j] * re[k + j] + im[k + j] * im[k + j]; return e < 1.0e-11f; };
        while (count > 0 && quiet (count - 4)) count -= 4;
    }

private:
    void tune (float semis)
    {
        bend = semis; const float ratio = std::exp2 (semis / 12.0f);
        for (int i = 0; i < count; ++i) { const float w = 6.2831853f * hz[i] * ratio / sr; const float k = hz[i] * ratio > .48f * sr ? 0.0f : keep[i]; c[i] = std::cos (w) * k; s[i] = std::sin (w) * k; }
    }
    static constexpr int maxP = 100;
    alignas (16) float re[maxP] {}, im[maxP] {}, c[maxP] {}, s[maxP] {}, gl[maxP] {}, gr[maxP] {}, hz[maxP] {}, keep[maxP] {};
    int count = 0, full = 0, seed = 1; float sr = 96000, bend = 0, basis = 60, knock = 0, kKnock = 0, lp = 0, lp2 = 0, lpK = 0, rise = 0, riseStep = 0;
};
