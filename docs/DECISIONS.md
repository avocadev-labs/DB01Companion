# Decisions

- **Native JUCE port, not a web view of the jsui.** The sequencer must keep playing with the editor closed, so it
  lives in the processor (C++ port of the node controller); the face is a C++ port of panel.js/model.js with the
  same coordinates (1260 x 169), so the two devices look and behave alike. Behaviour fixes belong in both.
- **Notes are timed on the audio thread.** StepPlayer turns each block's playhead into note-ons/offs and clock at
  sample offsets. The message thread only edits patterns and republishes per-slot event tables under a try-lock;
  tables are untransposed, so automating slot or transpose never needs a rebuild.
- **Direct output keeps in-block timing.** DirectMidiOutput (from the SYNTRX II Companion) stamps each message with
  its due time from the sample offset, and the sender thread waits for it, so notes don't jitter by a block.
- **Default output = Identity's "DB-01" port.** A VST3 instrument's MIDI out needs a second Live track to reach
  hardware; the direct port avoids that. Host output stays one menu item away.
- **Own transport while the host is stopped.** A plug-in can't start Live, so PLAY/STOP/CONT drive an internal
  transport at the host's tempo (or its own in the standalone). The host always wins when it plays.
- **STOP rewinds; a pause keeps the place.** The DB-01 firmware (`docs/DB01_MIDI.md`) rewinds its sequencer on
  MIDI Start only: Stop halts it where it is and Continue resumes there. So STOP sets the companion playhead to 0
  and the next PLAY goes out as Start (FC earlier, FA now), which restarts both from step 1; PLAY-as-pause and CONT
  keep the position and resume with Continue. Only Start/Continue/Stop are used: the unit ignores Song Position.
- **SYNC CLK replaces SYNC BPM.** The M4L key set Live's tempo; a plug-in can't. The strip key now chooses whether
  the companion sends the clock itself.
- **Step edits are not parameters.** A host recalling them at load must never edit the pattern. Parameters
  restored at load don't transmit: everything is armed one second after construction / state restore.
- **DB lettering drawn as paths.** Erica Synths publishes no font for the unit's lettering (ericasynths.lv serves
  only Roboto), so `Gui/DbFont` draws the squared, chamfered letters as strokes. Printed labels use it; changing
  status text stays in Arial for legibility at the 8.5 px floor.
- **CONTROL MODE is a software setting, drawn apart from hardware facts.** INTERNAL / EXTERNAL / CLOCK gate what the
  engine sends (`panel::sending`), the status rows separate interface / port / out / in, and the return pill only
  reports what was heard ("RETURN HEARD", "MAY BE OUR THRU ECHO"), because the DB-01 has no acknowledgement and no
  MIDI message switches its keyboard mode. SMART suggests, a click applies.
- **State format = the Max device's blob**, so pattern sets can move between the two.
- **Panel input lives in `Engine/PanelControl`, not in the face.** What a press, drag, wheel notch or SHIFT layer
  does is GUI-free, one instance per surface. The editor's PanelView and every remote panel on the Avocado Bridge
  (AVO ROUTE's embedded sequencer) drive their own PanelControl against the one processor, so there is a single
  pattern, a single engine and a single MIDI sender however many surfaces are open.
- **Two presentations, one processor, one editor.** COMPACT (the original face, untouched: `PanelSnapshot` renders
  stay byte-identical) and FULL SIZE are views of the same `PluginProcessor`, switched inside the one editor window
  (like the SYNTRX II Companion's view modes) rather than a second app or window. The mode is a plain member of the
  processor, saved with the instance (`ui` in the state) and broadcast on change; it is not a parameter, so a host
  never automates it, and switching never touches the engine, transport or routing.
- **Shortcuts live in `Gui/PanelKeys`, not in a face.** Space, Shift, Shift+Enter, Shift+arrows and the keyboard-mode
  notes are one class every face owns, so the compact face and the full-size sequencer cannot drift apart. The
  editor keeps only the view keys (⌘1 / ⌘2).
- **Mac-wide settings are a separate XML file.** `Core/AppSettings` (`~/Library/Application Support/DB-01 Companion/
  Settings.xml`, after the SYNTRX II Companion's `AudioInput.xml`) holds what the user last chose on this Mac: the UI
  mode now, the audio input and preset folder in later phases. It only seeds new instances; the instance state wins.
- **Hardware claims come from one registry.** `Core/Capabilities` lists every DB-01 control and MIDI function with a
  category (VERIFIED / SOFTWARE ONLY / APPROXIMATED / UNSUPPORTED / UNVERIFIED), a note and its source; surfaces
  label controls from it, and a test keeps it aligned with the face's SHIFT legends.
- **Remote panels press controls; they never send MIDI or hold a pattern.** The sequencer extension
  (`docs/AVOCADO_BRIDGE.md`) carries face presses in and display-ready state out (the instance formats every word
  and 7-segment cell), so a peer cannot drift from the face. It lives in the processor, so it works with the window
  closed.
