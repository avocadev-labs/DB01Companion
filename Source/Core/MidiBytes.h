#pragma once

#include <cstdint>
#include <vector>

// Byte builders for the only non-note messages the companion sends. Each one is documented by Erica Synths and/or
// confirmed in the firmware 1.10 MIDI dispatcher (docs/DB01_MIDI.md). The DB-01 handles no synth-parameter CCs, so
// none are built.
namespace db01::midibytes
{
using Bytes = std::vector<std::uint8_t>;

/** Selects a DB-01 internal pattern: Bank Select MSB 0 + LSB bank, then Program Change (firmware 1.07+).
    @param channel 1..16, the DB-01's MIN setting
    @param bank 0..7 (A..H on the unit)
    @param pattern 0..15 */
Bytes patternSelect (int channel, int bank, int pattern);

/** Mod wheel, 14-bit: CC1 (MSB) then CC33 (LSB). A whole value keeps CC1 = value.
    @param value 0..127, fractions allowed */
Bytes modWheel (int channel, double value);

/** Pitch bend; the range is the DB-01's PBR setting. @param value -8192..8191 */
Bytes pitchBend (int channel, int value);

Bytes noteOn (int channel, int note);
/** Note on with velocity 0: the form the firmware tests for. */
Bytes noteOff (int channel, int note);
/** CC123 All Notes Off, then bend re-centred. */
Bytes panic (int channel);
} // namespace db01::midibytes
