# Full-size expansion: phase log

The companion grows an optional full-size interface, an audio input engine, VCA / VCF visuals and a sound preset
manager, one phase at a time. The compact face stays exactly as it is. Each phase here records what existed, what
was reused, what changed, how it was tested and what it does not do. Decisions behind the design: `DECISIONS.md`.

## Phase 01: audit (2026-11-08, no code)

Architecture audit, hardware functionality matrix (60 rows against the manual, the firmware 1.10 analysis and the
rig) and the dependency plan: `~/Documents/Research/reports/DB-01 Companion full-size expansion - Phase 01 audit
2026-11-08.md`. Decisions taken from it: full size inside the same window with a mode toggle; the audio engine
becomes a shared repo (phase 06); the sequencer keeps note / gate / TIE only (no lanes the DB-01 cannot receive);
the Avocado Bridge contract stays frozen (full-size-only controls are not mirrored to AVO ROUTE).

## Phase 02: shared architecture (2026-11-08)

**Existed already.** One processor owns patterns, parameters, transport, routing and the MIDI log; `PanelControl`
is GUI-free and built for several surfaces (the Avocado Bridge remote panels use it); the processor sends MIDI from
one place. So the "shared services" the expansion needs were there; what was missing was a second view and the
places a view-independent setting could live.

**Reused.** `PluginProcessor`, `PanelControl`, `Draw` / `DbFont`, the SYNTRX II Companion's settings-file pattern
and its view-mode precedent (one editor, segmented mode, ⌘-number keys).

**Changed.**

| File | Change |
|---|---|
| `Source/Core/AppSettings` (new) | `UiMode { compact, full }` + the Mac-wide settings XML (load / save / defaults) |
| `Source/Core/Capabilities` (new) | the hardware capability registry: 45 facts with category, note and source |
| `Source/Gui/PanelKeys` (new) | the keyboard shortcuts, moved verbatim out of `PanelView` |
| `Source/Gui/FullSizeView` (new) | the full-size frame: window size, COMPACT key, a one-line notice. Phase 03 fills it |
| `Source/Gui/PanelView` | forwards key events to `PanelKeys`; no drawing or input change |
| `Source/Gui/PluginEditor` | owns the mode: visibility, per-mode size limits and remembered sizes, ⌘1 / ⌘2, "Full Size view" in the ROUTE menu, listens for mode changes from the processor |
| `Source/Plugin/PluginProcessor` | `uiMode()` / `setUiMode()` + `uiModeChanged` broadcaster; `ui` saved in the state; seeded from `AppSettings` |
| `tests/AppSettingsTests`, `tests/CapabilitiesTests` (new), `tests/ProcessorCheck` | see below |
| `CMakeLists.txt`, `README.md`, `DECISIONS.md`, `CLAUDE.md` | sources, docs |

**Tests.** `scripts/test.sh`: 11 unit suites, `ProcessorCheck` and the new `EditorCheck` pass. New checks: settings
XML round trip and file defaults; registry ids unique, SHIFT legends aligned with `panel::shiftKeys()` in order, no
synth knob claims a MIDI path; switching the UI mode while the companion transport runs keeps it running with notes
and clock flowing and the routing unchanged, and the mode survives a state round trip. `EditorCheck` puts the real
editor on a window and delivers ⌘2 / ⌘1 through the peer like the OS: the view switches, each view returns at the
size it was left, something keeps keyboard focus after every switch (a switch hides the focused face, and a lost
focus would swallow the next key), the Mac-wide settings follow, ⌘3 is left to the host. `PanelSnapshot` renders of
demo, shift, empty and playing are byte-identical to the renders before the change. In the built standalone ⌘2 was
also seen to grow the window and write `Settings.xml`; scripted keystrokes were too flaky to script the whole round
trip, hence `EditorCheck`. Found and fixed on the way: `setResizeLimits` constrains the current size at once, so the
target size has to be taken before the limits change or the intermediate size gets remembered as the mode's.

**Limitations.** The full-size frame is a placeholder: no tabs, no top bar, no `PanelControl` of its own yet, so
Space / Shift do nothing while it shows (⌘1 returns). The mode keys and ROUTE menu item are the only way in. The
mode is per instance in a host; the Mac-wide file only seeds new instances.
