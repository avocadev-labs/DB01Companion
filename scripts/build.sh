#!/bin/zsh
# Non-interactive release build for AVOCADO SYNC (avocado.json "build"): builds the app, VST3 and AU into
# build/release without copying anything into ~/Library or /Applications.
set -e
cd "${0:A:h}/.."
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DDB01_COPY_PLUGINS=OFF > /dev/null
cmake --build build/release --target DB01Companion_All > build/release/build.log 2>&1 \
    || { grep -E "error:|FAILED" build/release/build.log | head -n 30; exit 1; }
out="build/release/DB01Companion_artefacts/Release"
for p in "Standalone/DB-01 Companion.app" "VST3/DB-01 Companion.vst3" "AU/DB-01 Companion.component"; do
    [[ -d "$out/$p" ]] || { echo "missing: $out/$p"; exit 1; }
done
echo "built: $out"
