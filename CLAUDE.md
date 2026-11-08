# DB-01 Companion

JUCE 9 VST3/AU/Standalone for the Erica Synths DB-01. Read `README.md` (commands, layout, limits) and
`docs/DECISIONS.md` before changing behaviour; MIDI facts are in `docs/DB01_MIDI.md`.

- JUCE at `~/Developer/JUCE`; CMake + Ninja; Command Line Tools clang, warnings are errors.
- Quiet checks: `scripts/test.sh`. Install: `scripts/install.sh` (quit the standalone first).
- Visual check: `PanelSnapshot out.png 2 demo|shift` instead of launching a host.
- The face mirrors the Max device in `~/github/DB01Controller` (`device/js/panel.js`, `model.js`): keep the two in step.
- Source literals with `·`, `—`, `✓` must go through `juce::String::fromUTF8`, or they render as Latin-1 ("Â·").
- `juce::var::operator[]` doesn't bounds-check arrays: use `getArray()` and check the size.
- The full-size expansion is built phase by phase (`docs/EXPANSION.md`): finish, test and document one phase, then
  wait for approval. COMPACT must stay byte-identical: compare `PanelSnapshot` renders (demo, shift, empty, playing)
  before and after. Keyboard shortcuts go in `Gui/PanelKeys` (shared by every face), hardware claims come from
  `Core/Capabilities`, Mac-wide settings from `Core/AppSettings`.
- Panel behaviour goes in `Engine/PanelControl` (shared by the face and AVO ROUTE's embedded panel via
  `Bridge/SeqSession`), never in `PanelView`. A new face control = a hit id handled there + a state key in
  `SeqSession::stateFields` + AVO ROUTE's `UI/Sequencer/DB01SequencerPanel.swift`. Contract: `docs/AVOCADO_BRIDGE.md`.
