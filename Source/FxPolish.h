#pragma once

#include "HallReverb.h"

// Stimmenfilter, Plattenhall, Stereo-Chorus und Limiter.
namespace fx
{
// Ladder-Filter mit der Klangcharakteristik von juce::dsp::LadderFilter, aber ohne dessen 50-ms-Glaettung:
// Die verschliff jede Filter-Huellkurve. Hier laufen Cutoff und Resonanz linear ueber genau einen Regelblock.
class Ladder
{
public:
    void setSampleRate (float newRate) noexcept { sr = newRate; reset(); }
    void reset() noexcept { for (auto& c : s) for (auto& v : c) v = 0.0f; for (int c = 0; c < 2; ++c) uPrev[c] = fPrev[c] = 0.0; snap = true; }

    void setMode (int m) noexcept        // LP24, LP12, HP24, HP12, BP24, BP12
    {
        if (m == mode) return;
        static constexpr float taps[6][5] { { 0, 0, 0, 0, 1 }, { 0, 0, 1, 0, 0 }, { 1, -4, 6, -4, 1 }, { 1, -2, 1, 0, 0 }, { 0, 0, 1, -2, 1 }, { 0, 1, -1, 0, 0 } };
        mode = juce::jlimit (0, 5, m);
        for (int i = 0; i < 5; ++i) A[i] = taps[mode][i] * 1.2f;
        comp = mode == 2 || mode == 3 ? 0.0f : 0.5f;
        reset();
    }
    void setDrive (float d) noexcept
    {
        auto g = [] (float x) { return std::pow (x, -2.642f) * 0.6103f + 0.3903f; };
        drive = d; gain = g (d); drive2 = d * 0.04f + 0.96f; gain2 = g (drive2);
    }
    void process (float* L, float* R, int n, float cutoffHz, float resonance) noexcept
    {
        const float aT = std::exp (-twoPi * cutoffHz / sr), rT = 0.1f + 0.9f * resonance;
        if (snap) { a1 = aT; res = rT; snap = false; }
        const float da = (aT - a1) / (float) n, dr = (rT - res) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            a1 += da; res += dr;
            const float g = 1.0f - a1, b0 = g * 0.76923076923f, b1 = g * 0.23076923076f;
            L[i] = tick (0, L[i], b0, b1);
            R[i] = tick (1, R[i], b0, b1);
        }
    }

private:
    static float sat (float x) noexcept { return juce::dsp::FastMathApproximations::tanh (juce::jlimit (-4.9f, 4.9f, x)); }
    static double logCosh (double x) noexcept { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531; }
    float tick (int ch, float x, float b0, float b1) noexcept
    {
        float* z = s[ch];
        float dx;
        if (drive < 1.05f) dx = gain * sat (drive * x);
        else                              // Saettigung ueber die Stammfunktion: kein Aliasing auch bei vollem Drive
        {
            const double u = drive * x, F = logCosh (u), du = u - uPrev[ch];
            dx = gain * (std::abs (du) > 1.0e-4 ? (float) ((F - fPrev[ch]) / du) : std::tanh ((float) (0.5 * (u + uPrev[ch]))));
            uPrev[ch] = u; fPrev[ch] = F;
        }
        const float a = dx - 4.0f * res * (gain2 * sat (drive2 * z[4]) - dx * comp);
        const float b = b1 * z[0] + a1 * z[1] + b0 * a;
        const float c = b1 * z[1] + a1 * z[2] + b0 * b;
        const float d = b1 * z[2] + a1 * z[3] + b0 * c;
        const float e = b1 * z[3] + a1 * z[4] + b0 * d;
        z[0] = a; z[1] = b; z[2] = c; z[3] = d; z[4] = e;
        return a * A[0] + b * A[1] + c * A[2] + d * A[3] + e * A[4];
    }

    double uPrev[2] {}, fPrev[2] {};
    float s[2][5] {}, A[5] { 0, 0, 0, 0, 1.2f };
    float sr = 44100, a1 = 0, res = 0.1f, comp = 0.5f, drive = 1, gain = 1, drive2 = 1, gain2 = 1;
    int mode = 0;
    bool snap = true;
};

