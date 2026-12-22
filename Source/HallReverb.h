#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <vector>

namespace fx
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;

// Concert hall reverb: pre-delay, early reflections, input diffusion and an
// 8-line feedback delay network with frequency dependent decay (Jot).
class ConcertHall
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const auto ms = [this] (float m) { return (int) (m * 0.001 * sr) + 2; };
        inL.init (ms (220)); inR.init (ms (220));
        for (int i = 0; i < 4; ++i) diff[(size_t) i].init (ms (diffMs[i] + 1));
        for (int i = 0; i < 8; ++i) lines[(size_t) i].init (ms (lineMs[i] * 1.35f + 2));
        reset();
    }

    void reset()
    {
        inL.clear(); inR.clear();
        for (auto& d : diff) d.clear();
        for (auto& l : lines) l.clear();
        std::fill (std::begin (damp), std::end (damp), 0.0f);
        erLp[0] = erLp[1] = hp[0] = hp[1] = hpX[0] = hpX[1] = 0.0f;
    }

    void process (float* L, float* R, int n, float size, float mix, bool wetOnly = false)
    {
        const float scale = 0.7f + 0.6f * size;
        const float rt60  = 1.2f + 1.8f * size;
        const float preDelay = (float) ((14.0 + 22.0 * size) * 0.001 * sr);
        const float hfRatio = 0.45f;

        float len[8], g[8], b[8];
        for (int i = 0; i < 8; ++i)
        {
            len[i] = lineMs[i] * scale * 0.001f * (float) sr;
            g[i] = std::pow (10.0f, -3.0f * len[i] / (rt60 * (float) sr));
            b[i] = std::log (10.0f) / 4.0f * std::log10 (g[i]) * (1.0f - 1.0f / (hfRatio * hfRatio));
            b[i] = juce::jlimit (0.0f, 0.95f, b[i]);
        }

        const float wet = mix * 0.9f, dry = wetOnly ? 0.0f : 1.0f - mix * 0.3f;
        const float erGain = 0.55f;
        const float erLpC = std::exp (-twoPi * 6500.0f / (float) sr);
        const float hpC   = std::exp (-twoPi * 90.0f / (float) sr);
        const float modDepth = 0.0012f * (float) sr * 0.5f;

        for (int s = 0; s < n; ++s)
        {
            const float xl = L[s], xr = R[s];
            inL.write (xl); inR.write (xr);

            // early reflections
            float el = 0.0f, er = 0.0f;
            for (int t = 0; t < 10; ++t)
            {
                const float dl = preDelay + erMsL[t] * 0.001f * (float) sr * scale;
                const float dr = preDelay + erMsR[t] * 0.001f * (float) sr * scale;
                el += erG[t] * (inL.read (dl) * 0.8f + inR.read (dl) * 0.2f);
                er += erG[t] * (inR.read (dr) * 0.8f + inL.read (dr) * 0.2f);
            }
            erLp[0] = el + erLpC * (erLp[0] - el);
            erLp[1] = er + erLpC * (erLp[1] - er);

            // diffused mono feed for the tail
            float x = 0.5f * (inL.read (preDelay + 0.012f * (float) sr) + inR.read (preDelay + 0.012f * (float) sr));
            for (int i = 0; i < 4; ++i)
                x = diff[(size_t) i].allpass (x, diffMs[i] * 0.001f * (float) sr, diffG[i]);

            // FDN
            float y[8];
            for (int i = 0; i < 8; ++i)
            {
                float d = len[i];
                if (i < 4)
                    d += modDepth * std::sin (modPhase[i]);
                const float o = lines[(size_t) i].read (d);
                damp[i] = g[i] * (1.0f - b[i]) * o + b[i] * damp[i];
                y[i] = damp[i];
            }
            for (int i = 0; i < 4; ++i)
            {
                modPhase[i] += twoPi * modRate[i] / (float) sr;
                if (modPhase[i] > twoPi) modPhase[i] -= twoPi;
            }

            // tail outputs (before mixing)
            float tl = y[0] - y[1] + y[2] - y[3] + y[4] - y[5] + y[6] - y[7];
            float tr = y[0] + y[1] - y[2] - y[3] + y[4] + y[5] - y[6] - y[7];

            // Hadamard 8x8 (fast Walsh-Hadamard), normalised
            for (int h = 1; h < 8; h <<= 1)
                for (int i = 0; i < 8; i += h << 1)
                    for (int j = i; j < i + h; ++j)
                    {
                        const float a = y[j], c = y[j + h];
                        y[j] = a + c; y[j + h] = a - c;
                    }
            const float hn = 0.35355339f;
            for (int i = 0; i < 8; ++i)
                lines[(size_t) i].write (y[i] * hn + x * ((i & 1) ? -0.35f : 0.35f));

            float wl = (tl * 0.35f + erLp[0] * erGain);
            float wr = (tr * 0.35f + erLp[1] * erGain);

            // high-pass the wet signal (keeps the low end clear)
            const float nl = wl - hpX[0]; hpX[0] = wl; hp[0] = hpC * (hp[0] + nl); wl = hp[0];
            const float nr = wr - hpX[1]; hpX[1] = wr; hp[1] = hpC * (hp[1] + nr); wr = hp[1];

            L[s] = xl * dry + wl * wet;
            R[s] = xr * dry + wr * wet;
        }
    }

