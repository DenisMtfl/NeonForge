# NeonForge – Supersaw Workstation Synth (VST3)

## Features
- 2 Oszillatoren (Saw/Square/Triangle/Sine 12 Wavetables mit WAVE-Regler und ein synthetisches Klavier) mit bis zu 9 Unison-Stimmen, Detune & Stereo-Breite
- Sub-Oszillator, Noise, Glide
- Ladder-Filter (LP/HP/BP, 12/24 dB) mit Drive, Hüllkurve, Keytracking, LFO
- Arpeggiator (Up/Down/Up-Down/Random, 1–4 Oktaven, tempo-synchron)
- Trance Gate mit 16 klickbaren Steps (tempo-synchron)
- Spielweisen Poly, Mono und Legato (mit Glide)
- FM, Ringmodulation, Pulsbreite, Tonhöhen-Hüllkurve, LFO mit 5 Wellenformen
- FX: Distortion, Chorus, Phaser, Bitcrusher, EQ, Kompressor, Ping-Pong-Delay (synchron), Reverb
- Seite MATRIX: 8 freie Modulationswege (12 Quellen, 19 Ziele), 4 Macros, zweiter LFO, Mod-Hüllkurve,
  Anschlag auf Lautstärke und Filter, analoge Drift; beide LFOs frei oder im Songtempo
- Spielt ausdrucksvoll: Anschlagstärke, Mod-Rad und Aftertouch (auch polyphon) formen den Klang
- Hörprobe: Beim Auswählen eines Presets spielt NeonForge ein paar Töne (im Browser abschaltbar)
- Preset-Browser mit Suche, Kategorien, Favoriten und eigenen Presets (Klick auf den Preset-Namen), dazu
  VARIATION (Klang zufällig abwandeln) und ZURÜCK (Schritte rückgängig machen)
- Stimmen in doppelter, Verzerrung in vierfacher Abtastrate; Plattenhall, Konzertsaal, Limiter am Ausgang
- Seite DRUMS: synthetische Drum-Maschine mit 8 Kits und 24 Klängen ab C2 (Kick, Snare, Clap, Hats, Toms, Percussion),
  klickbare Pads, TUNE, DECAY, PUNCH, TONE, CRUNCH und Pegel je Gruppe. Neben dem Kit lässt sich ein einzelner Klang
  wählen, den dann alle Tasten in ihrer Tonhöhe spielen. Solange ein Kit gewählt ist, schweigt der Synth
- 289 Werks-Presets (dabei Techno, House, Melodic House, Tech House, Soft House, Glitch Hop, Future Bass, Lo-Fi, Piano und Drums), alles berechnet, keine Aufnahmen
- 24-stimmig polyphon, Oszilloskop und Pegelanzeige

Die frühere Fassung mit Orchester, General MIDI und Instrumenten liegt im Ordner
`NeonForge-Sicherung-mit-Orchester-2026-12-21`. Der Ordner `web` gehört zu dieser früheren Fassung
und lässt sich mit dem jetzigen Quelltext nicht mehr neu bauen.

## Für Windows bauen (FL Studio)
1. Installiere Visual Studio 2022 (Workload „Desktopentwicklung mit C++“), CMake und Git.
2. Öffne im Projektordner eine Eingabeaufforderung:
   ```
   git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git JUCE
   cmake -B build
   cmake --build build --config Release --target NeonForge_VST3 NeonForge_Standalone
   ```
3. Kopiere `build\NeonForge_artefacts\Release\VST3\NeonForge.vst3` nach
   `C:\Program Files\Common Files\VST3\`
4. In FL Studio: Options → Manage plugins → Find plugins → NeonForge erscheint unter „Generators“.

Ohne eigene Tools: Lade das Projekt in ein GitHub-Repository hoch. Der Workflow in
`.github/workflows/build.yml` baut die Windows- und Mac-Version automatisch. Die fertige
`.vst3` findest du danach unter „Actions“ → Artifacts.

## Standalone-App (ohne DAW)
- Windows: `NeonForge.exe` starten. Mac: `NeonForge.app` öffnen (beim ersten Mal Rechtsklick → Öffnen, weil die App nicht signiert ist).
- **MIDI:** Angeschlossene MIDI-Keyboards und -Controller werden automatisch verbunden, auch wenn du sie
  erst später einsteckst. Oben unter dem Preset-Menü steht, welches Gerät verbunden ist.
  Bitte MIDI-Geräte NICHT zusätzlich unter „Options → Audio/MIDI Settings“ aktivieren, sonst kommt jede Note doppelt an.
- Ohne MIDI-Gerät: Klaviatur unten mit der Maus spielen oder die PC-Tasten A W S E D F T G Y H U J K (Z/X = Oktave runter/hoch).
- Unter „Options → Audio/MIDI Settings“ wählst du die Soundkarte (unter Windows am besten ASIO bzw. die WASAPI-Variante mit kleiner Puffergröße).

## Lizenz-Hinweis
JUCE ist unter AGPLv3 frei verfügbar. Für einen kommerziellen Closed-Source-Verkauf
brauchst du eine JUCE-Lizenz.
