// Prueft Verhalten, das man beim Spielen im Host merkt: Stopp und Panik, Hall-Pegel, alte Projekte, Raster des Arpeggiators,
// Rueckgaengig, Fenstergroesse. Mit einem Pfad zum fertigen VST3 zusaetzlich das Plugin selbst, geladen wie in einem Host.
//   NeonForgeBehaviourTest <Ausgabeordner> [NeonForge.vst3]
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "PresetBrowser.h"
#include "GroovePage.h"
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
        for (const char* id : { "beatOn", "seqOn", "pumpAmt" }) set (p, id, 0);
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
