// Misst alle Klaenge: Lautheit, Stimmung, Knackser, Uebersteuerung, haengende Noten, Seitenlage.
//   NeonForgeSoundAudit trim | presets | zip  [Teil Teile]
#include "PluginProcessor.h"
#include "Presets.h"
#include <cstdio>
#include <algorithm>
static constexpr double sr = 48000; static constexpr int bs = 256;

static void set (NeonForgeProcessor& p, const char* id, float v) { auto* r = p.apvts.getParameter (id); if (! r) { printf ("FEHLT %s\n", id); return; } r->setValueNotifyingHost (r->convertTo0to1 (v)); }

struct Ev { double t; int note; float vel; };       // vel 0 = loslassen
static juce::AudioBuffer<float> play (NeonForgeProcessor& p, std::vector<Ev> ev, double len)
{
    p.prepareToPlay (sr, bs);
    const int blocks = (int) (len * sr / bs);
    juce::AudioBuffer<float> out (2, blocks * bs), b (2, bs);
    for (int i = 0; i < blocks; ++i)
    {
        juce::MidiBuffer m;
        for (auto& e : ev) { const int s = (int) (e.t * sr) - i * bs; if (s >= 0 && s < bs) m.addEvent (e.vel > 0 ? juce::MidiMessage::noteOn (1, e.note, e.vel) : juce::MidiMessage::noteOff (1, e.note), s); }
        p.processBlock (b, m);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, i * bs, b, c, 0, bs);
    }
    return out;
}
struct BQ { double b0,b1,b2,a1,a2,z1=0,z2=0; double operator()(double x){ double y=b0*x+z1; z1=b1*x-a1*y+z2; z2=b2*x-a2*y; return y; } };
struct M { double lufs=-99, peak=0, dc=0, bal=0, tail=-99, cent=0; int clicks=0; double clickAt=0; int grid=0; bool bad=false; };
static M measure (const juce::AudioBuffer<float>& a, double relAt, std::vector<double> onsets)
{
    M m; const int n = a.getNumSamples(); std::vector<double> k ((size_t) n, 0.0); double e[2] {}, dc = 0;
    for (int c = 0; c < 2; ++c)
    {
        BQ s1 { 1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,0.73248077421585 }, s2 { 1,-2,1,-1.99004745483398,0.99007225036621 };
        for (int i = 0; i < n; ++i)
        {
            const double x = a.getSample (c, i); if (! std::isfinite (x)) { m.bad = true; return m; }
            m.peak = std::max (m.peak, std::abs (x)); e[c] += x * x; dc += x;
            const double y = s2 (s1 (x)); k[(size_t) i] += y * y;
        }
    }
    m.dc = dc / (2.0 * n); m.bal = 10 * std::log10 ((e[1] + 1e-12) / (e[0] + 1e-12));
    const int w = (int) (0.4 * sr); double sum = 0, best = 0;
    for (int i = 0; i < n; ++i) { sum += k[(size_t) i]; if (i >= w) sum -= k[(size_t) (i - w)]; if (i >= w - 1) best = std::max (best, sum / w); }
    m.lufs = -0.691 + 10 * std::log10 (best + 1e-12);
    double t = 0; for (int i = n - 4800; i < n; ++i) t = std::max (t, (double) std::abs (a.getSample (0, i)));
    m.tail = 20 * std::log10 (t + 1e-6);
    // Knackser: Ausreisser der dritten Ableitung gegen die Umgebung (10 ms), nicht am Notenanfang
    std::vector<float> d ((size_t) n, 0.f);
    for (int i = 3; i < n; ++i) d[(size_t) i] = std::abs (a.getSample (0, i) - 3 * a.getSample (0, i-1) + 3 * a.getSample (0, i-2) - a.getSample (0, i-3));
    for (int i = 480; i + 480 < n; i += 240)
    {
        float mx = 0; int at = 0; for (int j = i; j < i + 240; ++j) if (d[(size_t) j] > mx) { mx = d[(size_t) j]; at = j; }
        if (mx < 0.004f) continue;
        std::vector<float> loc; for (int j = at - 480; j < at + 480; j += 3) if (j >= 0 && j < n && std::abs (j - at) > 6) loc.push_back (d[(size_t) j]);
        std::nth_element (loc.begin(), loc.begin() + (long) loc.size() * 98 / 100, loc.end());
        bool on = false; for (double o : onsets) if (at / sr > o - 0.001 && at / sr < o + 0.06) on = true;
        if (! on && mx > 7.0f * loc[loc.size() * 98 / 100]) { if (! m.clicks) m.clickAt = at / sr; ++m.clicks; if (at % 32 < 4) ++m.grid; }
    }
    juce::ignoreUnused (relAt); return m;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; const juce::String mode (argc > 1 ? argv[1] : "presets");
    auto own = std::make_unique<NeonForgeProcessor>(); auto& p = *own; p.setPlayConfigDetails (0, 2, sr, bs);
    const int part = argc > 2 ? atoi (argv[2]) : 0, parts = argc > 3 ? atoi (argv[3]) : 1;

    if (mode == "plate")        // Hallanteil und Nachhallzeit: neuer Plattenhall gegen den frueheren juce::Reverb
        for (float size : { .3f, .6f, .9f })
        {
            juce::Random rnd (1); std::vector<float> a[2], b[2]; for (auto* v : { a, b }) for (int c = 0; c < 2; ++c) v[c].assign (480000, 0.f);
            float lp = 0; for (int i = 0; i < 48000; ++i) { lp += (rnd.nextFloat() * 2 - 1 - lp) * .2f; for (int c = 0; c < 2; ++c) a[c][(size_t) i] = b[c][(size_t) i] = lp; }
            juce::Reverb old; old.setSampleRate (sr); juce::Reverb::Parameters rp; rp.roomSize = .3f + .69f * size; rp.damping = .35f; rp.wetLevel = .6f; rp.dryLevel = 0; rp.width = 1; old.setParameters (rp); old.processStereo (a[0].data(), a[1].data(), 480000);
            auto ref = b[0]; fx::Plate pl; pl.prepare (sr); pl.process (b[0].data(), b[1].data(), 480000, size, .35f, 1.f); for (int c = 0; c < 2; ++c) for (size_t i = 0; i < ref.size(); ++i) b[c][i] -= 1.3f * ref[i];
            auto e = [] (std::vector<float>* v, int from, int len) { double q = 0; for (int i = from; i < from + len; ++i) q += v[0][(size_t) i] * v[0][(size_t) i] + v[1][(size_t) i] * v[1][(size_t) i]; return 10 * std::log10 (q / len + 1e-20); };
            auto corr = [] (std::vector<float>* v) { double x = 0, l = 0, r = 0; for (size_t i = 24000; i < 96000; ++i) { x += v[0][i] * v[1][i]; l += v[0][i] * v[0][i]; r += v[1][i] * v[1][i]; } return x / std::sqrt (l * r); };
            for (auto* v : { a, b }) printf ("%s size %.1f: Pegel %.1f dB, RT60 %.1f s, Korrelation %.2f\n", v == a ? "alt" : "neu", size, e (v, 24000, 24000), 60 * 0.5 / (e (v, 52800, 4800) - e (v, 76800, 4800)), corr (v));
        }
    if (mode == "alias")        // hohe Toene: Energie neben den Obertoenen (ohne Effekte), je Wellenform, mit Filter-Drive und Verzerrung
        for (int k = 0; k < 5; ++k)
        {
            p.setCurrentProgram (0); for (auto id : { "revMix", "m1Amt", "m2Amt", "m3Amt", "m4Amt", "drift", "velCut" }) set (p, id, 0); set (p, "osc1Voices", 1); set (p, "ampS", 1); set (p, "fltCutoff", 20000); set (p, "fltReso", 0); set (p, "master", -12);
            set (p, "osc1Wave", (float) (k < 3 ? k : 0)); if (k == 3) set (p, "fltDrive", 1); if (k == 4) { set (p, "distDrive", .6f); set (p, "distMix", 1); }
            const int note = 96; auto a = play (p, { { .05, note, .8f } }, 1.0); const double f0 = 440 * std::pow (2.0, (note - 69) / 12.0);
            juce::dsp::FFT fft (14); std::vector<float> x (32768, 0.f); for (int i = 0; i < 16384; ++i) x[(size_t) i] = a.getSample (0, 20000 + i) * (float) (.35875 - .48829 * std::cos (2 * juce::MathConstants<double>::pi * i / 16384) + .14128 * std::cos (4 * juce::MathConstants<double>::pi * i / 16384) - .01168 * std::cos (6 * juce::MathConstants<double>::pi * i / 16384));
            fft.performFrequencyOnlyForwardTransform (x.data()); double on = 0, off = 0; for (int i = 20; i < 5500; ++i) { const double h = i * sr / 16384 / f0; const bool near = std::abs (h - std::round (h)) * f0 < 20; (near ? on : off) += x[(size_t) i] * x[(size_t) i]; }
            printf ("%s: Aliasing %.0f dB\n", std::array<const char*, 5> { "Saw", "Square", "Triangle", "Saw + Filter-Drive", "Saw + Distortion" }[(size_t) k], 10 * std::log10 (off / on));
        }
    if (mode == "cpu")          // Rechenzeit in Prozent der Echtzeit, sechs Noten
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            if (i % parts != part) continue;
            p.setCurrentProgram (i); std::vector<Ev> e; for (int k : { 48, 55, 60, 64, 67, 72 }) e.push_back ({ .05, k, .8f });
            const double t0 = juce::Time::getMillisecondCounterHiRes(); play (p, e, 3.0);
            printf ("C %5.1f %%  %s\n", (juce::Time::getMillisecondCounterHiRes() - t0) / 30.0, p.getProgramName (i).toRawUTF8());
        }
    if (mode == "blocks")       // Rechenzeit in Prozent der Echtzeit bei kleinen und grossen Puffern: in Ruhe und mit sechs Noten
        for (int i : { 0, 3, 20, 91, 156, 200, 250 })
            for (int size : { 32, 128, 512 })
                for (int notes : { 0, 6 })
                {
                    p.setCurrentProgram (i); p.setPlayConfigDetails (0, 2, sr, size); p.prepareToPlay (sr, size);
                    juce::AudioBuffer<float> b (2, size); juce::MidiBuffer m; const int count = (int) (2.0 * sr / size); double best = 1e9;
                    for (int run = 0; run < 3; ++run)      // der schnellste von drei Laeufen, sonst misst man andere Programme mit
                    {
                        for (int k : { 48, 55, 60, 64, 67, 72 }) if (notes > 0) m.addEvent (juce::MidiMessage::noteOn (1, k, .8f), 0);
                        const double t0 = juce::Time::getMillisecondCounterHiRes();
                        for (int k = 0; k < count; ++k) { p.processBlock (b, m); m.clear(); }
                        best = std::min (best, juce::Time::getMillisecondCounterHiRes() - t0);
                    }
                    printf ("B %-34s %3d Samples, %d Noten: %5.2f %%\n", p.getProgramName (i).toRawUTF8(), size, notes, best / 20.0);
                }
    if (mode == "beat")         // fertige Beats allein und zusammen mit einem Bass samt Pump; Linien auf Knackser; Ziel fuer den Beat etwa -14 LUFS
    {
        for (int i = 0; i < (int) groove::beats().size(); ++i)
        {
            p.loadBeat (i); set (p, "beatOn", 1); set (p, "seqOn", 0); set (p, "pumpAmt", 0); p.setCurrentProgram (0);
            const auto a = measure (play (p, {}, 4.0), 4, {});
            for (int k = 0; k < p.getNumPrograms(); ++k) if (juce::String (getFactoryPresets()[(size_t) k].name) == "Acid Screamer") p.setCurrentProgram (k);
            p.loadLine (i % (int) groove::lines().size()); set (p, "seqOn", 1); set (p, "seqPlay", 1); set (p, "pumpAmt", .7f);
            const auto b = measure (play (p, {}, 4.0), 4, {});
            printf ("G %-20s Beat lufs %5.1f peak %.2f | mit Linie und Pump lufs %5.1f peak %.2f%s\n", groove::beats()[(size_t) i].name, a.lufs, a.peak, b.lufs, b.peak, a.bad || b.bad ? " NAN" : "");
        }
        p.loadBeat (0);
        for (int k = 0; k < 8; ++k)
        {
            set (p, "seqOn", 0); set (p, "pumpAmt", 0); set (p, "beatKit", (float) k); const auto a = measure (play (p, {}, 4.0), 4, {});
            printf ("K %-20s lufs %5.1f peak %.2f\n", drum::kitNames()[k + 1].toRawUTF8(), a.lufs, a.peak);
        }
        set (p, "beatOn", 0); set (p, "grooveSwing", 0); p.setCurrentProgram (0);
        for (auto id : { "revMix", "drift", "velCut" }) set (p, id, 0); set (p, "osc1Wave", 3); set (p, "osc1Voices", 1); set (p, "ampS", 1);
        for (int k = 0; k < (int) groove::lines().size(); ++k)
        {
            p.loadLine (k); set (p, "seqOn", 1); set (p, "seqPlay", 1); std::vector<double> on; for (int s = 0; s < 32; ++s) { on.push_back (s * .125); on.push_back (s * .125 + .125 * .55); }
            const auto a = measure (play (p, {}, 4.0), 4, on); printf ("L %-20s Knackser %d ab %.3f\n", groove::lines()[(size_t) k].name, a.clicks, a.clickAt);
        }
        set (p, "seqOn", 0); set (p, "pumpAmt", 1); const auto q = measure (play (p, { { .05, 57, .8f } }, 4.0), 4, { .05 }); printf ("P Pump Knackser %d ab %.3f\n", q.clicks, q.clickAt);
    }
    if (mode == "still")        // sind die Spruenge Teil der Wellenform (bleiben ohne Matrix) oder Regelrauschen?
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            if (! presetIsBass (i) || i % parts != part) continue;
            int c[2], g[2]; for (int off = 0; off < 2; ++off) { p.setCurrentProgram (i); if (off) for (int k = 1; k <= 8; ++k) set (p, ("m" + juce::String (k) + "Amt").toRawUTF8(), 0); const auto m = measure (play (p, { { .05, 36, .8f }, { 2.55, 36, 0 } }, 3.5), 2.5, { .05 }); c[off] = m.clicks; g[off] = m.grid; }
            // Regelrauschen laege auf dem 32er-Raster, Kanten der Welle verteilen sich zufaellig (etwa 1/8)
            printf ("S mit Matrix %d (Raster %d), ohne %d  %s\n", c[0], g[0], c[1], p.getProgramName (i).toRawUTF8());
        }
    if (mode == "wav")          // einzelne Presets als Datei: wav 0 1 <Ordner> <Nummer...>
        for (int a = 5; a < argc; ++a)
        {
            const int i = atoi (argv[a]); p.setCurrentProgram (i); p.prepareToPlay (sr, bs); p.requestPreview();
            auto out = play (p, {}, 5.0); juce::File f (juce::String (argv[4]) + "/" + juce::String (i) + ".wav"); f.deleteFile();
            juce::WavAudioFormat wf; std::unique_ptr<juce::AudioFormatWriter> w (wf.createWriterFor (new juce::FileOutputStream (f), sr, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
        }
    if (mode == "trim")         // Pegel je Preset: Ziel -15 LUFS im Dreiklang, lauter Sechsklang bleibt unter der Begrenzung
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            if (i % parts != part) continue;
            p.setCurrentProgram (i); set (p, "master", -34); const auto& pr = getFactoryPresets()[(size_t) i]; const juce::String cat (pr.category);
            const bool bass = presetIsBass (i), drums = cat == "Drums", kitAll = drums && p.apvts.getRawParameterValue ("drumSolo")->load() < .5f; const int c = bass ? 36 : 57;
            if (drums)
            {
                std::vector<Ev> e; for (int k = 0; k < 6; ++k) { const double at = .05 + .5 * k; e.push_back ({ at, kitAll ? 36 : 60, .8f }); e.push_back ({ at + .1, kitAll ? 36 : 60, 0 }); if (kitAll) { e.push_back ({ at + .25, 46, .7f }); if (k % 2) e.push_back ({ at, 39, .8f }); } }
                const auto d = measure (play (p, e, 3.5), 3, {}); printf ("T %d %.1f  %s\n", i, std::max (-16.0, std::min (12.0, std::min (-15.0 - (d.lufs + 28), 20 * std::log10 (.95 / (d.peak + 1e-9)) - 28))), p.getProgramName (i).toRawUTF8()); continue;
            }
            auto chord = [&] (std::vector<int> n, float v) { std::vector<Ev> e; for (int k : n) { e.push_back ({ .05, k, v }); e.push_back ({ 2.55, k, 0 }); } return measure (play (p, e, 3.5), 2.5, { .05 }); };
            auto m = chord (bass ? std::vector<int> { c } : std::vector<int> { c, c + 4, c + 7 }, .8f);
            auto f = chord (bass ? std::vector<int> { c } : std::vector<int> { c, c + 4, c + 7, c + 12, c + 16 }, 1.f);
            const double add = 28.0;                 // Messung bei -34 statt -6 dB
            double t = -15.0 - (m.lufs + add); t = std::min (t, 20 * std::log10 (1.1 / (f.peak + 1e-9)) - add);   // sehr volle Akkorde darf der Limiter leicht fassen
            if (cat == "FX") t = std::min (t, 3.0);
            printf ("T %d %.1f  %s\n", i, std::max (-16.0, std::min (12.0, t)), p.getProgramName (i).toRawUTF8());
        }
    else if (mode == "zip")          // dieselben Presets mit Sinus statt Saegezahn: was dann noch knackst, ist ein Fehler der Regelung
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            if (i % parts != part) continue;
            p.setCurrentProgram (i); if (p.apvts.getRawParameterValue ("arpOn")->load() > 0.5f || p.drumsOn()) continue;
            for (auto id : { "osc1Wave", "osc2Wave" }) set (p, id, 3); for (auto id : { "crush", "noiseLevel", "oscFm", "distMix", "fltDrive" }) set (p, id, 0);
            set (p, "master", -20); const int n = presetIsBass (i) ? 36 : 57;
            auto a = play (p, { { .05, n, .8f }, { 2.05, n, 0 } }, 3); a.applyGain (0.7f / std::max (1e-3f, a.getMagnitude (0, a.getNumSamples())));
            auto m = measure (a, 2, { .05 }); if (m.clicks) { const int q = (int) (m.clickAt * sr); double big = 0; int at = 0; for (int k = std::max (2, q - 600); k < std::min (q + 600, a.getNumSamples()); ++k) { const double d = std::abs (a.getSample (0, k) - 2.0 * a.getSample (0, k-1) + a.getSample (0, k-2)); if (d > big) { big = d; at = k; } } printf ("   Knick %.5f bei %.4f:", big, at / sr); for (int k = -4; k < 5; ++k) printf (" %.4f", a.getSample (0, at + k)); printf ("\n"); }
            if (m.clicks) printf ("Z %3d %-34s %d ab %.3f\n", i, p.getProgramName (i).toRawUTF8(), m.clicks, m.clickAt);
        }
    else if (mode == "presets")
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            if (i % parts != part) continue;
            p.setCurrentProgram (i); const auto& pr = getFactoryPresets()[(size_t) i]; const juce::String cat (pr.category);
            const bool bass = presetIsBass (i);
            std::vector<int> ch = bass ? std::vector<int> { 36 } : std::vector<int> { 57, 60, 64 };
            std::vector<Ev> e, one; for (int n : ch) { e.push_back ({ .05, n, .8f }); e.push_back ({ 2.05, n, 0 }); }
            auto a = play (p, e, 9.0); auto m = measure (a, 2.05, { .05, 2.05 });
            std::vector<Ev> h; for (int n : { ch[0], ch[0] + 4, ch[0] + 7, ch[0] + 12, ch[0] + 16, ch[0] + 19 }) { h.push_back ({ .05, n, 1.f }); h.push_back ({ 1.5, n, 0 }); }
            auto H = measure (play (p, h, 2.0), 1.5, { .05, 1.5 });
            printf ("%3d %-44s lufs %6.1f peak %.2f voll %.2f/%6.1f bal %5.1f tail %5.0f dc %.4f clicks %d@%.2f%s\n", i, p.getProgramName (i).toRawUTF8(), m.lufs, m.peak, H.peak, H.lufs, m.bal, m.tail, m.dc, m.clicks, m.clickAt, m.bad || H.bad ? " NAN" : "");
        }
    return 0;
}
