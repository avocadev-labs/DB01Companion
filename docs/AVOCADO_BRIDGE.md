# Avocado Bridge: v1 core + sequencer extension

How AVO ROUTE (and any other peer) shows and plays the DB-01 Companion's sequencer without a second
engine. Code: `Source/Bridge/`. The v1 core is the SYNTRX II Companion's (`~/github/SyntrxCompanion`,
`docs/AVOCADO_BRIDGE.md`); AVO ROUTE's side is `docs/SEQUENCER.md` in `~/github/AvocadoAudioRouter`.

- **Transport:** OSC over UDP on `127.0.0.1` only.
- **Ports:** every instance (standalone, VST3, AU) binds the first free port of **47400–47431**; peers
  listen on 47440–47471.
- **Liveness:** a peer sends `/avo/discover <token> <port>` to all 32 instance ports once a second
  (4 s lease), answered with `/avo/hello`. `/avo/bye` when the instance closes.
- **Authority:** the instance owns the pattern, the transport and every MIDI byte. A peer only
  presses panel controls; it never sends notes, clock or Program Change, and keeps no pattern.
- **Strings:** empty text travels as `-`. Numbers: int32 or float32 are both accepted.

## v1 core

| Direction | Address | Arguments |
|---|---|---|
| peer → instance | `/avo/discover` | token, port |
| peer → instance | `/avo/leave` | token |
| instance → peer | `/avo/hello` | token, instance, name, format (`Standalone`/`VST3`/`AU`), version, track, midiOut, port |
| instance → peer | `/avo/bye` | token, instance |

## Sequencer extension (`/avo/seq/*`)

A discovered peer sends `/avo/seq/subscribe`; the instance opens a **remote panel** for it: its own
`PanelControl` (SHIFT layer, held step key, drag), pressing the same processor as the face. So every
edit runs `PanelControl` → `PatternEditor` / parameters exactly as a click on the face does, and the face
repaints from the same state. Subscribe is repeated with every heartbeat; while the remote panel exists
it is ignored, after a lapsed lease it reopens the panel.

Peer → instance (token first):

| Address | Arguments | Same as on the face |
|---|---|---|
| `/avo/seq/subscribe` | token | |
| `/avo/seq/unsubscribe` | token | |
| `/avo/seq/press` | token, control, arg (i), y (f), mods | mouse down on hit `control` (`key`, `shift`, `play`, `stop`, `cont`, `barleft`, `barright`, `octdown`, `octup`, `bar`, `enc-gate`, `enc-note`, `tempo`, `follow`, `seq`, `clock`, `realign`, `bankbtn`, `sendpc`, `autopc`, `panic`, `ctl` (arg = control mode 0 INTERNAL / 1 EXTERNAL / 2 CLOCK), `smart`, `suggest` (arg = the suggested mode)) |
| `/avo/seq/drag` | token, y (f) | mouse drag |
| `/avo/seq/release` | token | mouse up |
| `/avo/seq/wheel` | token, control, arg (i), dir (±1), mods | one wheel notch |

`y` is in panel units (the face's 1260 × 169 system): a drag of 4 units = one semitone, 3 units = one
encoder step, like the face. `mods` = any of `s` (Shift: SHIFT layer), `a` (Option: select),
`c` (Command: gate drag), or `-`.

Instance → peer (token, instance first):

| Address | Then |
|---|---|
| `/avo/seq/device` | panel id `db01`, layout version (i), name — once per subscribe |
| `/avo/seq/legends` | 16 × (label, kind `none`/`act`/`mode`) — the printed SHIFT legends; `none` = no MIDI path, drawn dimmed |
| `/avo/seq/state` | key, value pairs (below); sent when anything in it changed (checked at 25 Hz) |
| `/avo/seq/steps` | first step (i), then 16 × `"on note gate name"` for the page shown |

State keys, all strings, formatted by the instance so both faces read the same:
`mode` (`none` `shift` `last` `transp` `bank` `ptn` `keys`), `display` (7-segment cells `bc|abdeg.|…`),
`kind`, `caption`, `lights` (16 × 0…1), `page`, `pages`, `playingPage`, `selected`, `position`, `length`,
`slot`, `running`, `word`, `tone`, `source`, `confirm`, `confirmLevel`, `lampPlay`, `lampStop` (`off` `red`
`blink` `dim`), `bpm`, `hostTempo`, `barBeat`, `unitWord`, `unitTone`, `unitHollow`, `unitCaption`, `clock`,
`seq`, `follow`, `autopc`, `resync`, `bank`, `pattern`, `patternDisplay`, `gate`, `gateText`, `note`,
`noteText`, `stepLine`, `slotLine`, `warning`, `link`, `linkReason`, `port`, `portOk`, `channel`,
`ctl` (`INTERNAL` / `EXTERNAL` / `CLOCK`), `ctlArrow`, `ctlLine` (the reminder for that mode), `smart`, `suggest`
(a mode name, or `-` when the current one fits), `suggestWhy`, the activity lamps `outNote` `outClock` `outRun`
`inNote` `inClock` `inRun`, and `sent` / `heard` (the last message each way, in = the DB-01's own notes tagged
`(DB-01)`, our echoes `(echo)`).

## Rules

- A subscribe or press from a peer that never discovered is ignored.
- A lapsed lease (or `/avo/leave`) drops the remote panel; its `PanelControl` releases a step note it was
  auditioning, so a crashed peer can't leave a note hanging.
- SHIFT layers are per surface: SHIFT on AVO ROUTE doesn't open it on the face, and the other way round.
  The pattern, the selected step and every parameter are shared.
- Several instances may run (the app and a plug-in in Live), each with its own pattern. Peers show one:
  AVO ROUTE takes the standalone app when it runs, and says how many others it sees.
