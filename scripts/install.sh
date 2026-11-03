#!/bin/zsh
# Builds every format. VST3 + AU land in ~/Library/Audio/Plug-Ins (COPY_PLUGIN_AFTER_BUILD); the standalone app is
# copied to /Applications next to the other machines' apps and ad-hoc signed. Quit the app first.
set -e
cd "${0:A:h}/.."
cmake --build build 2>&1 | grep -E "error:|FAILED" || true
app="build/DB01Companion_artefacts/Release/Standalone/DB-01 Companion.app"
rm -rf "/Applications/DB-01 Companion.app"
ditto "$app" "/Applications/DB-01 Companion.app"
codesign --force --deep -s - "/Applications/DB-01 Companion.app" 2>/dev/null
echo "installed: VST3, AU, /Applications/DB-01 Companion.app"
