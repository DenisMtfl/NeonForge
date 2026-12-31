// Prueft Verhalten, das man beim Spielen im Host merkt: Stopp und Panik, Hall-Pegel, alte Projekte, Raster des Arpeggiators,
// Rueckgaengig, Fenstergroesse. Mit einem Pfad zum fertigen VST3 zusaetzlich das Plugin selbst, geladen wie in einem Host.
//   NeonForgeBehaviourTest <Ausgabeordner> [NeonForge.vst3]
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetBrowser.h"
#include "GroovePage.h"
#include "SoundPage.h"
#include "LivePage.h"
#include <cstdio>

static constexpr double sr = 48000.0;
static bool ok = true;
static void check (bool c, const juce::String& what) { printf ("%s  %s\n", c ? "ok   " : "FAIL ", what.toRawUTF8()); ok = ok && c; }
static void set (NeonForgeProcessor& p, const juce::String& id, float v)
{ auto* r = p.apvts.getParameter (id); if (r == nullptr) { check (false, "Parameter fehlt: " + id); return; } r->setValueNotifyingHost (r->convertTo0to1 (v)); }
static float get (NeonForgeProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }

using Midi = std::vector<std::pair<int, juce::MidiMessage>>;      // Sample, Ereignis
static juce::MidiMessage on (int n, float v = .8f) { return juce::MidiMessage::noteOn (1, n, v); }
static juce::MidiMessage off (int n) { return juce::MidiMessage::noteOff (1, n); }

// rendert in Bloecken der Groesse bs und liefert den Effektivwert von from bis to (in Sekunden)
static double play (juce::AudioProcessor& p, const Midi& midi, double seconds, double from, double to, int bs = 480)
{
    juce::AudioBuffer<float> b (2, bs); double e = 0; juce::int64 n = 0; bool finite = true;
    for (int at = 0; at < (int) (seconds * sr); at += bs)
    {
        juce::MidiBuffer m; for (auto& [t, msg] : midi) if (t >= at && t < at + bs) m.addEvent (msg, t - at);
        p.processBlock (b, m);
        for (int i = 0; i < bs; ++i)
            for (int c = 0; c < 2; ++c)
            {
                const double x = b.getSample (c, i); finite = finite && std::isfinite (x) && std::abs (x) <= 1.0;
                if (at + i >= from * sr && at + i < to * sr) { e += x * x; ++n; }
            }
    }
    if (! finite) check (false, "Ausgabe endlich und unter 0 dB");
    return std::sqrt (e / (double) juce::jmax ((juce::int64) 1, n));
}
static double dB (double x) { return 20.0 * std::log10 (x + 1e-9); }

struct Song : juce::AudioPlayHead
{
    double bpm = 120, ppq = 0; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (playing); return i; }
};

