# DB-01 Companion

A JUCE VST3 / AU / Standalone instrument for the Erica Synths Bassline DB-01: an 8-slot x 64-step sequencer that
plays the unit over CoreMIDI, behind a face drawn like the DB-01's own panel. It is the plug-in twin of the Max for
Live device in `~/github/DB01Controller`; read `README.md` (features, limits) and `docs/DECISIONS.md` before
changing behaviour.

## Branches

`main` is a stub (README only). The code lives on unmerged feature branches; `full-size-phase02` is the newest
and contains this file. Branch from the branch you are extending, not from `main`.

## Commands

Needs JUCE at `~/Developer/JUCE` (override with `-DJUCE_DIR=`), CMake, Ninja, Apple Silicon.

| Task | Command |
|---|---|
| Configure (once) | `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` |
| Test (quiet) | `scripts/test.sh` — `DB01Tests`, `ProcessorCheck`, `EditorCheck` (opens a window briefly) |
| Release build | `scripts/build.sh` — app/VST3/AU into `build/release`, copies nothing (AVOCADO SYNC `avocado.json`) |
| Build + install | `scripts/install.sh` — VST3/AU to `~/Library/Audio/Plug-Ins`, app to `/Applications`; quit the app first |
| Render the face | `build/PanelSnapshot_artefacts/Release/PanelSnapshot out.png 2 [demo\|shift\|empty\|playing\|icon\|menubar]` |
| Validate VST3 | `~/Applications/pluginval.app/Contents/MacOS/pluginval --strictness-level 8 --validate ~/Library/Audio/Plug-Ins/VST3/DB-01\ Companion.vst3` |
| Validate AU | `auval -v aumu Db01 Dorc` |

No CI yet. Use `PanelSnapshot` to check the face instead of launching a host.

## Structure

```
Source/Core     pure rules: Pattern, MidiBytes, StateCodec (M4L blob), PanelModel, AppSettings, Capabilities, Config.h
Source/Engine   StepPlayer (audio thread), PatternEditor, PanelControl (what a press does), NoteLink
Source/Routing  DirectMidiOutput (CoreMIDI), IdentityAssignment, ReturnMonitor, MidiLog
Source/Bridge   Avocado Bridge protocol + SeqSession: AVO ROUTE's embedded panel
Source/Plugin   processor, parameters
Source/Gui      PanelView (COMPACT face), FullSizeView, PanelKeys, DbFont, PERF/MON windows, editor
tests/          one juce::UnitTest per unit (<Unit>Tests.cpp, run by TestMain.cpp) + ProcessorCheck, EditorCheck
tools/          PanelSnapshot (offscreen render)
docs/           DB01_MIDI.md, DECISIONS.md, CAPABILITIES.md, EXPANSION.md, AVOCADO_BRIDGE.md
```

## Conventions

- Everything sits in `namespace db01` (sub-namespaces per unit: `db01::pattern`, `db01::midibytes`, ...).
- Constants live in `Core/Config.h` (`db01::config`); MIDI facts are sourced in `docs/DB01_MIDI.md`.
- Core rules are pure functions returning new values (`Pattern setNote (const Pattern&, int, int)`).
- JUCE style: Allman braces, a space before call parentheses (`expectEquals (a, b)`). `-Werror` on every target.
- Notes are timed on the audio thread (StepPlayer); the message thread only edits patterns.
- Panel behaviour goes in `Engine/PanelControl`, never in `PanelView`. A new face control = a hit id handled
  there + a state key in `SeqSession::stateFields` + AVO ROUTE's side (`docs/AVOCADO_BRIDGE.md`).
- Keyboard shortcuts go in `Gui/PanelKeys`, hardware claims in `Core/Capabilities` (mirrored in
  `docs/CAPABILITIES.md`), Mac-wide settings in `Core/AppSettings`.
- Keep the face and rules in step with the Max device's `device/js/panel.js` and `model.js`.
- Literals with `·`, `—`, `✓` go through `juce::String::fromUTF8`, or they render as Latin-1.
- `juce::var::operator[]` does not bounds-check arrays: use `getArray()` and check the size.
- FULL SIZE is built phase by phase (`docs/EXPANSION.md`): finish, test and document one phase, then wait for
  approval. COMPACT must stay byte-identical: compare `PanelSnapshot` renders before and after.
- Record behaviour decisions in `docs/DECISIONS.md`.
