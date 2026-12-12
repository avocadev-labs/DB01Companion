# DB-01 Companion

VST3 / AU / Standalone instrument for the Erica Synths Bassline DB-01, the plug-in twin of the Max for Live device
in `~/github/DB01Controller`. It lives next to the other machines: `~/Library/Audio/Plug-Ins/VST3` and
`/Components` beside Avocado Rytm and SYNTRX II Companion (same vendor, "Dorcula", as the SYNTRX), and
`/Applications/DB-01 Companion.app`.

The face is the DB-01's own: red 7-segment display, SELECT/GATE and BACK/NOTE encoders, SHIFT/PLAY/STOP/CONT,
16 step keys with the SHIFT legends, DB-01 PATTERN (bank A-H + pattern, SEND/AUTO/PANIC), MOD/BEND, the shared
SYNC strip and a floating PERF window. Panel lettering uses the unit's squared, chamfered letters (`Gui/DbFont`);
Erica publishes no font file (their site serves only Roboto), so the glyphs are drawn as paths.

## Two views, one companion

The window shows one of two presentations of the same processor: **COMPACT**, the face above exactly as it has always
been, or **FULL SIZE**, a large tabbed interface (being built phase by phase, see `docs/EXPANSION.md`). ⌘1 / ⌘2
switch, as does "Full Size view" at the bottom of the ROUTE menu and the COMPACT key in the full-size frame. Nothing
restarts or re-routes on a switch: pattern, transport, parameters and MIDI are the processor's. The choice is saved
with the instance and remembered Mac-wide (`~/Library/Application Support/DB-01 Companion/Settings.xml`) for the
next one.

## Control modes

CONTROL MODE, top left, is what the companion is *set* to do. It never changes, and never claims to know, the
DB-01's own mode: the unit plays MIDI notes only in its keyboard or arpeggiator mode (SHIFT + PLAY / SHIFT + ARPEGG
on the unit, sequencer stopped), and no MIDI message switches that (Erica Synths FAQ).

| Mode | Direction | Sends | Reminder shown |
|---|---|---|---|
| INTERNAL | DB-01 → MAC | nothing; captures what the unit plays (NOTE LINK) and follows its Start/Stop | HARDWARE SEQUENCER — MIDI CAPTURE |
| EXTERNAL | MAC → DB-01 | the pattern (SYNC RUN) and, if SYNC CLK is on, clock + transport | KEYBOARD MODE REQUIRED — SHIFT + PLAY |
| CLOCK | SYNC → DB-01 | clock + Start/Continue/Stop only, for the unit's own patterns (CLK = MID) | EXTERNAL MIDI CLOCK — INTERNAL PATTERNS |

A mode change releases every note; losing the clock while running sends Stop, gaining it realigns at the next bar.
SMART proposes a mode from the MIDI seen (the unit playing notes → INTERNAL, our sequencer started → EXTERNAL,
clock only → CLOCK) and waits for a click; it never switches by itself. The status rows keep four facts apart:
IFACE (the interface exists), PORT (ours is open), OUT (what we last sent) and IN (what last arrived), each with
NOTE / CLK / RUN lamps. "RETURN HEARD" means bytes arrived on the return input, nothing more.

## What it does

- 8 slots x 64-step sequencer (note, gate, TIE), played sample-accurately on the audio thread against the host's
  playhead, or against the companion's own transport while the host is stopped (PLAY pauses/resumes in place, STOP
  halts and rewinds, so the next PLAY sends Start and the DB-01 restarts from step 1 too). Standalone always uses
  its own transport.
- DB-01 pattern select (CC0/CC32 + PC), 14-bit mod (CC1+33), bend, panic, RESYNC (Stop+Start on the next bar).
- SYNC CLK: sends 24 ppqn clock + Start/Continue/Stop itself (on by default in the standalone, off in a DAW, where
  the host's MIDI Sync usually clocks the DB-01). Never use both.
- Output (ROUTE menu): straight to Avocado MIDI Identity's "DB-01" port (default) or any CoreMIDI destination, or
  the host's MIDI out. Host MIDI arriving on the track is passed on to the DB-01.
- Return path: listens on the interface Identity assigns to the DB-01 (or one chosen in ROUTE) for the unit's own
  Start/Stop/clock; the face greys out with the cause when the DB-01 can't be reached.
- Nothing from the panel or restored parameters is sent in the first second after loading.
- AVO ROUTE shows the sequencer in its Mixer (DB-01 selected) over the Avocado Bridge: same pattern, same
  engine, presses only; MIDI still leaves only from here. Each instance binds one port of 47400-47431.

## Commands

| What | Command |
|---|---|
| Configure | `cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release` |
| Tests (quiet) | `scripts/test.sh` (unit tests, `ProcessorCheck`, `EditorCheck`: the last opens a window for a moment) |
| Build + install all formats | `scripts/install.sh` (quit the app first) |
| Look at the face | `build/PanelSnapshot_artefacts/Release/PanelSnapshot out.png 2 [demo\|shift\|empty\|icon]` |
| Validate VST3 | `~/Applications/pluginval.app/Contents/MacOS/pluginval --strictness-level 8 --validate ~/Library/Audio/Plug-Ins/VST3/DB-01\ Companion.vst3` |
| Validate AU | `auval -v aumu Db01 Dorc` |

## Using it in Live

Load "DB-01 Companion" (Plug-ins > Dorcula) on a MIDI track. With ROUTE = "DB-01" it plays the unit directly; set
the DB-01 to CLK = MID and either turn SYNC CLK on, or keep Live's MIDI Sync to "DB-01" on, never both. Keyboard: Space = PLAY,
Shift = SHIFT layer, Shift+Enter = keyboard mode (Live's layout, Z/X octave, Esc leaves), Shift+arrows = rotate,
⌘1 / ⌘2 = COMPACT / FULL SIZE view.

## Layout

- `Source/Core` pure rules: pattern, MIDI bytes, state codec (the M4L blob format), panel model, app-wide settings
  (`AppSettings`), the hardware capability registry (`Capabilities`: what the companion may truthfully claim per
  control, mirrored in `docs/CAPABILITIES.md`).
- `Source/Engine` StepPlayer (audio thread) and PatternEditor (message thread).
- `Source/Routing` direct CoreMIDI output, Identity reader, return monitor.
- `Source/Engine/PanelControl` what a press on the face does (GUI-free, one per surface).
- `Source/Bridge` Avocado Bridge v1 + sequencer extension: AVO ROUTE's embedded panel (`docs/AVOCADO_BRIDGE.md`).
- `Source/Plugin` processor + parameters. `Source/Gui` face (`PanelView`), the shared keyboard shortcuts
  (`PanelKeys`), the full-size frame (`FullSizeView`), DB lettering, PERF / MON windows, editor (owns the UI mode).
- `tests/` unit tests + `ProcessorCheck`; `tools/PanelSnapshot`; `docs/` MIDI facts and decisions.

## Known limits

- Not yet tried inside Live or on the DB-01 itself (UMH-30 was unplugged when built).
- A VST3 can't start the host's transport, so the keys drive the companion's own transport only while the host
  is stopped.
- No CI: the repo has no remote yet.
