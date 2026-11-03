# CLAUDE.md — DB-01 Companion

Coding guidelines: @~/private-projects/claude-infra/global/guidelines/juce.md @~/private-projects/claude-infra/global/guidelines/hardware.md

JUCE 9 VST3 / AU / Standalone companion for the Erica Synths DB-01 bass line: an 8-slot x 64-step sequencer in the
processor, the DB-01 front panel as a C++ port of the Max device's jsui, and direct CoreMIDI output to the unit.
Plug-in twin of the Max for Live device in `~/github/DB01Controller`. Stack: C++ (JUCE 9), CMake + Ninja.

Team rules come from the global `CLAUDE.md`; this file only adds what is specific to this project.

## Branches

Default `main` is a stub (README only). The work is on `plugin` (ea80b7c, INSTALLED 2026-11-03, unmerged); read code
and docs from there. Codes Dorc/Db01, bundle vendor Dorcula.

## Commands (quiet variants)

| Task | Command |
|---|---|
| Configure | `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` |
| Tests (unit + ProcessorCheck) | `scripts/test.sh` |
| Build + install VST3/AU/app | `scripts/install.sh` (quit the standalone first) |
| Render the face | `build/PanelSnapshot_artefacts/Release/PanelSnapshot out.png 2 [demo\|shift\|empty\|icon\|menubar]` |
| Validate VST3 | `~/Applications/pluginval.app/Contents/MacOS/pluginval --strictness-level 8 --validate ~/Library/Audio/Plug-Ins/VST3/DB-01\ Companion.vst3` |
| Validate AU | `auval -v aumu Db01 Dorc` |

## Architecture (one line)

Sequencer + `StepPlayer` timing on the audio thread in the processor; `PanelView` (1260x169 units) is a C++ port of
`panel.js`/`model.js`; output goes to a CoreMIDI port via `DirectMidiOutput` or to host MIDI out.

## Where things live

```
Source/    Core (model, patterns, MIDI bytes), Engine (StepPlayer), Plugin (processor, state), Routing, Gui
tests/     per-unit tests + ProcessorCheck (real processor, no host)
tools/     PanelSnapshot.cpp (offscreen render)
scripts/   install.sh, test.sh
docs/      DB01_MIDI.md (MIDI facts), DECISIONS.md, CAPABILITIES.md
```

## Conventions specific to this project

- Keep the face and rules in step with the Max device (`device/js/panel.js`, `model.js` in DB01Controller).
- Source literals with `·`, `—`, `✓` go through `juce::String::fromUTF8`, or they render as Latin-1.
- `juce::var::operator[]` does not bounds-check arrays: use `getArray()` and check the size.
- All panel labels use the local `label()` (Face::db, the stroke font `Gui/DbFont`); unknown chars fall back to sans.
- JUCE at `~/Developer/JUCE`; warnings are errors. Nothing is sent in the first second after load.

## Workflow

- Read `docs/DECISIONS.md` before changing behaviour; MIDI facts in `docs/DB01_MIDI.md`.
- Plan/decisions: docs/PLAN.md and docs/DECISIONS.md once created by /plan-project.

## Gotchas

- Not tried in Live or on the hardware yet. In Live use SYNC CLK *or* Live's MIDI Sync, not both.
- The "DB" font is an assumption (the site serves only Roboto): confirm with the user.
- Menu-bar item (`Gui/MenuBarItem`) exists in the standalone only.