struct DelayLine
{
    std::vector<float> b; int w = 0;
    void init (int size) { b.assign ((size_t) juce::jmax (8, size), 0.0f); w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    void write (float x) noexcept { b[(size_t) w] = x; if (++w >= (int) b.size()) w = 0; }
    float at (int d) const noexcept { int i = w - d; if (i < 0) i += (int) b.size(); return b[(size_t) i]; }
    float cubic (float d) const noexcept
    {
        d = juce::jlimit (2.0f, (float) b.size() - 3.0f, d);
        const int i = (int) d; const float f = d - (float) i;
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
};

// Plattenhall nach dem veroeffentlichten Aufbau von Jon Dattorro (1997): dichte Fahne, leicht moduliert.
class Plate
{
public:
    void prepare (double sampleRate)
    {
        sr = (float) sampleRate; k = sr / 29761.0f;
        pre.init ((int) (0.05f * sr) + 8);
        for (int i = 0; i < 4; ++i) in[i].init (len (inLen[i]) + 8);
        for (int i = 0; i < 8; ++i) t[i].init (len (tankLen[i]) + 64);
        reset();
    }
    void reset()
    {
        pre.clear(); for (auto& d : in) d.clear(); for (auto& d : t) d.clear();
        lpIn = lp[0] = lp[1] = back[0] = back[1] = 0; for (auto& h : hp) h = 0;
    }
    void process (float* L, float* R, int n, float size, float damping, float mix)
    {
        const float rt = 0.9f * std::pow (6.0f, size);
        const float decay = std::pow (10.0f, -3.0f * 0.181f / rt);
        const float dK = 1.0f - std::exp (-twoPi * 14000.0f * std::pow (0.12f, damping) / sr);
        const float inK = 1.0f - std::exp (-twoPi * 11000.0f / sr), hpK = 1.0f - std::exp (-twoPi * 110.0f / sr);
        const float wet = mix * wetGain, dry = 2.0f * (1.0f - mix * 0.35f);      // juce::Reverb verdoppelt das Direktsignal; so bleiben alte Projekte gleich laut
        const int preD = (int) ((0.006f + 0.018f * size) * sr);

        for (int i = 0; i < n; ++i)
        {
            pre.write ((L[i] + R[i]) * 0.5f);
            lpIn += (pre.at (preD) - lpIn) * inK;
            float x = lpIn;
            for (int a = 0; a < 4; ++a) x = allpass (in[a], (float) len (inLen[a]), a < 2 ? 0.75f : 0.625f, x);

            phase += 0.8f / sr; if (phase >= 1.0f) phase -= 1.0f;
            const float mod[2] { std::sin (twoPi * phase) * 10.0f * k, std::cos (twoPi * phase) * 10.0f * k };
            const float feed[2] { x + decay * back[1], x + decay * back[0] };
            for (int h = 0; h < 2; ++h)
            {
                auto* d = t + 4 * h; const int* l = tankLen + 4 * h;
                d[1].write (allpass (d[0], (float) len (l[0]) + mod[h], -0.7f, feed[h]));
                lp[h] += (d[1].at (len (l[1])) - lp[h]) * dK;
                d[3].write (allpass (d[2], (float) len (l[2]), 0.5f, lp[h] * decay));
                back[h] = d[3].at (len (l[3]));
            }
            auto tap = [this] (int line, int pos) { return t[line].at (len (pos)); };
            float wl = tap (5, 266) + tap (5, 2974) - tap (6, 1913) + tap (7, 1996) - tap (1, 1990) - tap (2, 187) - tap (3, 1066);
            float wr = tap (1, 353) + tap (1, 3627) - tap (2, 1228) + tap (3, 2673) - tap (5, 2111) - tap (6, 335) - tap (7, 121);
            hp[0] += (wl - hp[0]) * hpK; hp[1] += (wr - hp[1]) * hpK;      // Tiefen bleiben trocken und klar
            L[i] = L[i] * dry + (wl - hp[0]) * wet;
            R[i] = R[i] * dry + (wr - hp[1]) * wet;
        }
    }
    static constexpr float wetGain = 0.85f;

private:
    int len (int n) const noexcept { return juce::jmax (1, (int) ((float) n * k)); }
    static float allpass (DelayLine& d, float delay, float g, float x) noexcept
    {
        const float z = d.cubic (delay), v = x - g * z;
        d.write (v);
        return z + g * v;
    }
    static constexpr int inLen[4] { 142, 107, 379, 277 };
    static constexpr int tankLen[8] { 672, 4453, 1800, 3720, 908, 4217, 2656, 3163 };
    float sr = 48000, k = 1, lpIn = 0, lp[2] {}, back[2] {}, hp[2] {}, phase = 0;
    DelayLine pre, in[4], t[8];
};

// Chorus mit je zwei Stimmen links und rechts, um ein Viertel versetzt: macht breit statt nur zu schweben.
class WideChorus
{
public:
    void prepare (double sampleRate) { sr = (float) sampleRate; for (auto& l : line) l.init ((int) (0.04f * sr)); hp[0] = hp[1] = 0; }
    void reset() { for (auto& l : line) l.clear(); hp[0] = hp[1] = 0; }
    void process (float* L, float* R, int n, float rate, float depth, float amount)
    {
        const float centre[2] { 0.0085f * sr, 0.0127f * sr }, dev = juce::jmin (0.006f, depth * 0.0075f / (0.4f + rate)) * sr;
        const float m = amount * 0.5f, hpK = 1.0f - std::exp (-twoPi * 130.0f / sr);
        float* ch[2] { L, R };
        for (int i = 0; i < n; ++i)
        {
            phase += rate / sr; if (phase >= 1.0f) phase -= 1.0f;
            const float a = std::sin (twoPi * phase) * dev, b = std::cos (twoPi * phase) * dev;
            const float mod[2][2] { { a, -b }, { b, -a } };
            for (int c = 0; c < 2; ++c)
            {
                const float x = ch[c][i]; line[c].write (x);
                const float w = 0.72f * (line[c].cubic (centre[0] + mod[c][0]) + line[c].cubic (centre[1] + mod[c][1]));
                hp[c] += (w - hp[c]) * hpK;
                ch[c][i] = x * (1.0f - 0.75f * m) + (w - hp[c]) * m;
            }
        }
    }
private:
    float sr = 48000, phase = 0, hp[2] {};
    DelayLine line[2];
};

// Vorausschauender Limiter: unter der Schwelle bleibt das Signal unveraendert, darueber regelt er ohne Verzerrung ab.
class Limiter
{
public:
    void prepare (double sampleRate)
    {
        N = juce::jmax (8, (int) (0.0015 * sampleRate)); rel = 1.0f - std::exp (-1.0f / (0.09f * (float) sampleRate));
        for (auto& d : dly) d.assign ((size_t) N, 0.0f);
        box.assign ((size_t) N, 1.0f); held.assign ((size_t) N, 1.0f); sum = N; pos = 0; env = 1.0f;
    }
    int latency() const noexcept { return N; }
    void process (float* L, float* R, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float pk = juce::jmax (std::abs (L[i]), std::abs (R[i]));
            held[(size_t) pos] = pk > ceiling ? ceiling / pk : 1.0f;
            float want = 1.0f;
            if (pk > ceiling) hot = N + 1;
            if (hot > 0) { --hot; for (float h : held) want = juce::jmin (want, h); }
            env = want < env ? want : env + (want - env) * rel;
            sum += env - box[(size_t) pos]; box[(size_t) pos] = env;
            const float g = (float) (sum / N);
            float* ch[2] { L, R };
            const int next = pos + 1 >= N ? 0 : pos + 1;
            for (int c = 0; c < 2; ++c)
            {
                dly[c][(size_t) pos] = ch[c][i];
                ch[c][i] = juce::jlimit (-1.0f, 1.0f, dly[c][(size_t) next] * g);
            }
            pos = next;
        }
    }
private:
    static constexpr float ceiling = 0.93f;
    std::vector<float> dly[2], box, held;
    double sum = 0; int N = 64, pos = 0, hot = 0; float env = 1, rel = 0.001f;
};
}
