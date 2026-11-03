#!/bin/zsh
# Builds and runs the unit tests and the processor integration check. Quiet: prints failures and the verdicts.
set -e
cd "${0:A:h}/.."
cmake --build build --target DB01Tests ProcessorCheck 2>&1 | grep -E "error:|FAILED" || true
./build/DB01Tests_artefacts/Release/DB01Tests 2>&1 | grep -E "FAIL|!!!|ALL TESTS|TESTS FAILED"
./build/ProcessorCheck_artefacts/Release/ProcessorCheck 2>&1 | grep -E "FAIL|ALL CHECKS|CHECKS FAILED"
