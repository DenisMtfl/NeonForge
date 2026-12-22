# NeonForge im Browser

Das ganze Plugin, Klang und Oberfläche, als WebAssembly. Es wird derselbe Quelltext aus `Source/` übersetzt wie für VST3 und AU,
neue Presets und Regler erscheinen also nach dem nächsten Bauen von selbst.

- **Bauen:** `browser/build.sh` (braucht cmake, python3 und das Emscripten SDK in `.tools/emsdk` oder unter `$EMSDK`; geprüft mit 7.0.5). Ergebnis: `dist-web/`.
  JUCE 8.0.4 liegt in `JUCE/` und wird dabei durch `patch_juce.py` angepasst. Die Änderungen wirken nur unter Emscripten.
- **Starten:** `NeonForge im Browser starten.command` doppelklicken, dann läuft es auf http://localhost:8765.
- **Für GitHub Pages:** `PAGES=1 browser/build.sh` legt die fertige Seite nach `docs/`, danach committen.
- **Klang prüfen:** `browser/build.sh audit`, danach `node build/web/audit.js presets 0 1` und mit der Ausgabe von `NeonForgeSoundAudit presets 0 1` vergleichen.

## Aufbau
Dieselbe `neonforge.wasm` läuft zweimal: auf der Seite mit der Oberfläche, im AudioWorklet mit dem Klang. `bridge.cpp` enthält die Einstiege,
`native/` ersetzt die Teile von JUCE, die sonst X11, ALSA oder Threads brauchen, `page/` ist die Webseite. `dist-web/` besteht nur aus
statischen Dateien und braucht keine besonderen Server-Einstellungen, beim Veröffentlichen nur https.

Eigene Presets und Favoriten liegen im Speicher des jeweiligen Browsers (IndexedDB). MIDI-Geräte brauchen einen Browser mit Web MIDI.
Schrift: Noto Sans (SIL Open Font License, `page/fonts/OFL.txt`). JUCE steht unter AGPLv3 oder einer JUCE-Lizenz, das gilt auch für eine öffentliche Seite.
