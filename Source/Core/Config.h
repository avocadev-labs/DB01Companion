#pragma once

// Constants for the DB-01 Companion. MIDI facts are sourced in docs/DB01_MIDI.md (copied from the
// DB01Controller Max for Live device, firmware 1.10).

namespace db01::config
{
inline constexpr const char* portName = "DB-01";   // Avocado MIDI Identity's virtual destination
inline constexpr int stepsPerPage = 16;
inline constexpr int pages = 4;
inline constexpr int maxSteps = 64;
inline constexpr int slots = 8;                     // companion patterns, not the DB-01's internal ones
inline constexpr int defaultNote = 48;              // C2 in Live's naming (60 = C3)
inline constexpr int defaultGate = 50;              // percent of a 16th
inline constexpr int minGate = 5;
inline constexpr int tieGate = 100;                 // like the DB-01 panel: 100 % merges into the next step
inline constexpr double tieOverlap = 0.05;          // fraction of a step a tied note overlaps the next one
inline constexpr int velocity = 100;                // firmware 1.10 only tests velocity for 0 (note off)
inline constexpr int hardwareVelocity = 127;        // the DB-01's own note-ons (its OUT); ours echo back at `velocity`
inline constexpr double ppqPerStep = 0.25;          // a step is a 16th

// DB-01 internal patterns, firmware 1.07+: Bank Select CC0 (MSB) + CC32 (LSB) then Program Change.
inline constexpr int banks = 8;
inline constexpr int patternsPerBank = 16;
inline constexpr int ccBankMsb = 0;
inline constexpr int ccBankLsb = 32;
inline constexpr int ccModWheel = 1;
inline constexpr int ccModWheelLsb = 33;            // firmware 1.10 takes CC33 as the mod wheel's LSB
inline constexpr int ccAllNotesOff = 123;
inline constexpr int bendCentre = 8192;

inline constexpr int armMs = 1000;                  // nothing is transmitted until this long after loading
inline constexpr int stateVersion = 1;
inline constexpr int returnFreshMs = 5000;          // MIDI from the DB-01's OUT this recent = connected
inline constexpr double internalDefaultBpm = 120.0;
inline constexpr int clockPpqn = 24;
} // namespace db01::config
