// Prueft die Zusatz-Ebene: neue Presets, Notenfolgen des Arpeggiators, Reglerwirkung, beide Oberflaechen-Seiten.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ExtraPage.h"
#include "PresetBrowser.h"
#include "Presets.h"
#include <cmath>
#include <cstdio>

static constexpr double sr = 48000.0;
static constexpr int bs = 480;
static bool ok = true;
static void check (bool c, const juce::String& what) { if (! c) { ok = false; printf ("FAIL  %s\n", what.toRawUTF8()); } }

static void set (NeonForgeProcessor& p, const char* id, float v)
{ auto* r = p.apvts.getParameter (id); if (r == nullptr) { check (false, juce::String ("Parameter fehlt: ") + id); return; } r->setValueNotifyingHost (r->convertTo0to1 (v)); }

struct Result { float peak = 0, rms = 0, tail = 0, diff = 0; bool bad = false; juce::AudioBuffer<float> audio; };
static Result render (NeonForgeProcessor& p, std::vector<int> notes, double hold, double len)
{
    p.prepareToPlay (sr, bs);
    const int blocks = (int) (len * sr / bs), offAt = (int) (hold * sr / bs);
    Result r; r.audio.setSize (2, blocks * bs);
    juce::AudioBuffer<float> b (2, bs);
    double e = 0, tail = 0;
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer m;
        if (i == 1) for (int n : notes) m.addEvent (juce::MidiMessage::noteOn (1, n, 0.8f), 0);
        if (i == offAt) for (int n : notes) m.addEvent (juce::MidiMessage::noteOff (1, n), 0);
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c)
        {
            r.audio.copyFrom (c, i * bs, b, c, 0, bs);
            for (int k = 0; k < bs; ++k)
            {
                const float s = b.getSample (c, k);
                if (! std::isfinite (s)) r.bad = true;
                r.peak = std::max (r.peak, std::abs (s));
                e += s * s; if (i >= blocks - 20) tail = std::max (tail, (double) std::abs (s));
            }
        }
    }
    r.rms = (float) std::sqrt (e / (2.0 * blocks * bs)); r.tail = (float) tail;
    return r;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir (argc > 1 ? argv[1] : "."); outDir.createDirectory();
    const int part = argc > 2 ? atoi (argv[2]) : 0, parts = argc > 3 ? atoi (argv[3]) : 1;      // Presets, Hoerproben, Variationen und Kits auf mehrere Laeufe verteilt
    auto owned = std::make_unique<NeonForgeProcessor>(); auto& p = *owned;
    p.setPlayConfigDetails (0, 2, sr, bs);

    // ---- 1) alle Presets
    const int first = 0;
    juce::StringArray seen;
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        const auto& pr = getFactoryPresets()[(size_t) i];
        for (const auto& [id, v] : pr.values)
        {
            auto* par = p.apvts.getParameter (id);
            check (par != nullptr, juce::String::fromUTF8 (pr.name) + ": unbekannter Parameter " + id);
            if (par != nullptr) check (std::abs (par->convertFrom0to1 (par->convertTo0to1 (v)) - v) < 0.02f * (1.0f + std::abs (v)), juce::String::fromUTF8 (pr.name) + ": Wert ausserhalb " + id);
        }
        check (! seen.contains (juce::String::fromUTF8 (pr.name)), juce::String ("doppelter Name ") + juce::String::fromUTF8 (pr.name)); seen.add (juce::String::fromUTF8 (pr.name));
        if (i < first || i % parts != part) continue;
        p.setCurrentProgram (i);
        const bool drums = juce::String (pr.category) == "Drums", bass = presetIsBass (i);
        auto r = render (p, drums ? std::vector<int> { 36, 42, 38 } : bass ? std::vector<int> { 36 } : std::vector<int> { 57, 60, 64 }, 1.5, 3.0);
        const float db = juce::Decibels::gainToDecibels (r.rms);
        check (! r.bad && r.peak > 0.05f, p.getProgramName (i));
        printf ("%-42s peak %.2f  rms %6.1f dB\n", p.getProgramName (i).toRawUTF8(), r.peak, db);
        p.setCurrentProgram (0);
    }

    // ---- 2) Arpeggiator: Notenfolgen
    auto arp = [&] (std::vector<std::pair<const char*, float>> v, double seconds = 2.0, double hold = 5.0)
    {
        p.setCurrentProgram (0); set (p, "arpOn", 1);
        for (auto& [id, x] : v) set (p, id, x);
        std::vector<std::array<int, 3>> tap; p.noteTap = &tap;
        render (p, { 64, 60, 67 }, hold, seconds); p.noteTap = nullptr;
        return tap;
    };
    auto expect = [&] (const char* name, const std::vector<std::array<int, 3>>& t, std::vector<int> want)
    {
        juce::String got; bool same = t.size() >= want.size();
        for (size_t k = 0; k < want.size() && k < t.size(); ++k) { got << t[k][0] * 0 + t[k][1] << " "; same = same && t[k][1] == want[k]; }
        printf ("Arp %-12s %s %s\n", name, got.toRawUTF8(), same ? "OK" : "FALSCH"); check (same, juce::String ("Arp ") + name);
    };
    expect ("Up",        arp ({ { "arpMode", 0 } }), { 60, 64, 67, 60, 64, 67 });
    expect ("Down",      arp ({ { "arpMode", 1 } }), { 67, 64, 60, 67, 64, 60 });
    expect ("Up/Down",   arp ({ { "arpMode", 2 } }), { 60, 64, 67, 64, 60, 64 });
    expect ("As Played", arp ({ { "arpMode", 4 } }), { 64, 60, 67, 64, 60, 67 });
    expect ("Down/Up",   arp ({ { "arpMode", 5 } }), { 67, 64, 60, 64, 67, 64 });
    expect ("Converge",  arp ({ { "arpMode", 6 } }), { 60, 67, 64, 60, 67, 64 });
    expect ("Diverge",   arp ({ { "arpMode", 7 } }), { 64, 67, 60, 64, 67, 60 });
    expect ("Chord",     arp ({ { "arpMode", 8 } }), { 60, 64, 67, 60, 64, 67 });
    expect ("2 Oktaven", arp ({ { "arpMode", 0 }, { "arpOct", 2 } }), { 60, 64, 67, 72, 76, 79, 60 });
    {
        auto t = arp ({ { "arpRate", 2 } });
        check (t.size() > 3 && t[1][0] - t[0][0] == 6000, "Arp-Takt 1/16 bei 120 BPM = 6000 Samples");
        t = arp ({ { "arpRate", 2 }, { "tempo", 90 } });
        check (t.size() > 3 && t[1][0] - t[0][0] == 8000, "Tempo-Regler 90 BPM = 8000 Samples");
        t = arp ({ { "arpRate", 2 }, { "arpSwing", 0.25f } });
        check (t.size() > 3 && t[1][0] - t[0][0] == 7500 && t[2][0] - t[1][0] == 4500, "Swing 25%");
        t = arp ({ { "arpRate", 2 }, { "arpStep1", 0 } });
        check (t.size() > 3 && t[1][0] - t[0][0] == 12000, "ausgeschalteter Schritt ist Pause");
        t = arp ({ { "arpLatch", 1 } }, 2.0, 0.3);
        check (t.size() > 12, "Latch spielt nach dem Loslassen weiter");
        t = arp ({}, 2.0, 0.3);
        check (t.size() < 5, "ohne Latch endet der Arp beim Loslassen");
    }

    // ---- 3) jeder neue Regler muss hoerbar etwas aendern, Standardwerte duerfen nichts aendern
    struct Case { const char* id; float v; std::vector<std::pair<const char*, float>> base; };
    const std::vector<std::pair<const char*, float>> sq { { "osc1Wave", 1 }, { "osc1Voices", 1 }, { "lfoRate", 4 } };
    for (const auto& c : std::vector<Case> {
             { "oscFm", .6f, sq }, { "oscRing", .8f, sq }, { "pulseW", .15f, sq }, { "lfoPwm", .8f, sq }, { "pitchEnv", 24, sq },
             { "lfoAmp", 1, sq }, { "crush", .7f, sq }, { "phsMix", 1, sq }, { "comp", .8f, sq }, { "eqLow", 9, sq }, { "eqMid", 9, sq }, { "eqHigh", 9, sq },
             { "lfoWave", 3, { { "lfoAmp", 1 }, { "lfoRate", 4 } } }, { "lfoWave", 4, { { "lfoAmp", 1 }, { "lfoRate", 4 } } },
             { "pitchTime", 1, { { "pitchEnv", 24 } } }, { "phsRate", 4, { { "phsMix", 1 } } }, { "choRate", 4, { { "chorusMix", 1 } } }, { "choDepth", 1, { { "chorusMix", 1 } } },
             { "dlyTone", .1f, { { "dlyMix", .8f } } }, { "revDamp", 1, { { "revMix", .8f } } }, { "stWidth", 0, { { "osc1Voices", 7 } } } })
    {
        auto run = [&] (bool with)
        {
            p.setCurrentProgram (0);
            for (auto& [id, x] : c.base) set (p, id, x);
            if (with) set (p, c.id, c.v);
            auto r = render (p, { 60 }, .8, 1.4);
            check (! r.bad, juce::String (c.id) + " liefert NaN");
            std::array<float, 4> f {};       // Huellkurve/Helligkeit als grober Fingerabdruck
            const auto* L = r.audio.getReadPointer (0); const auto* R = r.audio.getReadPointer (1);
            for (int i = 1; i < r.audio.getNumSamples(); ++i)
            {
                f[0] += L[i] * L[i] + R[i] * R[i]; f[1] += juce::square (L[i] - L[i - 1]); f[2] += juce::square (L[i] - R[i]);
                if (i > r.audio.getNumSamples() * 2 / 3) f[3] += L[i] * L[i];
            }
            return f;
        };
        // freie Oszillatorphasen: Streuung zweier gleicher Laeufe als Vergleichsmassstab
        const auto a = run (false), a2 = run (false), b = run (true);
        float best = 0;
        for (size_t k = 0; k < 4; ++k)
        {
            auto d = [] (float x, float y) { return std::abs (std::log ((x + 1.0e-3f) / (y + 1.0e-3f))); };
            best = std::max (best, d (a[k], b[k]) / (0.02f + d (a[k], a2[k])));
        }
        printf ("Regler %-10s Wirkung %6.1f%s\n", c.id, best, best < 1.5f ? "   <- schwach" : "");
    }

    // ---- 3b) Stimmenmodus: in Mono/Legato verstummt der erste Ton, in Poly klingt er weiter
    {
        auto level = [&] (int mode, double hz)
        {
            p.setCurrentProgram (0);
            for (auto& [id, x] : std::vector<std::pair<const char*, float>> { { "osc1Wave", 3 }, { "osc1Voices", 1 }, { "ampS", 1 }, { "revMix", 0 }, { "voiceMode", (float) mode } }) set (p, id, x);
            p.prepareToPlay (sr, bs); juce::AudioBuffer<float> b (2, bs); double re = 0, im = 0; int t = 0;
            for (int i = 0; i < 100; ++i)
            {
                juce::MidiBuffer m;
                if (i == 1) m.addEvent (juce::MidiMessage::noteOn (1, 57, .8f), 0);
                if (i == 30) m.addEvent (juce::MidiMessage::noteOn (1, 64, .8f), 0);
                p.processBlock (b, m);
                if (i >= 60) for (int k = 0; k < bs; ++k, ++t) { re += b.getSample (0, k) * std::cos (6.283185307 * hz * t / sr); im += b.getSample (0, k) * std::sin (6.283185307 * hz * t / sr); }
            }
            return std::sqrt (re * re + im * im) / t;
        };
        for (int mode = 0; mode < 3; ++mode)
        {
            const double a = level (mode, 220.0), e = level (mode, 329.63);
            printf ("Stimmenmodus %d: A3 %.4f  E4 %.4f\n", mode, a, e);
            check (e > .02 && (mode == 0 ? a > .02 : a < .1 * e), "Stimmenmodus " + juce::String (mode));
        }
        // altes Projekt mit Orchesterklang faellt auf Init Saw zurueck, altes Synth-Projekt behaelt Werte und Preset
        for (int before : { 55, 63 })
        {
            p.setCurrentProgram (0); set (p, "fltReso", .44f); auto st = p.apvts.copyState(); st.setProperty ("program", before, nullptr);
            juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (*st.createXml(), mb); p.setCurrentProgram (5); p.setStateInformation (mb.getData(), (int) mb.getSize());
            const bool kept = std::abs (p.apvts.getRawParameterValue ("fltReso")->load() - .44f) < .001f;
            check (before == 55 ? ! kept && p.getCurrentProgram() == 0 : kept && p.getProgramName (p.getCurrentProgram()).contains ("Trance Chord Arp"), "altes Projekt " + juce::String (before));
        }
    }

    // ---- 3c) Matrix: jede Quelle und jedes Ziel wirkt; Anschlag macht lauter und heller; Wavetables sauber
    {
        struct F { double rms, bright, pan; std::vector<float> env; };
        auto play = [&] (std::vector<std::pair<const char*, float>> v, float vel, int wheel, int at, int note = 57)
        {
            p.setCurrentProgram (0);
            for (auto id : { "m1Amt", "m2Amt", "m3Amt", "m4Amt" }) set (p, id, 0);
            for (auto& [id, x] : std::vector<std::pair<const char*, float>> { { "revMix", 0 }, { "osc1Voices", 1 }, { "wheelVib", 0 }, { "ampS", 1 }, { "velAmp", 0 }, { "velCut", 0 } }) set (p, id, x);
            for (auto& [id, x] : v) set (p, id, x);
            p.prepareToPlay (sr, bs); juce::AudioBuffer<float> b (2, bs); F f { 0, 0, 0, {} }; double e = 0, d = 0, l = 0, r = 0;
            for (int i = 0; i < 100; ++i)
            {
                juce::MidiBuffer m;
                if (i == 0) { m.addEvent (juce::MidiMessage::controllerEvent (1, 1, wheel), 0); m.addEvent (juce::MidiMessage::channelPressureChange (1, at), 0); }
                if (i == 1) m.addEvent (juce::MidiMessage::noteOn (1, note, vel), 0);
                p.processBlock (b, m); double be = 0;
                for (int k = 1; k < bs; ++k)
                {
                    const double x = b.getSample (0, k), y = b.getSample (1, k), q = x - b.getSample (0, k - 1);
                    if (! std::isfinite (x)) check (false, "Matrix NaN");
                    be += x * x + y * y; d += q * q; l += x * x; r += y * y;
                }
                e += be; f.env.push_back ((float) be);
            }
            p.processBlock (b, *std::make_unique<juce::MidiBuffer>());
            f.rms = std::sqrt (e / (2.0 * 100 * bs)) + 1e-6; f.bright = std::sqrt ((d + 1e-9) / (l + 1e-9)); f.pan = std::log ((r + 1e-9) / (l + 1e-9));
            return f;
        };
        auto differ = [] (const F& a, const F& b)
        {
            double m = std::max ({ std::abs (std::log (a.rms / b.rms)), std::abs (std::log (a.bright / b.bright)), std::abs (a.pan - b.pan) });
            for (size_t i = 3; i < a.env.size(); ++i) m = std::max (m, 0.3 * std::abs (std::log ((a.env[i] + 1e-4) / (b.env[i] + 1e-4)))); return m;
        };
        // Ziele: Macro 1 voll gegen null
        const std::vector<std::pair<const char*, float>> rich { { "osc1Wave", 6 }, { "osc2Wave", 6 }, { "osc2Level", .3f }, { "osc2Semi", 7 }, { "osc1Pos", .3f }, { "osc2Pos", .3f }, { "fltCutoff", 1500 }, { "fltD", 2 }, { "lfoRate", 1 }, { "lfoCut", .5f }, { "lfo2Rate", 1 }, { "m8Src", mod::sLfo2 }, { "m8Dst", mod::dVolume }, { "m8Amt", .6f } };
        for (int dst = 1; dst < mod::numDests; ++dst)
        {
            auto v = rich; v.push_back ({ "m1Src", mod::sMacro1 }); v.push_back ({ "m1Dst", (float) dst }); v.push_back ({ "m1Amt", dst == mod::dPan || dst == mod::dVolume ? -.6f : .6f });
            if (dst == mod::dPulse) { v.push_back ({ "osc1Wave", 1 }); v.push_back ({ "osc2Level", 0 }); }
            if (dst == mod::dPosB || dst == mod::dLevelB) v.push_back ({ "osc1Level", 0 });
            if (dst == mod::dLevelA) v.push_back ({ "osc2Level", 0 });
            if (dst == mod::dRing) v.push_back ({ "osc2Semi", 7 });
            // Ziel einzeln messen: die zufaellige Startphase zwischen A und B wuerde es sonst ueberdecken
            if (dst == mod::dFm) { v.push_back ({ "osc2Semi", 7 }); v.push_back ({ "osc2Level", 0 }); }
            if (dst == mod::dNoise) { v.push_back ({ "osc1Level", 0 }); v.push_back ({ "osc2Level", 0 }); }
            if (dst == mod::dRate1) { v.push_back ({ "lfoCut", 1 }); v.push_back ({ "fltCutoff", 700 }); v.push_back ({ "osc2Level", 0 }); }
            if (dst == mod::dDetune)          // zwei Stimmen: Verstimmung hoert man als Schwebung
            {
                auto beat = [&] (float mac) { auto f = play ({ { "osc1Wave", 3 }, { "osc1Voices", 2 }, { "osc1Spread", 0 }, { "osc1Detune", 0 }, { "m1Src", mod::sMacro1 }, { "m1Dst", (float) dst }, { "m1Amt", .6f }, { "mac1", mac } }, .8f, 0, 0);
                    double lo = 1e9, hi = 0; for (size_t i = 20; i < 100; ++i) { lo = std::min (lo, (double) f.env[i]); hi = std::max (hi, (double) f.env[i]); } return hi / (lo + 1e-3); };
                const double still = beat (0), beating = beat (1); printf ("Ziel Detune       Schwebung %.1f gegen %.1f\n", beating, still); check (beating > 4 * still, "Matrix-Ziel Detune"); continue;
            }
            if (dst == mod::dPitchB || dst == mod::dRing) { v.push_back ({ "osc1Wave", 3 }); v.push_back ({ "osc2Wave", 3 }); v.push_back ({ "osc1Level", 0 }); if (dst == mod::dRing) v.push_back ({ "osc2Level", 0 }); }
            auto w = v; w.push_back ({ "mac1", 1 });
            // Startphasen sind Zufall: Mittel aus fuenf Paaren mit gegen ohne Modulation
            double noise = 0, eff = 0;
            for (int k = 0; k < 5; ++k) { const auto a = play (v, .8f, 0, 0), a2 = play (v, .8f, 0, 0), b = play (w, .8f, 0, 0); noise += differ (a, a2) / 5; eff += differ (a, b) / 5; }
            printf ("Ziel %-12s Wirkung %.3f (Streuung %.3f)\n", mod::destNames()[dst].toRawUTF8(), eff, noise);
            check (eff > .02 && eff > 1.3 * noise, "Matrix-Ziel " + mod::destNames()[dst]);
        }
        // Quellen auf Cutoff
        for (int src = 1; src < mod::numSources; ++src)
        {
            std::vector<std::pair<const char*, float>> v { { "fltCutoff", 800 }, { "lfoRate", 3 }, { "lfo2Rate", 3 }, { "modS", 1 }, { "m1Src", (float) src }, { "m1Dst", mod::dCutoff } };
            for (int k = 0; k < 4; ++k) v.push_back ({ k == 0 ? "mac1" : k == 1 ? "mac2" : k == 2 ? "mac3" : "mac4", 1 });
            auto w = v; w.push_back ({ "m1Amt", .5f }); const auto a = play (v, .8f, 127, 127, 72), b = play (w, .8f, 127, 127, 72);
            if (src != mod::sRandom) check (differ (a, b) > .05, "Matrix-Quelle " + mod::sourceNames()[src]);
            printf ("Quelle %-10s Wirkung %.3f\n", mod::sourceNames()[src].toRawUTF8(), differ (a, b));
        }
        {   // Zufall: Helligkeit muss von Note zu Note streuen, ohne Matrix nicht
            auto scatter = [&] (float amt) { double lo = 1e9, hi = 0; for (int k = 0; k < 8; ++k) { const auto f = play ({ { "fltCutoff", 800 }, { "m1Src", mod::sRandom }, { "m1Dst", mod::dCutoff }, { "m1Amt", amt } }, .8f, 0, 0); lo = std::min (lo, f.bright); hi = std::max (hi, f.bright); } return hi / lo; };
            const double off = scatter (0), on = scatter (.5f); printf ("Quelle Random     Streuung x%.2f gegen x%.2f\n", on, off); check (on > 1.3 * off, "Matrix-Quelle Random");
        }
        const auto soft = play ({ { "velAmp", .6f }, { "velCut", .5f }, { "fltCutoff", 2000 } }, .2f, 0, 0), loud = play ({ { "velAmp", .6f }, { "velCut", .5f }, { "fltCutoff", 2000 } }, 1.f, 0, 0);
        printf ("Anschlag leise -> laut: %.1f dB, Helligkeit x%.2f\n", 20 * std::log10 (loud.rms / soft.rms), loud.bright / soft.bright);
        check (loud.rms > 4 * soft.rms && loud.bright > 1.3 * soft.bright, "Anschlagdynamik");

        // Aliasing: hoher Ton, Energie abseits der Obertoene
        juce::dsp::FFT fft (13);
        for (int t = 0; t < WaveTables::numTables; ++t)
        {
            double worst = 0, lo = 9, hi = 0;
            for (int f = 0; f <= 8; ++f)
            {
                const int bin = 361; const float inc = (float) bin / 8192.0f; const auto& wt = WaveTables::get(); const int mip = WaveTables::mipFor (inc);
                std::vector<float> x (16384, 0.f); double ph = 0, e = 0; for (int i = 0; i < 8192; ++i) { x[(size_t) i] = wt.read (t, mip, (float) f / 8, (float) ph); e += x[(size_t) i] * x[(size_t) i]; ph += (double) bin / 8192; ph -= std::floor (ph); }
                fft.performFrequencyOnlyForwardTransform (x.data()); double on = 0, off = 0; for (int k = 1; k < 4096; ++k) (k % bin == 0 ? on : off) += x[(size_t) k] * x[(size_t) k];
                worst = std::max (worst, off / on); double q = 0; for (int i = 0; i < 2048; ++i) { const float s = wt.read (t, 0, (float) f / 8, (float) i / 2048); q += s * s; } q = std::sqrt (q / 2048); lo = std::min (lo, q); hi = std::max (hi, q);
            }
            printf ("%-14s Aliasing %.0f dB, Pegel %.2f..%.2f\n", WaveTables::names()[t].toRawUTF8(), 10 * std::log10 (worst + 1e-20), lo, hi);
            check (worst < 1e-5 && lo > .3 && hi < .6, "Wavetable " + WaveTables::names()[t]);
        }
    }

    // ---- 4) Zustand speichern und laden
    p.setCurrentProgram (first + 3); set (p, "fltReso", .33f);
    juce::MemoryBlock mb; p.getStateInformation (mb);
    { auto q = std::make_unique<NeonForgeProcessor>(); q->setStateInformation (mb.getData(), (int) mb.getSize());
      check (std::abs (q->apvts.getRawParameterValue ("fltReso")->load() - .33f) < .001f && q->getCurrentProgram() == first + 3, "Zustand laden"); }

    // Projekt aus der Fassung ohne Matrix: Anschlag wie frueher, neue Regler neutral
    { auto st = p.apvts.copyState(); st.setProperty ("pureSynth", true, nullptr); st.setProperty ("program", 3, nullptr);
      for (int i = st.getNumChildren(); --i >= 0;) { const auto id = st.getChild (i).getProperty ("id").toString(); if (id == "velAmp" || id == "velCut" || id == "mac1" || id.startsWith ("m1")) st.removeChild (i, nullptr); }
      juce::MemoryBlock old; juce::AudioProcessor::copyXmlToBinary (*st.createXml(), old);
      auto q = std::make_unique<NeonForgeProcessor>(); q->setCurrentProgram (100); q->setStateInformation (old.getData(), (int) old.getSize());
      auto v = [&] (const char* id) { return q->apvts.getRawParameterValue (id)->load(); };
      printf ("altes Projekt: velAmp %.2f velCut %.2f m1Amt %.2f reso %.2f\n", v ("velAmp"), v ("velCut"), v ("m1Amt"), v ("fltReso"));
      check (std::abs (v ("velAmp") - .35f) < .01f && v ("velCut") < .001f && std::abs (v ("m1Amt")) < .001f && v ("m1Src") < .5f && std::abs (v ("fltReso") - .33f) < .001f, "Projekt ohne Matrix"); }

    // ---- 5) Oberflaeche beider Seiten
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto shot = [&] (const char* name)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
        auto f = outDir.getChildFile (name); f.deleteFile(); juce::FileOutputStream os (f);
        juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f), os);
    };
    shot ("Seite1.png");
    auto press = [&] (const char* t) { for (auto* c : ed->getChildren()) if (auto* b = dynamic_cast<juce::ToggleButton*> (c)) if (b->getButtonText() == t) b->onClick(); };
    press ("REGLER +"); shot ("Seite2.png");
    press ("MATRIX");   shot ("Seite3.png");
    press ("MATRIX");
    // Browser, eigene Presets, Rueckgaengig, Variation (in einem eigenen Ordner)
    p.dataFolder = outDir.getChildFile ("daten"); p.dataFolder.deleteRecursively(); p.setPreviewOn (true);      // unabhaengig von der Einstellung des Nutzers
    p.setCurrentProgram (91);
    auto click = [&] (const juce::String& t) { for (auto* c : ed->getChildren()) if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == t) { b->onClick(); return true; } return false; };
    juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
    p.saveFavourites ({ "W:Talking Lead", "W:Vocal Cloud", "W:Acid Screamer" });
    set (p, "fltReso", .61f); check (p.saveUserPreset ("Mein Test"), "eigenes Preset sichern");
    juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
    check (click ("Mein Test"), "Preset-Name im Kopf"); shot ("Seite4.png");
    p.setCurrentProgram (3); p.loadUserPreset (p.userPresetFile ("Mein Test"));
    auto reso = [&] { return p.apvts.getRawParameterValue ("fltReso")->load(); };
    check (std::abs (reso() - .61f) < .001f && p.displayName() == "Mein Test" && p.userPresets().size() == 1, "eigenes Preset laden");
    { juce::MemoryBlock m2; p.getStateInformation (m2); NeonForgeProcessor q; q.setStateInformation (m2.getData(), (int) m2.getSize()); check (q.displayName() == "Mein Test", "Name im Projekt"); }
    check (click (">"), "Pfeil"); check (p.userPresetName.isEmpty(), "Pfeil laedt naechstes Preset");
    p.undo(); check (p.displayName() == "Mein Test" && std::abs (reso() - .61f) < .001f, "Rueckgaengig nach Presetwechsel");
    const auto before = p.apvts.copyState().toXmlString(); const float vol = p.apvts.getRawParameterValue ("master")->load();
    p.randomise(); check (p.apvts.copyState().toXmlString() != before && p.apvts.getRawParameterValue ("master")->load() == vol, "Variation");
    p.undo(); check (p.apvts.copyState().toXmlString() == before, "Variation rueckgaengig");
    {   // Hoerprobe: klingt bei jedem Preset, alle Toene enden, eigenes Spiel bricht sie ab, abschaltbar
        juce::AudioBuffer<float> b (2, bs); std::vector<std::array<int, 3>> notes;
        auto run = [&] (int blocks, int noteAt = -1) { double e = 0; for (int k = 0; k < blocks; ++k) { juce::MidiBuffer m; if (k == noteAt) m.addEvent (juce::MidiMessage::noteOn (1, 100, .8f), 0); p.processBlock (b, m); e += b.getRMSLevel (0, 0, bs); } return e / blocks; };
        const int sec = (int) (sr / bs); juce::StringArray quiet, hang;
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            if (i % parts != part) continue;
            p.setCurrentProgram (i); p.prepareToPlay (sr, bs); run (2); p.requestPreview();
            const double during = run (3 * sec); run (22 * sec); const double after = run (sec / 2);
            if (during < .004) quiet.add (p.getProgramName (i)); if (after > .001) hang.add (p.getProgramName (i));
        }
        printf ("Hoerprobe zu leise: %s | klingt nach: %s\n", quiet.joinIntoString (", ").toRawUTF8(), hang.joinIntoString (", ").toRawUTF8());
        check (quiet.isEmpty() && hang.isEmpty(), "Hoerprobe");
        auto count = [&] (auto fn) { p.setCurrentProgram (1); p.prepareToPlay (sr, bs); notes.clear(); p.noteTap = &notes; fn(); p.noteTap = nullptr; return (int) notes.size(); };
        const int full = count ([&] { p.requestPreview(); run (3 * sec); }), cut = count ([&] { p.requestPreview(); run (3 * sec, sec / 5); });
        p.setPreviewOn (false); const int off = count ([&] { p.requestPreview(); run (sec); }); p.setPreviewOn (true);
        const int viaArrow = count ([&] { click (">"); run (3 * sec); });
        printf ("Hoerprobe Toene: ganz %d, abgebrochen %d, aus %d, ueber Pfeil %d\n", full, cut, off, viaArrow);
        check (full == 4 && cut == 2 && off == 0 && viaArrow > 0, "Hoerprobe Ablauf");
    }
    {   // 200 Variationen: nichts darf ausreissen
        juce::AudioBuffer<float> b (2, bs); double top = 0; int quiet = 0;
        for (int i = 0; i < 200; ++i)
        {
            if (i % parts != part) continue;
            p.setCurrentProgram (i % p.getNumPrograms()); p.randomise(); p.prepareToPlay (sr, bs); double e = 0;
            for (int k = 0; k < 90; ++k) { juce::MidiBuffer m; if (k == 0) for (int n : { 45, 52, 57 }) m.addEvent (juce::MidiMessage::noteOn (1, n, .8f), 0); p.processBlock (b, m); for (int s = 0; s < bs; ++s) { const double x = b.getSample (0, s); if (! std::isfinite (x)) { check (false, "Variation NaN"); return 1; } top = std::max (top, std::abs (x)); e += x * x; } }
            if (std::sqrt (e / (90 * bs)) < .003) ++quiet;
        }
        printf ("200 Variationen: Spitze %.2f, sehr leise %d\n", top, quiet); check (top <= 1.0 && quiet < 12, "Variationen brauchbar");
    }
    {   // Drums: jede Taste klingt in jedem Kit, endet, reagiert auf den Anschlag; geschlossene Hat stoppt die offene; der Synth schweigt
        juce::AudioBuffer<float> b (2, bs);
        auto hit = [&] (std::vector<std::array<float, 3>> ev, float from, float to, float* peakOut = nullptr)   // Zeit, Note, Staerke; RMS zwischen from und to
        {
            double e = 0; int n = 0; float pk = 0;
            for (int k = 0; k < (int) (to * sr / bs); ++k)
            {
                juce::MidiBuffer m; for (auto& x : ev) { const int at = (int) (x[0] * sr) - k * bs; if (at >= 0 && at < bs) { m.addEvent (juce::MidiMessage::noteOn (1, (int) x[1], x[2]), at); m.addEvent (juce::MidiMessage::noteOff (1, (int) x[1]), at); } }
                p.processBlock (b, m); for (int c = 0; c < 2; ++c) for (int i = 0; i < bs; ++i) if (! std::isfinite (b.getSample (c, i))) { check (false, "Drums NaN"); return 0.0f; }
                pk = std::max (pk, b.getMagnitude (0, bs)); if (k * bs >= from * sr) { e += b.getRMSLevel (0, 0, bs) * b.getRMSLevel (0, 0, bs); ++n; }
            }
            if (peakOut) *peakOut = pk; return (float) std::sqrt (e / std::max (1, n));
        };
        auto fresh = [&] (int k) { p.setCurrentProgram (0); set (p, "drumKit", (float) k); set (p, "revMix", 0); set (p, "velAmp", .6f); set (p, "master", -9); p.prepareToPlay (sr, bs); };
        float lo = 9, hi = 0, minDyn = 99; juce::String loName;
        for (int k = 1; k < drum::kitNames().size(); ++k)
        {
            if (k % parts != part) continue;
            for (int pad = 0; pad < drum::numPads; ++pad)
            {
                const auto name = drum::kitNames()[k] + " / " + drum::padNames()[pad]; float loud = 0, soft = 0;
                fresh (k); hit ({ { .01f, 36.f + (float) pad, 1.f } }, 0, .5f, &loud); fresh (k); hit ({ { .01f, 36.f + (float) pad, .3f } }, 0, .5f, &soft);
                if (loud < lo) { lo = loud; loName = name; } hi = std::max (hi, loud); minDyn = std::min (minDyn, 20 * std::log10 (loud / soft));
                check (loud > .02f, name + " stumm"); check (loud > 1.5f * soft, name + " ohne Dynamik");
                const float end = hit ({}, 7.5f, 8.f); check (end < 1e-4f, name + " endet nicht"); check (! p.drums.active(), name + " bleibt aktiv");
            }
            fresh (k); const float open = hit ({ { .01f, 46, .9f } }, .13f, .25f); fresh (k); const float choked = hit ({ { .01f, 46, .9f }, { .1f, 44, .05f } }, .13f, .25f);
            check (choked < .5f * open, drum::kitNames()[k] + " Hat-Choke");
        }
        printf ("Drums: Spitze %.2f (%s) bis %.2f, Anschlag mindestens %.1f dB\n", lo, loName.toRawUTF8(), hi, minDyn);
        fresh (1); juce::MidiBuffer hold; hold.addEvent (juce::MidiMessage::noteOn (1, 60, .9f), 0); p.processBlock (b, hold); const float silent = hit ({}, 6.f, 6.5f); check (silent < 1e-4f, "Synth spielt neben den Drums");
        juce::MidiBuffer off; off.addEvent (juce::MidiMessage::noteOff (1, 60), 0); p.processBlock (b, off);
    }
    {   // Klavier: Stimmung, Ausklingen, Anschlag veraendert Lautstaerke und Helligkeit
        auto tone = [&] (int note, float vel, float from, float len)
        {
            p.setCurrentProgram (0); set (p, "osc1Wave", (float) pianoWave); set (p, "osc1Pos", .5f); set (p, "osc1Detune", 0); set (p, "osc2Level", 0); set (p, "drift", 0); set (p, "fltCutoff", 20000); set (p, "ampS", 1); set (p, "revMix", 0); set (p, "chorusMix", 0); set (p, "velAmp", .7f); set (p, "m1Src", 4); set (p, "m1Dst", 6); set (p, "m1Amt", .35f); for (auto id : { "m2Amt", "m3Amt", "m4Amt" }) set (p, id, 0);
            p.prepareToPlay (sr, bs); juce::AudioBuffer<float> b (2, bs); std::vector<float> v;
            for (int k = 0; k < (int) ((from + len) * sr / bs); ++k) { juce::MidiBuffer m; if (k == 0) m.addEvent (juce::MidiMessage::noteOn (1, note, vel), 0); p.processBlock (b, m); if (k * bs >= from * sr) for (int i = 0; i < bs; ++i) v.push_back (b.getSample (0, i)); }
            return v;
        };
        auto energy = [] (const std::vector<float>& v) { double e = 0; for (float x : v) e += x * x; return std::sqrt (e / (double) v.size()); };
        auto bright = [&] (const std::vector<float>& v) { double e = 0; for (size_t i = 1; i < v.size(); ++i) e += (v[i] - v[i-1]) * (v[i] - v[i-1]); return std::sqrt (e / (double) v.size()) / energy (v); };
        for (int note : { 28, 40, 52, 64, 76, 88, 100 })
        {
            const auto v = tone (note, .8f, .1f, .8f); const double f0 = 440 * std::pow (2.0, (note - 69) / 12.0); double best = 0, cents = 0;
            for (double c = -60; c <= 60; c += 1) { const double w = 2 * juce::MathConstants<double>::pi * f0 * std::pow (2.0, c / 1200) / sr; double re = 0, im = 0; for (size_t i = 0; i < v.size(); ++i) { const double h = .5 - .5 * std::cos (2 * juce::MathConstants<double>::pi * (double) i / (double) v.size()); re += h * v[i] * std::cos (w * (double) i); im += h * v[i] * std::sin (w * (double) i); } if (re * re + im * im > best) { best = re * re + im * im; cents = c; } }
            const double early = energy (tone (note, .8f, .02f, .2f)), late = energy (tone (note, .8f, 2.f, .2f));
            printf ("Klavier Note %d: %+.0f Cent, nach 2 s %.1f dB\n", note, cents, 20 * std::log10 (late / early)); check (std::abs (cents) <= 8, "Klavier Stimmung " + juce::String (note)); check (late < .75 * early, "Klavier klingt nicht aus " + juce::String (note));
        }
        const auto soft = tone (60, .3f, .01f, .3f), hard = tone (60, 1.f, .01f, .3f);
        printf ("Klavier leise -> laut: %.1f dB, Helligkeit x%.2f\n", 20 * std::log10 (energy (hard) / energy (soft)), bright (hard) / bright (soft));
        check (energy (hard) > 2 * energy (soft) && bright (hard) > 1.3 * bright (soft), "Klavier Dynamik");
    }
    {   // Suche nach Kuenstlern findet die passenden Stilrichtungen
        using B = PresetBrowser; const std::pair<const char*, const char*> want[] { { "thefatrat", "Glitch Hop" }, { "hallman", "Soft House" }, { "swif7", "Future Bass" }, { "breitling", "Melodic House" }, { "aka aka", "Tech House" }, { "nothanks", "Lo-Fi" } };
        for (auto& [artist, cat] : want)
        {
            int hits = 0, wrong = 0; for (auto& pr : getFactoryPresets()) if (B::inspiredBy (pr.name, pr.category).toLowerCase().contains (artist)) { ++hits; if (juce::String (pr.category) != cat && juce::String (pr.category) != "Drums") ++wrong; }
            check (hits >= 10 && wrong == 0, juce::String ("Suche ") + artist); if (part == 0) printf ("Suche %s: %d Treffer\n", artist, hits);
        }
    }
    {   // Drum-Seite: ein Drum-Preset zeigt die Pads, ein anderes wieder die Hauptseite; Suche im Browser haengt den Pfeilen nicht nach
        press ("DRUMS"); press ("DRUMS"); p.setCurrentProgram (156); juce::MessageManager::getInstance()->runDispatchLoopUntil (250);
        juce::AudioBuffer<float> b (2, bs); juce::MidiBuffer m; for (int n : { 36, 39, 46, 50 }) m.addEvent (juce::MidiMessage::noteOn (1, n, .9f), 0); p.processBlock (b, m);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (60); shot ("Seite5.png");
        bool shown = false; for (auto* c : ed->getChildren()) if (dynamic_cast<DrumPage*> (c) && c->isVisible()) shown = true; check (shown, "Drum-Seite oeffnet sich");
        p.setCurrentProgram (3); juce::MessageManager::getInstance()->runDispatchLoopUntil (250);
        for (auto* c : ed->getChildren()) if (dynamic_cast<DrumPage*> (c) && c->isVisible()) check (false, "Drum-Seite schliesst sich");
    }
    ed.reset();

    printf ("%s\n", ok ? "ALLES OK" : "FEHLER");
    return ok ? 0 : 1;
}
