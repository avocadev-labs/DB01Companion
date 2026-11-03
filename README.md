# DB-01 Companion

JUCE 9 VST3 / AU / Standalone companion for the Erica Synths DB-01 bass line, and the plug-in twin of the Max for
Live device in `~/github/DB01Controller`. It has an 8-slot x 64-step sequencer with ties, optional MIDI clock, the
DB-01 front panel (including a PERF window) and direct output to the unit through CoreMIDI.

**Status:** installed 2026-11-03 from branch `plugin` (this default branch only holds the stub). pluginval strictness 8
and auval pass; not yet tried in Live or on the hardware.

## Build and install

    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    scripts/test.sh        # unit tests + processor check
    scripts/install.sh     # VST3 + AU + /Applications/DB-01 Companion.app (quit the app first)

## Requirements

- macOS on Apple Silicon, Command Line Tools, CMake, Ninja.
- JUCE 9 at `~/Developer/JUCE`.
- An Erica Synths DB-01 reachable as a MIDI port (default: "DB-01" from Avocado MIDI Hub) for real use.
