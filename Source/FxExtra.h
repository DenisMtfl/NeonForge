#pragma once

#include <juce_dsp/juce_dsp.h>

// Zusaetzliche Effekte: Bitcrusher, Phaser, 3-Band-EQ, Kompressor, Stereobreite.
class FxExtra
{
public:
    struct Settings { float crush = 0, phaser = 0, phaserRate = 0.5f, low = 0, mid = 0, high = 0, comp = 0, width = 1; };

    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sr = spec.sampleRate; maxBlock = juce::jmax ((size_t) 1, (size_t) spec.maximumBlockSize);
        phaser.prepare (spec);
        phaser.setCentreFrequency (900.0f); phaser.setFeedback (0.45f); phaser.setDepth (0.7f);
        for (auto& b : eq) for (auto& f : b) { f.reset(); }
        lastLow = lastMid = lastHigh = 1000.0f;
        env = 0; hold[0] = hold[1] = 0; count = 0;
    }

    // vor Delay und Hall
    void processInserts (juce::AudioBuffer<float>& buf, const Settings& s)
    {
        const int n = buf.getNumSamples();
        float* ch[2] { buf.getWritePointer (0), buf.getWritePointer (1) };

        if (s.crush > 0.001f)
        {
            const float levels = std::pow (2.0f, 14.0f - 11.0f * s.crush);
            const float every  = 1.0f + s.crush * s.crush * 24.0f * (float) (sr / 48000.0);
            for (int i = 0; i < n; ++i)
            {
                count += 1.0f;
                const bool take = count >= every;
                if (take) count -= every;
                for (int c = 0; c < 2; ++c)
                {
                    if (take) hold[c] = std::round (ch[c][i] * levels) / levels;
                    ch[c][i] = hold[c];
                }
            }
        }

        if (s.phaser > 0.001f)
        {
            phaser.setRate (s.phaserRate);
            phaser.setMix (s.phaser * 0.6f);
            juce::dsp::AudioBlock<float> block (buf);
            for (size_t at = 0; at < block.getNumSamples(); at += maxBlock)      // liefert der Host mehr als angekuendigt, schriebe der Phaser ueber seinen Puffer hinaus
            {
                auto part = block.getSubBlock (at, juce::jmin (maxBlock, block.getNumSamples() - at));
                phaser.process (juce::dsp::ProcessContextReplacing<float> (part));
            }
        }

        if (std::abs (s.low) + std::abs (s.mid) + std::abs (s.high) > 0.05f)
        {
            using C = juce::dsp::IIR::ArrayCoefficients<float>;
            auto g = [] (float dB) { return juce::Decibels::decibelsToGain (dB); };
            if (std::abs (s.low - lastLow) > 1.0e-4f)  { set (0, C::makeLowShelf  (sr, 160.0f, 0.7f, g (s.low)));   lastLow  = s.low; }
            if (std::abs (s.mid - lastMid) > 1.0e-4f)  { set (1, C::makePeakFilter (sr, 1100.0f, 0.7f, g (s.mid))); lastMid  = s.mid; }
            if (std::abs (s.high - lastHigh) > 1.0e-4f) { set (2, C::makeHighShelf (sr, 5500.0f, 0.7f, g (s.high))); lastHigh = s.high; }
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                    ch[c][i] = eq[2][c] (eq[1][c] (eq[0][c] (ch[c][i])));
        }
    }

    // am Ende der Kette
    void processOutput (juce::AudioBuffer<float>& buf, const Settings& s)
    {
        const int n = buf.getNumSamples();
        auto* L = buf.getWritePointer (0); auto* R = buf.getWritePointer (1);

        if (s.comp > 0.001f)
        {
            const float thr = -6.0f - 24.0f * s.comp, slope = 0.75f, make = juce::Decibels::decibelsToGain (s.comp * 9.0f);
            const float at = 1.0f - std::exp (-1.0f / (0.006f * (float) sr)), re = 1.0f - std::exp (-1.0f / (0.14f * (float) sr));
            for (int i = 0; i < n; ++i)
            {
                const float x = juce::jmax (std::abs (L[i]), std::abs (R[i]));
                env += (x - env) * (x > env ? at : re);
                const float over = juce::Decibels::gainToDecibels (env, -80.0f) - thr;
                const float g = make * (over > 0 ? juce::Decibels::decibelsToGain (-over * slope) : 1.0f);
                L[i] *= g; R[i] *= g;
            }
        }

        if (std::abs (s.width - 1.0f) > 0.001f)
            for (int i = 0; i < n; ++i)
            {
                const float m = (L[i] + R[i]) * 0.5f, d = (L[i] - R[i]) * 0.5f * s.width;
                L[i] = m + d; R[i] = m - d;
            }
    }

private:
    struct Bq
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void reset() { z1 = z2 = 0; }
        float operator() (float x) noexcept { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };
    void set (int band, const std::array<float, 6>& c)
    {
        for (auto& f : eq[band]) { f.b0 = c[0] / c[3]; f.b1 = c[1] / c[3]; f.b2 = c[2] / c[3]; f.a1 = c[4] / c[3]; f.a2 = c[5] / c[3]; }
    }

    double sr = 44100; size_t maxBlock = 512;
    juce::dsp::Phaser<float> phaser;
    Bq eq[3][2];
    float lastLow = 1000, lastMid = 1000, lastHigh = 1000, env = 0, hold[2] {}, count = 0;
};
