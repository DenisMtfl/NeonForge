#!/bin/bash
# Baut die Browser-Fassung nach dist-web/. Braucht cmake, python3 und das Emscripten SDK (EMSDK oder .tools/emsdk).
set -euo pipefail
cd "$(dirname "$0")/.."
source "${EMSDK:-$PWD/.tools/emsdk}/emsdk_env.sh" > /dev/null 2>&1
[ -d JUCE ] || git clone --depth 1 --branch 8.0.4 https://github.com/juce-framework/JUCE.git JUCE
python3 browser/patch_juce.py JUCE
embuilder build freetype > /dev/null 2>&1
emcmake cmake -S browser -B build/web -DCMAKE_BUILD_TYPE=Release > /dev/null
cmake --build build/web -j "$(getconf _NPROCESSORS_ONLN)" --target "${1:-neonforge}"
[ "${1:-neonforge}" = neonforge ] || exit 0
mkdir -p dist-web
cp -R browser/page/. dist-web/
cp build/web/neonforge.js build/web/neonforge.wasm dist-web/
{ cat browser/page/worklet-shim.js build/web/neonforge.js; echo; cat browser/page/worklet.js; } > dist-web/neonforge-worklet.js
rm dist-web/worklet.js dist-web/worklet-shim.js
echo "Fertig: dist-web/ ($(du -sh dist-web | cut -f1))"
# Fertige Seite fuer GitHub Pages (Branch main, Ordner docs). docs/screenshots gehoert zur README und bleibt unberuehrt.
if [ "${PAGES:-0}" = 1 ]; then cp -R dist-web/. docs/; touch docs/.nojekyll; echo "Nach docs/ kopiert"; fi