int main (int argc, char** argv)
{
    setvbuf (stdout, nullptr, _IONBF, 0);
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".")); out.createDirectory();
    auto own = std::make_unique<NeonForgeProcessor>(); auto& p = *own;
    p.dataFolder = out.getChildFile ("daten"); p.dataFolder.deleteRecursively();
    p.setPlayConfigDetails (0, 2, sr, 480);
    auto plain = [&]                          // ein gleichmaessiger Ton ohne Zufall
    {
        p.setCurrentProgram (0);
        for (auto [id, v] : std::vector<std::pair<const char*, float>> { { "osc1Wave", 3 }, { "osc1Voices", 1 }, { "ampS", 1 }, { "drift", 0 }, { "revMix", 0 }, { "ampR", .05f } }) set (p, id, v);
    };

    // ---- 1) Stopp und Panik: nichts haengt
    for (int kind = 0; kind < 2; ++kind)
    {
        plain(); set (p, "arpOn", 1); set (p, "arpLatch", 1); p.prepareToPlay (sr, 480);
        const double running = play (p, { { 100, on (60) }, { 9000, off (60) } }, 1.0, .5, 1.0);
        if (kind == 0) play (p, { { 0, juce::MidiMessage::allNotesOff (1) } }, .5, 0, .1); else p.reset();
        const double after = play (p, {}, 1.0, .5, 1.0);
        check (running > .01 && after < 1e-4, juce::String (kind == 0 ? "Alle Noten aus" : "reset()") + " beendet den Arp mit Latch");
    }
    {
        plain(); set (p, "chordMode", 1); p.prepareToPlay (sr, 480);
        play (p, { { 100, on (60) } }, .5, 0, .1); p.reset(); check (play (p, {}, .5, .2, .5) < 1e-4, "reset() beendet einen Akkord");
        play (p, { { 100, on (60) }, { 9000, off (60) } }, .3, 0, .1); check (play (p, {}, .5, .3, .5) < 1e-4, "Akkord danach wieder normal");
    }
    for (float hall : { 0.f, 1.f })           // alte Hallfahne darf beim Wiedereinschalten nicht zurueckkommen
    {
        plain(); set (p, "revMode", hall); set (p, "revMix", .9f); p.prepareToPlay (sr, 480);
        play (p, { { 100, on (60) }, { 20000, off (60) } }, .5, 0, .1);
        set (p, "revMix", 0); play (p, {}, 1.0, 0, 1); set (p, "revMix", .9f);
        const double ghost = dB (play (p, {}, .5, 0, .5)); check (ghost < -90, "kein Nachhall von frueher (" + juce::String (ghost, 0) + " dB)");
    }

    // ---- 2) REVERB ganz zu und Wechsel der Hallart aendern die Lautstaerke nicht sprunghaft
    {
        auto level = [&] (float mix, float mode) { plain(); set (p, "revMix", mix); set (p, "revMode", mode); p.prepareToPlay (sr, 480); return dB (play (p, { { 0, on (69) } }, 1.0, .5, 1.0)); };
        const double zero = level (0, 0), tiny = level (.004f, 0), hall = level (.004f, 1);
        printf ("       Pegel: ohne Hall %.2f, Plate %.2f, Concert Hall %.2f dB\n", zero, tiny, hall);
        check (std::abs (zero - tiny) < .4 && std::abs (hall - tiny) < .4, "gleicher Pegel ohne Hall, mit Plate und mit Concert Hall");
    }
    // ---- 3) Projekt aus 1.0.0 (ohne die Kennung) klingt so laut wie damals: 6 dB unter dem neuen Ausgleich
    {
        plain(); juce::MemoryBlock now, old; p.getStateInformation (now);
        auto xml = juce::AudioProcessor::getXmlFromBinary (now.getData(), (int) now.getSize()); xml->removeAttribute ("levelMatch"); juce::AudioProcessor::copyXmlToBinary (*xml, old);
        auto level = [&] (const juce::MemoryBlock& m) { p.setStateInformation (m.getData(), (int) m.getSize()); p.prepareToPlay (sr, 480); return dB (play (p, { { 0, on (69) } }, 1.0, .5, 1.0)); };
        const double a = level (now), b = level (old); check (std::abs (a - b - 6.0) < .15, "Projekt aus 1.0.0 behaelt seinen Pegel");
        juce::MemoryBlock again; p.getStateInformation (again); check (std::abs (level (again) - b) < .15, "und behaelt ihn nach erneutem Speichern");
    }

    // ---- 4) Arp auf dem Raster des Songs, bei jeder Puffergroesse, mit Swing und mitten im Song
    for (int bs : { 32, 441, 1024 })
        for (float swing : { 0.f, .25f })
            for (int late : { 0, 500, 3000 })             // Samples nach dem Schritt gedrueckt
            {
                plain(); set (p, "arpOn", 1); set (p, "arpStart", 1); set (p, "arpSwing", swing); p.prepareToPlay (sr, bs);
                Song song; p.setPlayHead (&song); std::vector<std::array<int, 3>> tap; p.noteTap = &tap;
                const double startPpq = 32.0 - 1000.0 / 24000.0;       // der Takt beginnt bei Sample 1000, 1/16 = 6000 Samples
                juce::AudioBuffer<float> b (2, bs); const int press = 1000 + 6000 * 2 + late;
                for (int at = 0; at < 96000; at += bs)
                {
                    song.ppq = startPpq + at / 24000.0; juce::MidiBuffer m;
                    if (press >= at && press < at + bs) m.addEvent (on (60), press - at);
                    p.processBlock (b, m);
                }
                p.noteTap = nullptr; p.setPlayHead (nullptr);
                int wrong = 0, doubled = 0;
                for (size_t k = 0; k < tap.size(); ++k)
                {
                    const double in = std::fmod (tap[k][0] - 1000.0 + 12000.0, 12000.0), second = 6000.0 * (1 + swing);
                    const double d = std::min ({ std::abs (in), std::abs (in - second), std::abs (in - 12000.0) });
                    if (d > 2.0 && ! (k == 0 && late == 500)) ++wrong;       // knapp zu spaet: der erste Ton kommt sofort, danach Raster
                    if (k > 0 && tap[k][0] - tap[k - 1][0] < 3000) ++doubled;
                }
                const int want = late == 3000 ? 13 : 14;
                if (wrong || doubled || (int) tap.size() != want || (late < 3000 && tap[0][0] - press > 2))
                    check (false, "Arp im Raster: Puffer " + juce::String (bs) + " Swing " + juce::String (swing) + " spaet " + juce::String (late) + ": " + juce::String ((int) tap.size()) + " Toene, daneben " + juce::String (wrong) + ", doppelt " + juce::String (doubled));
            }
    check (ok, "Arp im Raster des Songs");

    // ---- 5) Reglerwerte kommen alle an (eigene Tabelle gegen apvts)
    {
        juce::Random r (7); int bad = 0;
        for (auto* par : p.getParameters()) if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par)) rp->setValueNotifyingHost (r.nextFloat());
        set (p, "master", -20); p.prepareToPlay (sr, 480); play (p, { { 0, on (60) } }, .3, 0, .1);
        for (int i = 0; i < 40; ++i)          // Zufallsklaenge mit wechselnden Puffergroessen, auch groesser als angesagt
        {
            for (auto* par : p.getParameters()) if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par)) rp->setValueNotifyingHost (r.nextFloat());
            play (p, { { 0, on (40 + i) }, { 700, on (52 + i) }, { 4000, off (40 + i) } }, .15, 0, .1, 1 + r.nextInt (3000));
            if (p.getTailLengthSeconds() < 4.0 || p.getTailLengthSeconds() > 30.0) ++bad;
        }
        check (bad == 0, "Zufallsklaenge mit wechselnden Puffergroessen"); p.reset();
    }

    // ---- 6) Rueckgaengig und Wiederholen fuer Regler, Auswahlbox, Schalter und Step
    {
        p.setCurrentProgram (3);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& view = dynamic_cast<NeonForgeEditor&> (*ed).view;
        auto wait = [] (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }; wait (80);
        std::vector<juce::Component*> parts; for (auto* c : view.getChildren()) parts.push_back (c);
        juce::ComboBox* box = nullptr; juce::ToggleButton* arp = nullptr; juce::Slider* knob = nullptr; StepButton* step = nullptr;
        for (auto* c : parts)
        {
            if (auto* b = dynamic_cast<juce::ComboBox*> (c); b && ! box) box = b;                       // osc1Wave
            if (auto* b = dynamic_cast<juce::ToggleButton*> (c); b && b->getButtonText() == "ARP") arp = b;
            if (auto* k = dynamic_cast<Knob*> (c); k && k->label.getText() == "CUTOFF") knob = &k->slider;
            if (auto* s = dynamic_cast<StepButton*> (c); s && ! step) step = s;
        }
        const float wave = get (p, "osc1Wave"), cut = get (p, "fltCutoff");
        while (p.canUndo()) p.undo(); while (p.canRedo()) p.redo(); p.pushUndo(); p.undo();
        box->setSelectedItemIndex (5, juce::sendNotificationSync); arp->setToggleState (true, juce::sendNotificationSync); step->setToggleState (false, juce::sendNotificationSync);
        { juce::Slider::ScopedDragNotification drag (*knob); knob->setValue (500, juce::sendNotificationSync); knob->setValue (700, juce::sendNotificationSync); }
        { juce::Slider::ScopedDragNotification drag (*knob); }                                          // nur angeklickt
        printf ("       Wave %.0f, Arp %.0f, Step %.0f, Cutoff %.1f\n", get (p, "osc1Wave"), get (p, "arpOn"), get (p, "arpStep0"), get (p, "fltCutoff"));
        check (get (p, "osc1Wave") == 5 && get (p, "arpOn") > .5f && get (p, "arpStep0") < .5f && std::abs (get (p, "fltCutoff") - 700) < 2, "Bedienung kommt an");
        p.undo(); check (std::abs (get (p, "fltCutoff") - cut) < 2 && get (p, "arpStep0") < .5f, "Regler zurueck");
        p.undo(); check (get (p, "arpStep0") > .5f && get (p, "arpOn") > .5f, "Step zurueck");
        p.undo(); check (get (p, "arpOn") < .5f && get (p, "osc1Wave") == 5, "Schalter zurueck");
        p.undo(); check (get (p, "osc1Wave") == wave, "Auswahlbox zurueck");
        p.redo(); p.redo(); check (get (p, "osc1Wave") == 5 && get (p, "arpOn") > .5f && get (p, "arpStep0") > .5f, "Wiederholen");
        p.redo(); p.redo(); check (std::abs (get (p, "fltCutoff") - 700) < 2 && ! p.canRedo(), "Wiederholen bis zum Ende");
        p.undo(); p.setCurrentProgram (3); p.pushUndo(); check (! p.canRedo(), "ein neuer Schritt verwirft das Wiederholen");
    }

    for (const auto& d : juce::Desktop::getInstance().getDisplays().displays)
        printf ("       Bildschirm %s, nutzbar %s, Faktor %.2f%s\n", d.totalArea.toString().toRawUTF8(), d.userArea.toString().toRawUTF8(), d.scale, d.isMain ? ", Hauptbildschirm" : "");
    // ---- 7) Fenstergroesse: Inhalt fuellt das Fenster, die Groesse bleibt gespeichert
    {
        auto shot = [&] (juce::Component& c, const juce::String& name)
        { juce::MessageManager::getInstance()->runDispatchLoopUntil (150); auto f = out.getChildFile (name); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (c.createComponentSnapshot (c.getLocalBounds()), os); };
        for (float s : { 0.6f, 1.0f, 1.5f })
        {
            std::unique_ptr<NeonForgeEditor> ed (dynamic_cast<NeonForgeEditor*> (p.createEditor())); ed->setScale (s);
            const auto r = ed->view.getBoundsInParent(); check (std::abs (r.getWidth() - ed->getWidth()) <= 2 && std::abs (r.getHeight() - ed->getHeight()) <= 2, "Inhalt fuellt das Fenster bei " + juce::String (s));
            shot (*ed, "Fenster-" + juce::String (juce::roundToInt (s * 100)) + ".png"); ed.reset();
            check (std::abs (p.loadUiScale() - s) < .01f, "Groesse gespeichert");
        }
        p.saveUiScale (2.0f); { std::unique_ptr<juce::AudioProcessorEditor> e2 (p.createEditor()); e2->setSize (e2->getWidth(), e2->getHeight()); e2->resized(); } check (p.loadUiScale() == 2.0f, "Oeffnen allein aendert die gespeicherte Groesse nicht");
        p.saveUiScale (.75f); std::unique_ptr<NeonForgeEditor> ed (dynamic_cast<NeonForgeEditor*> (p.createEditor())); check (std::abs (ed->scale() - juce::jmin (.75f, ed->largestScale())) < .01f, "Groesse beim Oeffnen uebernommen (" + juce::String (ed->scale()) + ")");
        p.dataFolder.getChildFile ("Fenstergroesse.txt").replaceWithText ("kaputt"); check (p.loadUiScale() == 1.0f, "kaputte Datei schadet nicht");
        ed.reset();
        PresetBrowser br (p); br.setSize (1076, 600); NeonLookAndFeel lnf; br.setLookAndFeel (&lnf); shot (br, "Browser.png"); br.setLookAndFeel (nullptr);
    }

    // ---- 7b) Groove: Beat, Linie und Pump
    {
        for (auto* par : p.getParameters()) par->setValueNotifyingHost (par->getDefaultValue());        // die Zufallsklaenge oben haben alles verstellt
        p.loadBeat (15); set (p, "beatOn", 1); p.setCurrentProgram (5); p.reset(); p.prepareToPlay (sr, 480);
        check (get (p, "beatOn") > .5f, "Beat laeuft beim Preset-Wechsel weiter");
        const int before = p.drums.hits[0].load(); juce::ignoreUnused (before);
        check (play (p, {}, 2.0, 0, 2.0) > .01, "Beat klingt ohne Taste"); set (p, "beatOn", 0);
        for (int bs : { 32, 441, 1024 })
        {
            plain(); p.loadLine (2); set (p, "grooveSwing", 0); set (p, "seqRate", 0); set (p, "seqOn", 1); set (p, "seqPlay", 1); p.prepareToPlay (sr, bs);
            Song song; p.setPlayHead (&song); std::vector<std::array<int, 3>> tap; p.noteTap = &tap; juce::AudioBuffer<float> b (2, bs);
            for (int at = 0; at + bs <= 96000; at += bs) { song.ppq = at / 24000.0; juce::MidiBuffer m; p.processBlock (b, m); }
            p.noteTap = nullptr; p.setPlayHead (nullptr); int off16 = 0; for (auto& t : tap) if (std::abs (t[0] - 6000 * juce::roundToInt (t[0] / 6000.0)) > 1) ++off16;
            check (tap.size() == 12 && off16 == 0, "Linie im Raster, Puffer " + juce::String (bs) + ": " + juce::String ((int) tap.size()) + " Toene");
        }
        set (p, "seqOn", 0); check (play (p, {}, 1.0, .8, 1.0) < 1e-4, "Linie aus: nichts haengt");
        plain(); p.prepareToPlay (sr, 480); set (p, "pumpAmt", 1); set (p, "pumpRate", 0); play (p, { { 0, on (69) } }, 1.0, .5, 1.0);
        juce::AudioBuffer<float> b (2, 480); float lo = 9, hi = 0; for (int i = 0; i < 50; ++i) { juce::MidiBuffer m; p.processBlock (b, m); const float r = b.getRMSLevel (0, 0, 480); lo = juce::jmin (lo, r); hi = juce::jmax (hi, r); }
        check (hi > .02f && lo < .1f * hi, "Pump senkt den Synth im Takt ab"); set (p, "pumpAmt", 0); p.reset();
        const auto f = p.exportBeat (out.getChildFile ("beat.mid")); juce::FileInputStream in (f); juce::MidiFile mf; check (f.existsAsFile() && mf.readFrom (in) && mf.getNumTracks() == 1, "MIDI-Export");
        {   // die Seite im ganzen Fenster, geoeffnet ueber den Knopf im Kopf
            std::unique_ptr<NeonForgeEditor> ed (dynamic_cast<NeonForgeEditor*> (p.createEditor())); bool open = false;
            for (auto* c : ed->view.getChildren()) if (auto* b = dynamic_cast<juce::ToggleButton*> (c); b && b->getButtonText() == "GROOVE") b->onClick();
            for (auto* c : ed->view.getChildren()) if (dynamic_cast<GroovePage*> (c) && c->isVisible()) open = true;
            check (open, "Seite GROOVE oeffnet sich"); p.loadBeat (0); p.loadLine (0); p.undo(); p.undo(); p.redo(); p.redo(); check ((int) get (p, "seqSlide") == groove::maskOf (groove::lines()[0].slide, false), "Rueckgaengig und Wiederholen fuer Muster");
            juce::File big = out.getChildFile ("Groove-Fenster.png"); big.deleteFile(); juce::FileOutputStream o2 (big); juce::PNGImageFormat().writeImageToStream (ed->view.createComponentSnapshot (ed->view.getLocalBounds()), o2);
        }
        // eigenes Preset ohne Beat laesst den laufenden Beat in Ruhe, eines mit Beat bringt seinen mit
        set (p, "beatOn", 0); p.saveUserPreset ("ohne"); set (p, "beatOn", 1); p.loadBeat (3); p.saveUserPreset ("mit"); p.loadBeat (5);
        p.loadUserPreset (p.userPresetFile ("ohne")); check (get (p, "beatOn") > .5f && (int) get (p, "beatKit") == 2, "Beat bleibt bei eigenem Preset ohne Beat");
        p.loadUserPreset (p.userPresetFile ("mit")); check ((int) get (p, "beatKit") == groove::beats()[3].kit - 1, "eigenes Preset bringt seinen Beat mit"); set (p, "beatOn", 0);
        GroovePage g (p); g.setSize (1076, 600); NeonLookAndFeel lnf; g.setLookAndFeel (&lnf); g.refresh();
        juce::File png = out.getChildFile ("Groove.png"); png.deleteFile(); juce::FileOutputStream os (png); juce::PNGImageFormat().writeImageToStream (g.createComponentSnapshot (g.getLocalBounds()), os); g.setLookAndFeel (nullptr);
    }

    // ---- 7c) Patterns, Rolls und Akkorde des Sequencers
    auto record = [&] (double seconds, int bs)      // Noten des Synths, waehrend ein Song mit 120 BPM ab der Eins laeuft
    {
        p.prepareToPlay (sr, bs); Song song; p.setPlayHead (&song); std::vector<std::array<int, 3>> tap; p.noteTap = &tap; juce::AudioBuffer<float> b (2, bs);
        for (int at = 0; at + bs <= (int) (seconds * sr); at += bs) { song.ppq = at / 24000.0; juce::MidiBuffer m; p.processBlock (b, m); }
        p.noteTap = nullptr; p.setPlayHead (nullptr); return tap;
    };
    {
        plain(); p.reset(); for (const char* id : { "beatOn", "pumpAmt", "grooveSwing", "grooveChain", "groovePat" }) set (p, id, 0); set (p, "seqPlay", 1); set (p, "seqRoot", 36);
        p.loadBeat (0); p.loadLine (6); check (p.patternIsEmpty (1) && p.patternIsEmpty (3), "Patterns B und D sind anfangs leer");
        p.setChain (1); check (! p.patternIsEmpty (1) && p.patternIsEmpty (2), "Abfolge A B fuellt nur B"); check (groove::stateOf ((int) get (p, "beatHitB2"), (int) get (p, "beatAccB2"), 15) == groove::stepRoll, "B bekommt einen Fill mit Roll");
        p.undo(); check (p.patternIsEmpty (1) && get (p, "grooveChain") < .5f, "Abfolge ist ein Schritt fuer Rueckgaengig"); p.redo();
        for (int i = 0; i < 16; ++i) set (p, "seqNoteB" + juce::String (i), 5); set (p, "seqOn", 1);
        for (int bs : { 64, 480, 1000 })
        {
            const auto tap = record (8.0, bs); int wrong = 0; for (auto& t : tap) { const bool inB = (t[0] + 5) / 96000 % 2 == 1; if (inB ? t[1] != 41 : t[1] != 36 && t[1] != 48) ++wrong; }
            check (tap.size() == 32 && wrong == 0, "A und B wechseln auf der Eins, Puffer " + juce::String (bs) + ": " + juce::String ((int) tap.size()) + " Toene, falsch " + juce::String (wrong));
        }
        // Akkordfolge i VI III VII ab C: Cm, G#, D#, A#; Toene eng beieinander, jeder Takt mit den richtigen Tonnamen
        set (p, "grooveChain", 0); p.loadKeys (0); check ((int) get (p, "grooveChain") == 3 && (int) get (p, "seqChord") == groove::chordMinor, "Akkordfolge stellt Abfolge und Akkorde ein");
        const auto tap = record (8.0, 480); const std::array<std::vector<int>, 4> want {{ { 0, 3, 7 }, { 8, 0, 3 }, { 3, 7, 10 }, { 10, 2, 5 } }}; int wrong = 0, lo = 127, hi = 0;
        for (auto& t : tap) { const auto& w = want[(size_t) (t[0] / 96000 % 4)]; if (std::find (w.begin(), w.end(), t[1] % 12) == w.end()) ++wrong; lo = juce::jmin (lo, t[1]); hi = juce::jmax (hi, t[1]); }
        check (tap.size() == 5 * 4 * 4 && wrong == 0 && lo >= 43 && hi <= 67, "Akkorde stimmen: " + juce::String ((int) tap.size()) + " Toene von " + juce::String (lo) + " bis " + juce::String (hi) + ", falsch " + juce::String (wrong));
        set (p, "chordMode", 2); check (record (2.0, 480).size() == 20, "CHORD der Hauptseite verdoppelt die Akkorde nicht"); set (p, "chordMode", 0);
        play (p, {}, .5, 0, .1); set (p, "seqChord", 0); play (p, {}, .5, 0, .1); set (p, "seqChord", 1); play (p, {}, .3, 0, .1); set (p, "seqOn", 0); check (play (p, {}, 1.0, .8, 1.0) < 1e-4, "Wechsel zwischen Akkord und Einzelton: nichts haengt");
        { const auto f = p.exportLine (out.getChildFile ("akkorde.mid")); juce::FileInputStream in (f); juce::MidiFile mf; mf.readFrom (in); int n = 0; for (auto* e : *mf.getTrack (0)) n += e->message.isNoteOn(); check (n == 80 && std::abs (mf.getLastTimestamp() - 16 * 960) < 1, "MIDI-Export der ganzen Abfolge: " + juce::String (n) + " Toene"); }
        // Roll: zwei Schlaege im Schritt
        set (p, "grooveChain", 0); set (p, "groovePat", 0); set (p, "grooveSwing", 0); p.clearBeat(); set (p, "beatAcc3", 1 << 4);
        const auto f = p.exportBeat (out.getChildFile ("roll.mid")); juce::FileInputStream in (f); juce::MidiFile mf; mf.readFrom (in); std::vector<double> at; for (auto* e : *mf.getTrack (0)) if (e->message.isNoteOn()) at.push_back (e->message.getTimeStamp());
        check (at.size() == 2 && at[0] == 960 && at[1] == 1080, "Roll sind zwei Schlaege im Abstand von 1/32");
        auto hits = [&] (int bs) { p.prepareToPlay (sr, bs); Song song; p.setPlayHead (&song); const int was = p.beatHits (6); juce::AudioBuffer<float> b (2, bs); for (int t = 0; t + bs <= 96000; t += bs) { song.ppq = t / 24000.0; juce::MidiBuffer m; p.processBlock (b, m); } p.setPlayHead (nullptr); return p.beatHits (6) - was; };
        set (p, "beatOn", 1); for (int bs : { 37, 480, 2000 }) check (hits (bs) == 2, "Roll klingt zweimal, Puffer " + juce::String (bs));
        set (p, "beatMute3", 1); check (hits (480) == 0, "stummes Drum schweigt"); set (p, "beatMute3", 0); set (p, "beatOn", 0);
    }

    // ---- 7d) Seite LIVE und Tape
    {
        auto run = [&] (double seconds, std::function<void (double)> at, bool playing = true)      // Song ab der Eins, at wird je Block mit der Zeit gerufen
        {
            p.prepareToPlay (sr, 240); Song song; song.playing = playing; p.setPlayHead (&song); juce::AudioBuffer<float> all (2, (int) (seconds * sr)), b (2, 240); bool finite = true;
            for (int t = 0; t + 240 <= all.getNumSamples(); t += 240)
            {
                at (t / sr); song.ppq = t / 24000.0; juce::MidiBuffer m; p.processBlock (b, m);
                for (int c = 0; c < 2; ++c) { all.copyFrom (c, t, b, c, 0, 240); for (int i = 0; i < 240; ++i) finite = finite && std::isfinite (b.getSample (c, i)) && std::abs (b.getSample (c, i)) <= 1.0f; }
            }
            p.setPlayHead (nullptr); if (! finite) check (false, "LIVE: Ausgabe endlich und unter 0 dB"); return all;
        };
        auto rms = [] (const juce::AudioBuffer<float>& a, double from, double to) { return (double) a.getRMSLevel (0, (int) (from * sr), (int) ((to - from) * sr)); };
        plain(); p.reset(); for (const char* id : { "seqOn", "pumpAmt", "grooveSwing", "grooveChain", "groovePat", "beatHuman" }) set (p, id, 0);
        p.loadBeat (0); set (p, "grooveSwing", 0); set (p, "beatOn", 1); const auto quiet = [] (double) {};
        const auto dry = run (4.0, quiet);
        auto differs = [&] (const juce::AudioBuffer<float>& a, double from, double to) { double d = 0; for (int i = (int) (from * sr); i < (int) (to * sr); ++i) d = juce::jmax (d, (double) std::abs (a.getSample (0, i) - dry.getSample (0, i))); return d; };
        check (differs (run (4.0, quiet), 0, 4) < 1e-5, "ohne Griffe auf LIVE bleibt der Beat gleich");

        // Repeat 1/4, 60 ms nach der Zwei gedrueckt: danach klingt immer wieder genau dieses Viertel
        auto a = run (4.0, [&] (double t) { set (p, "liveRepeat", t >= .56 && t < 3.0 ? 1 : 0); });
        check (differs (a, 0, .99) < 1e-4, "Repeat laesst das erste Viertel unberuehrt weiterlaufen");
        double gap = 0; for (int i = (int) (1.01 * sr); i < (int) (1.48 * sr); ++i) gap = juce::jmax (gap, (double) std::abs (a.getSample (0, i + 24000) - a.getSample (0, i)));
        check (gap < .02 && rms (a, 1.0, 1.5) > .01, "Repeat wiederholt im Takt (Abweichung " + juce::String (gap, 4) + ")"); check (differs (a, 3.6, 4.0) < .02, "nach dem Loslassen laeuft der Song normal weiter");

        a = run (4.0, [&] (double t) { set (p, "liveStop", t >= 1.0 && t < 3.0 ? 1 : 0); });
        check (rms (a, 1.8, 2.9) < 1e-3 && rms (a, 1.0, 1.3) > .005 && differs (a, 3.6, 4.0) < .02, "Tape Stop kommt zum Stehen und springt zurueck");

        plain(); set (p, "beatOn", 0); set (p, "osc1Wave", 0); p.prepareToPlay (sr, 480);
        auto tone = [&] (int note, const char* id, float v) { set (p, id, v); p.prepareToPlay (sr, 480); const double r = dB (play (p, { { 0, on (note) } }, 1.0, .5, 1.0)); set (p, id, 0); return r; };
        set (p, "osc1Wave", 3); const double low = tone (36, "liveFilter", 0), high = tone (96, "liveFilter", 0);
        check (tone (36, "liveFilter", 1) < low - 40 && tone (96, "liveFilter", -1) < high - 40, "DJ-Filter nimmt Bass und Hoehen weg"); check (std::abs (tone (96, "liveFilter", .3f) - high) < 1.0 && std::abs (tone (36, "liveFilter", -.3f) - low) < 1.0, "und laesst die andere Seite stehen");

        // Build-up ueber zwei Takte: Drop genau auf der Eins, auch wenn man mitten im Takt drueckt
        set (p, "beatOn", 1); double endAt = 0; a = run (8.0, [&] (double t) { if (t >= .7 && t < .71) set (p, "liveRise", 1); if (endAt == 0 && p.performer.progress.load() > 1.5f) { endAt = t; set (p, "liveRise", 0); } });
        const auto plainBeat = run (8.0, quiet); double after = 0; for (int i = (int) (4.05 * sr); i < (int) (5.0 * sr); ++i) after = juce::jmax (after, (double) std::abs (a.getSample (0, i) - plainBeat.getSample (0, i)));
        check (std::abs (endAt - 4.0) < .011, "Build-up endet auf der Eins (" + juce::String (endAt, 3) + " s)"); check (after < .03, "nach dem Drop klingt der Beat wieder voll (" + juce::String (after, 3) + ")");
        set (p, "liveBuild", 1); set (p, "beatOn", 0); check (rms (run (2.0, quiet), 1, 2) > .005 && rms (run (2.0, quiet, false), 1, 2) < 1e-5, "Rauschen des Build-ups klingt, solange der Song laeuft"); p.drop(); check (get (p, "liveBuild") < .01f, "DROP stellt zurueck");
        set (p, "liveRepeat", 2); set (p, "liveFilter", .4f); set (p, "liveStop", 1); juce::MemoryBlock st; p.getStateInformation (st); p.setStateInformation (st.getData(), (int) st.getSize());
        check (get (p, "liveRepeat") < .5f && get (p, "liveStop") < .5f && get (p, "liveFilter") > .39f, "gehaltene Pads kommen nicht ins Projekt"); p.setCurrentProgram (4); check (get (p, "liveFilter") > .39f, "Filter bleibt beim Preset-Wechsel"); p.drop();

        // Tape: laut genug, still ohne Ton, Tonhoehe schwankt
        plain(); const double clean = tone (60, "tapeAge", 0);
        for (float v : { .3f, .6f, 1.0f }) { const double d = tone (60, "tapeAge", v) - clean; printf ("       AGE %.1f: %.1f dB\n", v, d); check (std::abs (d) < 7.0, "AGE haelt die Lautstaerke"); }
        set (p, "tapeNoise", 1); set (p, "tapeAge", .5f); p.prepareToPlay (sr, 480); check (play (p, {}, 1.0, 0, 1.0) < 1e-6, "Tape rauscht nicht in Stille");
        play (p, { { 0, on (60) }, { 24000, off (60) } }, 1.0, 0, 1); check (play (p, {}, 9.0, 8.0, 9.0) < 1e-5, "Tape verstummt nach dem Ton"); set (p, "tapeNoise", 0); set (p, "tapeAge", 0);
        set (p, "tapeWow", .5f); a = run (4.0, quiet); p.prepareToPlay (sr, 480); std::vector<double> crossings; { juce::AudioBuffer<float> b (2, 480); float last = 0; for (int t = 0; t < 192000; t += 480) { juce::MidiBuffer m; if (t == 0) m.addEvent (on (69), 0); p.processBlock (b, m); for (int i = 0; i < 480; ++i) { const float x = b.getSample (0, i); if (last <= 0 && x > 0) crossings.push_back (t + i - x / (x - last)); last = x; } } }
        double lo = 1e9, hi = 0; for (size_t i = 100; i + 40 < crossings.size(); i += 10) { const double f = 40 * sr / (crossings[i + 40] - crossings[i]); lo = juce::jmin (lo, f); hi = juce::jmax (hi, f); }
        const double cents = 1200 * std::log2 (hi / lo); check (cents > 5 && cents < 60, "WOBBLE bei 50 %: " + juce::String (cents, 0) + " Cent Spanne"); set (p, "tapeWow", 0);
        for (int i = 0; i < 4; ++i)           // alles auf einmal, wechselnde Puffer
        { juce::Random r (i); for (auto id : { "liveFilter", "liveReso", "liveBuild", "liveRepeat", "liveStop", "liveRise", "tapeAge", "tapeWow", "tapeNoise", "beatOn", "seqOn", "seqChord" }) p.apvts.getParameter (id)->setValueNotifyingHost (r.nextFloat()); play (p, { { 0, on (50) } }, 1.0, 0, 1, 1 + r.nextInt (3000)); }
        p.drop(); for (auto id : { "beatOn", "seqOn", "tapeAge", "tapeWow", "tapeNoise" }) set (p, id, 0);
    }
    // ---- 7e) Seite SOUND: Filter und Effekte je Drum und fuer den Synth
    {
        auto pad = [&] (int v, float x, int k = 0) { set (p, drum::padId (v, k), x); };
        auto resetPads = [&] { for (int i = 0; i < drum::numPads; ++i) p.resetPad (i); };
        auto hit = [&] (int key, double seconds, int bs = 480)
        {
            p.prepareToPlay (sr, bs); juce::AudioBuffer<float> all (2, (int) (seconds * sr)), b (2, bs); all.clear(); bool finite = true;
            for (int t = 0; t + bs <= all.getNumSamples(); t += bs)
            { juce::MidiBuffer m; if (t == 0) m.addEvent (on (key), 0); p.processBlock (b, m); for (int c = 0; c < 2; ++c) { all.copyFrom (c, t, b, c, 0, bs); for (int i = 0; i < bs; ++i) finite = finite && std::isfinite (b.getSample (c, i)); } }
            if (! finite) check (false, "SOUND: Ausgabe endlich"); return all;
        };
        auto level = [] (const juce::AudioBuffer<float>& a, double from, double to, int c = 0) { return juce::Decibels::gainToDecibels ((double) a.getRMSLevel (c, (int) (from * sr), (int) ((to - from) * sr)), -150.0); };
        auto same = [] (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b) { double d = 0; for (int i = 0; i < juce::jmin (a.getNumSamples(), b.getNumSamples()); ++i) d = juce::jmax (d, (double) std::abs (a.getSample (0, i) - b.getSample (0, i))); return d; };
        auto top = [] (const juce::AudioBuffer<float>& a) { double hi = 0, all = 1e-12; float last = 0; for (int i = 0; i < a.getNumSamples(); ++i) { const float x = a.getSample (0, i); hi += (x - last) * (x - last); all += x * x; last = x; } return hi / all; };      // Anteil der Hoehen
        plain(); p.reset(); resetPads(); for (auto id : { "beatOn", "seqOn" }) set (p, id, 0); set (p, "drumKit", 1);
        const auto kick = hit (36, 1.0), snare = hit (38, 1.0); check (same (hit (36, 1.0), kick) < 1e-6, "Drums sind wiederholbar");
        pad (drum::pFilter, 1, 2); pad (drum::pCut, 500, 2); check (top (hit (38, 1.0)) < .2 * top (snare), "Filter der Snare nimmt Hoehen"); check (same (hit (36, 1.0), kick) < 1e-6 && ! p.padIsEdited (0) && p.padIsEdited (2), "die Kick bleibt dabei unveraendert");
        pad (drum::pFilter, 2); pad (drum::pCut, 3000); check (level (hit (36, 1.0), 0, .4) < level (kick, 0, .4) - 15, "Hochpass der Kick nimmt den Bass"); resetPads(); check (same (hit (38, 1.0), snare) < 1e-6, "RESET stellt den Klang her");
        for (int v = 1; v <= 4; ++v) for (float r : { 0.f, 1.f }) for (float e : { -1.f, 1.f }) { pad (drum::pFilter, (float) v, 2); pad (drum::pReso, r, 2); pad (drum::pEnv, e, 2); const auto a = hit (38, .5); check (level (a, 0, .2) > -70 && a.getMagnitude (0, a.getNumSamples()) <= 1.0f, "Drum-Filter " + juce::String (v) + " Reso " + juce::String (r, 0) + " Env " + juce::String (e, 0) + ": " + juce::String (level (a, 0, .2), 1) + " dB"); }
        resetPads(); for (int v : { drum::pDrive, drum::pCrush }) { pad (v, .7f, 2); const auto a = hit (38, .5); check (same (a, snare) > .02 && std::abs (level (a, 0, .1) - level (snare, 0, .1)) < 7, juce::String (drum::padKey (v)) + ": " + juce::String (level (a, 0, .1) - level (snare, 0, .1), 1) + " dB"); resetPads(); }
        pad (drum::pEcho, 1, 2); set (p, "tempo", 120); { const auto a = hit (38, 2.0); check (level (a, .37, .45) > level (snare, .37, .45) + 15 && level (a, .37, .45, 1) < level (a, .37, .45) - 6 && level (a, .745, .83, 1) > -60, "Echo im Takt, links und rechts im Wechsel"); }
        resetPads(); pad (drum::pSpace, 1, 2); { const auto a = hit (38, 14.0); check (level (a, .6, .9) > level (snare, .6, .9) + 20, "Hall eines Drums"); check (level (a, 13, 14) < -90, "Echo und Hall verstummen: " + juce::String (level (a, 13, 14), 0) + " dB"); }
        resetPads(); pad (drum::pPan, 1, 0); { const auto a = hit (36, .5); check (level (a, 0, .3, 1) > level (a, 0, .3) + 30, "Pan"); }
        resetPads(); pad (drum::pTune, 12, 0); pad (drum::pDecay, 1, 0); check (level (hit (36, 1.0), .5, .8) > level (kick, .5, .8) + 10, "Decay"); resetPads(); pad (drum::pKit, 2, 0); check (same (hit (36, 1.0), kick) > .05, "Klang aus einem anderen Kit");
        p.setCurrentProgram (4); check (get (p, "padKit0") > 1.5f, "eigene Drum-Regler bleiben beim Preset-Wechsel"); resetPads();
        set (p, "drumKit", 0); p.prepareToPlay (sr, 480); p.editPad (3, true); check (play (p, {}, .3, 0, .3) > 1e-3, "HEAR spielt das Drum auch ohne Drum-Kit");

        plain(); set (p, "osc1Wave", 0); auto synth = [&] (int key = 48) { return hit (key, 1.0); }; const auto dry = synth();
        for (int v = 1; v <= 6; ++v) for (float r : { 0.f, .5f, 1.f }) for (float c : { 30.f, 1000.f, 16000.f })
        {
            set (p, "flt2Type", (float) v); set (p, "flt2Reso", r); set (p, "flt2Cut", c); const auto a = synth(); const double g = level (a, .2, 1) - level (dry, .2, 1);
            if (c > 900 && c < 1100) check (g > -22 && g < 8 && same (a, dry) > .01, "Filter 2 Art " + juce::String (v) + " Reso " + juce::String (r, 1) + ": " + juce::String (g, 1) + " dB"); else if (g > 12) check (false, "Filter 2 zu laut: Art " + juce::String (v) + " bei " + juce::String (c) + ": " + juce::String (g, 1) + " dB");
        }
        set (p, "flt2Type", 1); set (p, "flt2Cut", 500); set (p, "flt2Reso", .3f); set (p, "flt2Wob", 1); { const auto a = synth(); double lo = 99, hi = -199; for (int i = 4; i < 19; ++i) { const double l = level (a, i * .05, i * .05 + .05); lo = juce::jmin (lo, l); hi = juce::jmax (hi, l); } check (hi - lo > 3, "WOBBLE bewegt den Filter um " + juce::String (hi - lo, 1) + " dB"); }
        set (p, "flt2Wob", 0); set (p, "flt2Type", 0); 
        for (auto id : { "fxGrit", "fxFlange", "fxPan", "fxAir" }) { set (p, id, .8f); const auto a = synth(); const double g = level (a, .2, 1) - level (dry, .2, 1); check (same (a, dry) > .005 && std::abs (g) < 6, juce::String (id) + ": " + juce::String (g, 1) + " dB"); set (p, id, 0); }
        set (p, "fxGrit", .8f); { const auto a = hit (24, 1.0); set (p, "osc1Wave", 3); const auto low = hit (36, 1.0); set (p, "fxGrit", 0); const auto clean = hit (36, 1.0); check (std::abs (level (low, .2, 1) - level (clean, .2, 1)) < 1.5, "GRIT laesst tiefen Bass stehen"); }
        set (p, "osc1Wave", 0); set (p, "osc1Voices", 7); set (p, "osc1Spread", 1); { auto apart = [&] (const juce::AudioBuffer<float>& a) { double d = 0; float lp = 0; for (int i = 9600; i < a.getNumSamples(); ++i) { lp += (a.getSample (0, i) - a.getSample (1, i) - lp) * .01f; d += lp * lp; } return d; }; const double wide = apart (hit (28, 1.0)); set (p, "fxMono", 1); check (apart (hit (28, 1.0)) < .6 * wide, "MONO BASS rueckt die Tiefen zusammen"); set (p, "fxMono", 0); }
        plain(); set (p, "osc1Wave", (float) pianoWave); const auto pno = hit (60, 3.0);
        for (auto id : { "pnoHammer", "pnoRing", "pnoBody", "pnoMetal" }) { set (p, id, 1); const auto a = hit (60, 3.0); check (same (a, pno) > .01 && std::abs (level (a, .05, .5) - level (pno, .05, .5)) < 5, juce::String (id) + ": " + juce::String (level (a, .05, .5) - level (pno, .05, .5), 1) + " dB"); if (juce::String (id) == "pnoRing") check (level (a, 2, 3) > level (pno, 2, 3) + 3, "RING laesst die Saiten laenger klingen"); set (p, id, 0); }
        for (int i = 0; i < 6; ++i)           // alles auf einmal, wechselnde Puffer
        { juce::Random r (100 + i); for (auto* par : p.getParameters()) if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (par); rp->paramID.startsWith ("pad") || rp->paramID.startsWith ("flt2") || rp->paramID.startsWith ("fx") || rp->paramID.startsWith ("pno") || rp->paramID == "drumKit") rp->setValueNotifyingHost (r.nextFloat()); play (p, { { 0, on (36 + i) }, { 9000, on (38) }, { 20000, on (46) } }, 1.0, 0, 1, 1 + r.nextInt (3000)); }
        resetPads(); plain(); set (p, "drumKit", 0);
        std::unique_ptr<NeonForgeEditor> ed (dynamic_cast<NeonForgeEditor*> (p.createEditor())); SoundPage* page = nullptr;
        for (auto* c : ed->view.getChildren()) if (auto* g = dynamic_cast<GroovePage*> (c)) g->beat.onEdit (3);
        for (auto* c : ed->view.getChildren()) if (auto* s = dynamic_cast<SoundPage*> (c); s && s->isVisible()) page = s;
        check (page != nullptr && page->selected() == 3, "Klick auf den Namen in GROOVE oeffnet SOUND mit diesem Drum");
        pad (drum::pFilter, 3, 3); pad (drum::pSpace, .4f, 3); set (p, "osc1Wave", (float) pianoWave); set (p, "flt2Type", 6); if (page) page->refresh();
        juce::File f = out.getChildFile ("Sound-Fenster.png"); f.deleteFile(); { juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->view.createComponentSnapshot (ed->view.getLocalBounds()), os); }
        resetPads(); plain();
    }
    {   // schnell zwischen den Seiten wechseln: danach liegt die Seite wieder genau an ihrem Platz
        std::unique_ptr<NeonForgeEditor> ed (dynamic_cast<NeonForgeEditor*> (p.createEditor())); LivePage* page = nullptr;
        for (auto* c : ed->view.getChildren()) if (auto* l = dynamic_cast<LivePage*> (c)) page = l;
        const auto home = page != nullptr ? page->getBounds() : juce::Rectangle<int>();
        ed->addToDesktop (0); ed->setVisible (true);
        auto press = [&] (const char* name) { for (auto* c : ed->view.getChildren()) if (auto* b = dynamic_cast<juce::ToggleButton*> (c); b && b->getButtonText() == name) { b->onClick(); return; } };
        for (int k = 0; k < 6; ++k) { press ("LIVE"); juce::MessageManager::getInstance()->runDispatchLoopUntil (30); press ("SOUND"); juce::MessageManager::getInstance()->runDispatchLoopUntil (30); }
        press ("LIVE"); juce::MessageManager::getInstance()->runDispatchLoopUntil (600);
        check (page != nullptr && ! home.isEmpty() && page->isVisible() && page->getBounds() == home, "Seite verrutscht bei schnellem Wechsel");
    }
    {
        std::unique_ptr<NeonForgeEditor> ed (dynamic_cast<NeonForgeEditor*> (p.createEditor())); LivePage* page = nullptr;
        for (auto* c : ed->view.getChildren()) if (auto* b = dynamic_cast<juce::ToggleButton*> (c); b && b->getButtonText() == "LIVE") b->onClick();
        for (auto* c : ed->view.getChildren()) if (auto* l = dynamic_cast<LivePage*> (c); l && l->isVisible()) page = l;
        check (page != nullptr, "Seite LIVE oeffnet sich"); set (p, "liveFilter", -.35f); set (p, "liveRepeat", 3); set (p, "beatMute1", 1); if (page) page->refresh();
        auto save = [&] (const char* name) { juce::File f = out.getChildFile (name); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (ed->view.createComponentSnapshot (ed->view.getLocalBounds()), os); };
        save ("Live-Fenster.png"); p.drop(); set (p, "beatMute1", 0);
        for (auto* c : ed->view.getChildren()) if (auto* b = dynamic_cast<juce::ToggleButton*> (c); b && b->getButtonText() == "GROOVE") b->onClick();
        p.selectPattern (0); p.loadBeat (2); p.loadKeys (3); p.selectPattern (3); p.copyPattern (3, true); for (auto* c : ed->view.getChildren()) if (auto* g = dynamic_cast<GroovePage*> (c)) g->refresh();
        save ("Akkorde-Fenster.png"); p.selectPattern (0); set (p, "grooveChain", 0); set (p, "seqChord", 0);
    }

    // ---- 8) das fertige VST3 wie in einem Host
    if (argc > 2)
    {
        juce::VST3PluginFormat format; juce::OwnedArray<juce::PluginDescription> found; format.findAllTypesForFile (found, juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]).getFullPathName());
        check (found.size() == 1 && found[0]->isInstrument, "VST3 wird als Instrument erkannt");
        if (found.isEmpty()) return 1;
        juce::String error; juce::AudioPluginFormatManager fm; fm.addFormat (new juce::VST3PluginFormat());
        auto make = [&] { auto x = fm.createPluginInstance (*found[0], sr, 512, error); check (x != nullptr, "VST3 laden " + error); return x; };
        auto a = make(); if (a == nullptr) return 1;
        a->enableAllBuses(); a->setPlayConfigDetails (0, 2, sr, 512); a->prepareToPlay (sr, 512);
        int silentOnes = 0; const int programs = a->getNumPrograms();
        for (int i = 0; i < programs; i += 17) { a->setCurrentProgram (i); juce::MessageManager::getInstance()->runDispatchLoopUntil (30); if (play (*a, { { 0, on (48) }, { 0, on (60) }, { 24000, off (48) }, { 24000, off (60) } }, 1.0, 0, 1, 512) < .001) ++silentOnes; }
        check (programs > 280 && silentOnes == 0, "Presets im VST3 klingen (" + juce::String (programs) + ")");
        for (int bs : { 1, 7, 64, 333, 512 }) play (*a, { { 0, on (52) }, { 3000, off (52) } }, .2, 0, .1, bs);
        juce::MemoryBlock st; a->getStateInformation (st); auto c = make();
        c->setPlayConfigDetails (0, 2, sr, 512); c->prepareToPlay (sr, 512); c->setStateInformation (st.getData(), (int) st.getSize());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (100); int differ = 0;
        for (int i = 0; i < a->getParameters().size(); ++i) if (std::abs (a->getParameters()[i]->getValue() - c->getParameters()[i]->getValue()) > .001f) ++differ;
        check (differ == 0, "zweite Instanz uebernimmt das Projekt (" + juce::String (differ) + " Abweichungen)");
        for (double rate : { 44100.0, 96000.0, 192000.0 }) { a->releaseResources(); a->setPlayConfigDetails (0, 2, rate, 512); a->prepareToPlay (rate, 512); check (play (*a, { { 0, on (57) } }, .4, 0, .4, 512) > .001, "Abtastrate " + juce::String (rate)); a->reset(); }
        {   // Beat folgt dem Song im VST3: wechselnde Puffer, krummes Tempo, Schleife; Anhalten stoppt ihn
            auto host = make(); host->enableAllBuses(); host->setPlayConfigDetails (0, 2, sr, 512); host->prepareToPlay (sr, 512);
            auto put = [&] (const juce::String& name, float v) { for (auto* q : host->getParameters()) if (q->getName (64) == name) { q->setValue (v); return; } check (false, "Regler im VST3 fehlt: " + name); };
            put ("Beat On", 1); put ("Groove Swing", 0); put ("Beat Decay", .15f);
            for (int t = 1; t < groove::numTracks; ++t) put (juce::String ("Beat ") + groove::tracks()[(size_t) t].name + " Level", 0);
            Song song; song.bpm = 127.3; host->setPlayHead (&song); const double perSample = song.bpm / 60.0 / sr;
            juce::Random r (3); std::vector<double> hitAt; double quiet = 0, position = 0; bool looped = false; float last = 0;
            for (juce::int64 done = 0; done < (juce::int64) (8 * sr);)
            {
                const int n = 1 + r.nextInt (512); juce::AudioBuffer<float> b (2, n); juce::MidiBuffer m; song.ppq = position; host->processBlock (b, m);
                for (int i = 0; i < n; ++i)
                {
                    const float x = std::abs (b.getSample (0, i)); quiet = x < .02f ? quiet + 1 : 0;
                    if (x >= .02f && last >= 2400) hitAt.push_back (position + perSample * i);
                    last = (float) quiet;
                }
                position += perSample * n; done += n; if (! looped && position >= 8.0) { position -= 4.0; looped = true; }
            }
            double least = 9, most = -9; for (double h : hitAt) { const double d = (h - std::round (h)) / perSample / sr * 1000.0; least = juce::jmin (least, d); most = juce::jmax (most, d); }
            printf ("       Beat im VST3: %d Kicks, Lage %.2f bis %.2f ms nach dem Schlag\n", (int) hitAt.size(), least, most);
            check (hitAt.size() >= 16 && hitAt.size() <= 18 && most - least < 1.5 && std::abs (least) < 5.0, "Beat im VST3 folgt dem Song samt Schleife");
            song.playing = false; play (*host, {}, 2.0, 0, 1, 512); check (play (*host, {}, 2.0, 0, 2, 512) < 1e-4, "Beat haelt mit dem Song an"); host->setPlayHead (nullptr);
        }
        for (int i = 0; i < 5; ++i)            // Fenster mehrmals oeffnen, waehrend es klingt
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (a->createEditor()); check (ed != nullptr && ed->getWidth() > 400, "Fenster im Host");
            if (ed) { ed->addToDesktop (0); ed->setVisible (true); play (*a, { { 0, on (60) } }, .1, 0, .1, 512); juce::MessageManager::getInstance()->runDispatchLoopUntil (150); }
        }
    }
    printf ("%s\n", ok ? "ALLES OK" : "FEHLER");
    return ok ? 0 : 1;
}
