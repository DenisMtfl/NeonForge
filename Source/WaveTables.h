#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

// Selbst berechnete Wavetables: 12 Tabellen mit je 16 Einzelwellen, zwischen denen der WAVE-Regler ueberblendet.
// Jede Welle liegt in halben Oktaven bandbegrenzt vor, damit hohe Noten nicht aliasen.
class WaveTables
{
public:
    static constexpr int numTables = 12, frames = 16, size = 2048, maxHarm = 512, mips = 18;

    static const juce::StringArray& names()
    {
        static const juce::StringArray n { "WT Analog", "WT Vocal", "WT Sync", "WT Digital FM", "WT Harmonics", "WT Metal", "WT Folder", "WT Glass",
                                             "WT Organ", "WT Rave", "WT Reso", "WT Grit" };
        return n;
    }
    static const WaveTables& get() { static const WaveTables w; return w; }

    static int mipFor (float inc) noexcept          // hoechstens 512 / 2^(m/2) Obertoene unter Nyquist
    {
        const float r = 2.0f * inc * (float) maxHarm;
        return r <= 1.0f ? 0 : juce::jmin (mips - 1, (int) std::ceil (2.0f * std::log2 (r)));
    }

    float read (int table, int mip, float pos, float phase) const noexcept
    {
        const float f = juce::jlimit (0.0f, 1.0f, pos) * (float) (frames - 1);
        const int f0 = juce::jmin ((int) f, frames - 2);
        const float x = phase * (float) size; const int i = juce::jlimit (0, size - 1, (int) x);
        const float fx = x - (float) i, ff = f - (float) f0;
        const float* a = wave (table, mip, f0); const float* b = a + size + 1;
        const float u = a[i] + fx * (a[i + 1] - a[i]), v = b[i] + fx * (b[i + 1] - b[i]);
        return u + ff * (v - u);
    }

    float single (int table, int mip, int frame, float phase) const noexcept      // eine Welle ohne Ueberblenden
    {
        const float x = phase * (float) size; const int i = juce::jlimit (0, size - 1, (int) x);
        const float* a = wave (table, mip, frame);
        return a[i] + (x - (float) i) * (a[i + 1] - a[i]);
    }

private:
    const float* wave (int t, int m, int f) const noexcept { return data.data() + (size_t) (((t * mips + m) * frames + f) * (size + 1)); }

