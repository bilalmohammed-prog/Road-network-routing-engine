#!/usr/bin/env bash
# Builds the public demo, a static site that runs the engine in the browser.
#   scripts/build_site.sh berlin
# Needs data/<region>.graph and .ch, and Emscripten's emcmake in PATH.
set -euo pipefail
cd "$(dirname "$0")/.."
region="${1:?usage: $0 <region>}"

emcmake cmake -S . -B build/wasm -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/wasm

mkdir -p site/data
cp web/index.html web/style.css web/app.js wasm/engine.js \
   build/wasm/wasm/routing.js build/wasm/wasm/routing.wasm site/
sed -i 's|  <script src="engine.js">|  <script src="routing.js"></script>\n&|' site/index.html
# -n leaves out the timestamp, so unchanged data gives an unchanged file.
gzip -9 -n -c "data/$region.graph" > site/data/network.graph.gz
gzip -9 -n -c "data/$region.ch" > site/data/network.ch.gz
du -sh site
