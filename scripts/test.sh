#!/bin/zsh
# Builds and runs the unit tests and the processor integration check. Quiet: prints failures and the verdicts.
set -e
cd "${0:A:h}/.."
log="${TMPDIR:-/tmp}/db01-test-build.log"
if ! cmake --build build --target DB01Tests ProcessorCheck EditorCheck > "$log" 2>&1; then
    grep -E "error:|FAILED" "$log"
    echo "BUILD FAILED"
    exit 1
fi
./build/DB01Tests_artefacts/Release/DB01Tests 2>&1 | grep -E "FAIL|!!!|ALL TESTS|TESTS FAILED"
./build/ProcessorCheck_artefacts/Release/ProcessorCheck 2>&1 | grep -E "FAIL|ALL CHECKS|CHECKS FAILED"
# opens a window for a moment: the editor's view keys, sizes and focus
./build/EditorCheck_artefacts/Release/EditorCheck 2>&1 | grep -E "FAIL|ALL CHECKS|CHECKS FAILED"