private:
    struct Line
    {
        std::vector<float> b; int w = 0;
        void init (int size) { b.assign ((size_t) juce::jmax (4, size), 0.0f); w = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0f); }
        void write (float x) noexcept { b[(size_t) w] = x; if (++w >= (int) b.size()) w = 0; }
        float read (float delay) const noexcept
        {
            const int size = (int) b.size();
            delay = juce::jlimit (1.0f, (float) size - 2.0f, delay);
            float pos = (float) w - delay;
            if (pos < 0.0f) pos += (float) size;
            const int i0 = juce::jmin ((int) pos, size - 1);   // pos can round up to exactly size at the wrap
            const int i1 = (i0 + 1 >= size) ? 0 : i0 + 1;
            const float fr = pos - (float) i0;
            return b[(size_t) i0] + fr * (b[(size_t) i1] - b[(size_t) i0]);
        }
        float allpass (float x, float delay, float g) noexcept
        {
            const float d = read (delay);
            const float v = x + g * d;
            write (v);
            return d - g * v;
        }
    };

    double sr = 48000.0;
    Line inL, inR;
    std::array<Line, 4> diff;
    std::array<Line, 8> lines;
    float damp[8] {};
    float modPhase[4] { 0.0f, 1.3f, 2.6f, 4.1f };
    float erLp[2] {}, hp[2] {}, hpX[2] {};

    static constexpr float diffMs[4] { 4.77f, 3.59f, 12.73f, 9.31f };
    static constexpr float diffG[4]  { 0.70f, 0.70f, 0.62f, 0.62f };
    static constexpr float lineMs[8] { 43.1f, 51.7f, 59.3f, 67.9f, 73.1f, 83.3f, 91.7f, 101.9f };
    static constexpr float modRate[4] { 0.31f, 0.47f, 0.63f, 0.83f };
    static constexpr float erMsL[10] { 7.1f, 11.3f, 17.9f, 23.6f, 31.2f, 37.9f, 46.1f, 55.4f, 63.8f, 74.0f };
    static constexpr float erMsR[10] { 8.3f, 13.1f, 19.4f, 26.2f, 29.7f, 41.3f, 49.9f, 52.6f, 68.4f, 79.1f };
    static constexpr float erG[10]   { 0.85f, -0.72f, 0.66f, -0.58f, 0.50f, -0.43f, 0.37f, -0.31f, 0.26f, -0.21f };
};
}
