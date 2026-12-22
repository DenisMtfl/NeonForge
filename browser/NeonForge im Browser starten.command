#!/bin/bash
# Doppelklick: startet NeonForge lokal auf diesem Mac und oeffnet den Browser. Nichts davon ist im Internet erreichbar.
cd "$(dirname "$0")/../dist-web" || { echo "Erst browser/build.sh ausfuehren."; exit 1; }
URL=http://localhost:8765
if curl -s "$URL" | grep -q NeonForge; then open "$URL"; exit; fi
(sleep 1; open "$URL") &
echo "NeonForge laeuft auf $URL. Dieses Fenster offen lassen, zum Beenden schliessen."
exec python3 -m http.server 8765 --bind 127.0.0.1 > /dev/null 2>&1