    WaveTables() : data ((size_t) (numTables * mips * frames * (size + 1)))
    {
        using C = std::complex<float>;
        juce::dsp::FFT fft (11);
        std::vector<C> spec ((size_t) size), buf ((size_t) size), out ((size_t) size);
        juce::Random rnd (4711);
        std::array<float, 65> rough {}; for (auto& r : rough) r = rnd.nextFloat();

        for (int t = 0; t < numTables; ++t)
            for (int f = 0; f < frames; ++f)
            {
                const float x = (float) f / (float) (frames - 1);
                std::fill (spec.begin(), spec.end(), C());
                auto harm = [&] (int n, float amp) { spec[(size_t) n] = C (0.0f, -amp); };      // Sinusphase
                auto time = [&] (auto fn)
                {
                    for (int i = 0; i < size; ++i) buf[(size_t) i] = C (fn ((float) i / (float) size), 0.0f);
                    fft.perform (buf.data(), spec.data(), false);
                };
                const float tau = juce::MathConstants<float>::twoPi;

                switch (t)
                {
                    case 0:     // Sinus -> Dreieck -> Saegezahn -> Rechteck
                        for (int n = 1; n <= maxHarm; ++n)
                        {
                            const float N = (float) n, odd = (n & 1) ? 1.0f : 0.0f;
                            const float w[4] { n == 1 ? 1.0f : 0.0f, odd * ((n % 4 == 1) ? 0.81f : -0.81f) / (N * N), 0.64f / N, odd * 1.0f / N };
                            const float s = x * 3.0f; const int k = juce::jmin (2, (int) s);
                            harm (n, w[k] + (s - (float) k) * (w[k + 1] - w[k]));
                        }
                        break;
                    case 1:     // Vokale A E I O U auf Grundton 130 Hz bezogen
                    {
                        static constexpr float F[5][3] { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
                        const float s = x * 4.0f; const int k = juce::jmin (3, (int) s); const float fr = s - (float) k;
                        for (int n = 1; n <= maxHarm; ++n)
                        {
                            const float hz = 130.0f * (float) n; float a = 0.05f;
                            for (int q = 0; q < 3; ++q)
                            {
                                const float c = F[k][q] + fr * (F[k + 1][q] - F[k][q]), bw = 70.0f + 0.07f * c, d = (hz - c) / bw;
                                a += (q == 0 ? 1.0f : q == 1 ? 0.7f : 0.4f) / (1.0f + d * d);
                            }
                            harm (n, (n == 1 ? 0.5f : 0.0f) + a / std::sqrt ((float) n));
                        }
                        break;
                    }
                    case 2:     // hart synchronisierter Saegezahn, Verhaeltnis 1..6
                        time ([&] (float p) { const float q = p * (1.0f + 5.0f * x); return 1.0f - 2.0f * (q - std::floor (q)); });
                        break;
                    case 3:     // Zwei-Operator-FM mit steigendem Index
                        time ([&] (float p) { return std::sin (tau * p + 5.5f * x * std::sin (tau * 2.0f * p) + 1.6f * x * x * std::sin (tau * 7.0f * p)); });
                        break;
                    case 4:     // wandernder Oberton ueber dem Grundton
                        for (int n = 1; n <= 64; ++n)
                        {
                            const float c = 1.0f + 23.0f * x * x, d = ((float) n - c) / (0.7f + 0.08f * c);
                            harm (n, (n == 1 ? 0.55f : 0.0f) + 0.12f / (float) (n * n) + 0.8f * std::exp (-d * d));
                        }
                        break;
                    case 5:     // raues, wechselndes Spektrum
                        for (int n = 1; n <= 200; ++n)
                        {
                            const float r = 0.5f + 0.5f * std::sin (tau * (rough[(size_t) (n % 65)] + x * (1.0f + 2.0f * rough[(size_t) ((n * 7) % 65)])));
                            harm (n, (n == 1 ? 0.8f : r * r * 1.4f) / std::pow ((float) n, 1.15f - 0.55f * x));
                        }
                        break;
                    case 6:     // Wavefolder
                        time ([&] (float p) { return std::sin ((1.0f + 8.0f * x) * std::sin (tau * p) + 0.5f * x); });
                        break;
                    case 8:     // Zugriegel-Orgel: von der reinen Sub-Orgel bis zum vollen Register
                    {
                        static constexpr float D[4][7] { { 1, .55f, 0, 0, 0, 0, 0 }, { 1, .8f, .75f, 0, 0, 0, 0 }, { .9f, .7f, .8f, .55f, .15f, .3f, 0 }, { .8f, .8f, .8f, .75f, .5f, .6f, .6f } };
                        static constexpr int H[] { 1, 2, 3, 4, 5, 6, 8 };
                        const float s = x * 3.0f; const int k = juce::jmin (2, (int) s);
                        for (int q = 0; q < 7; ++q) harm (H[q], D[k][q] + (s - (float) k) * (D[k + 1][q] - D[k][q]));
                        break;
                    }
                    case 9:     // Rave: Saegezahn mit wandernder Kammfilter-Kerbe
                        for (int n = 1; n <= maxHarm; ++n)
                            harm (n, (0.25f + std::abs (std::cos (tau * 0.5f * (float) n * (0.04f + 0.42f * x)))) / std::pow ((float) n, 0.85f));
                        break;
                    case 10:    // Reso: Saegezahn mit scharfer, aufsteigender Resonanz
                        for (int n = 1; n <= maxHarm; ++n)
                        {
                            const float c = 1.5f * std::pow (28.0f, x), d = ((float) n - c) / (0.6f + 0.10f * c);
                            harm (n, (1.0f / (float) n) / (1.0f + std::pow ((float) n / (c * 1.4f), 4.0f)) + 1.1f / std::sqrt (c) * std::exp (-d * d));
                        }
                        break;
                    case 11:    // Grit: Sinus mit immer groeberen Stufen
                        time ([&] (float p) { const float q = 24.0f * std::pow (1.0f / 16.0f, x); return std::round (std::sin (tau * p) * q + 0.35f * x * std::sin (tau * 3.0f * p) * q) / q; });
                        break;
                    default:    // Glas: wenige hohe, weit gestreute Obertoene
                    {
                        static constexpr int H[] { 1, 3, 6, 10, 15, 21, 28 };
                        for (int k = 0; k < 7; ++k)
                            harm (H[k], k == 0 ? 1.0f - 0.35f * x : 0.75f * std::pow (juce::jmin (1.0f, 0.12f + x * 1.1f), 0.6f * (float) k) * (0.6f + 0.4f * std::cos (tau * x * (float) k * 0.5f)));
                    }
                }

                // gleiche Lautheit aller Wellen: Effektivwert 0.5
                double e = 0; for (int n = 1; n <= maxHarm; ++n) e += std::norm (spec[(size_t) n]);
                const float g = 0.5f / (float) std::sqrt (0.5 * e + 1e-20);

                for (int m = 0; m < mips; ++m)
                {
                    const int top = juce::jmax (1, (int) std::floor ((float) maxHarm / std::pow (2.0f, 0.5f * (float) m)));
                    std::fill (buf.begin(), buf.end(), C());
                    for (int n = 1; n <= top; ++n)
                    {
                        buf[(size_t) n] = spec[(size_t) n] * (0.5f * g * (float) size);         // perform(inverse) teilt durch size
                        buf[(size_t) (size - n)] = std::conj (buf[(size_t) n]);
                    }
                    fft.perform (buf.data(), out.data(), true);
                    auto* w = const_cast<float*> (wave (t, m, f));
                    for (int i = 0; i < size; ++i) w[i] = out[(size_t) i].real();
                    w[size] = w[0];
                }
            }
    }

    std::vector<float> data;
};
