#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <optional>

// Rules and derived state for the DB-01 panel, as pure functions (ported from the Max device's model.js), so the
// unit tests run them without a GUI. Facts and their sources: docs/DB01_MIDI.md.
namespace db01::panel
{
inline constexpr int stepKeys = 16;
inline constexpr int octave = 12;
inline constexpr int transposeRange = 24;
inline constexpr int keyboardBase = 48;     // keyboard mode starts at C2 (Live's naming), the DB-01's default note
inline constexpr double returnFreshMs = 1500.0;
inline constexpr double heardMs = 5000.0;
inline constexpr double minTextPx = 8.5;    // readability floor: no label is drawn smaller

// ------------------------------------------------------------------ notes and the 7-segment display

juce::String noteName (int note);           // "C2", "D#1"
juce::String noteDisplay (int note);        // "C.2" = C#2 on the 3-digit display
juce::String gateDisplay (int gate);
juce::String patternDisplay (int bank, int pattern);
juce::String bendDisplay (int bend);
juce::String transposeDisplay (int transpose);
juce::String tempoDisplay (double bpm);

struct SegmentCell
{
    juce::String segments;  // letters a-g that are lit
    bool dp = false;
};

/** Splits text into three 7-segment cells, right-aligned. A '.' lights the previous cell's decimal point. */
std::array<SegmentCell, 3> segmentCells (const juce::String& text);

// ------------------------------------------------------------------ SHIFT layer

enum class Mode { none, shift, last, transp, bank, ptn, keys };

enum class ShiftKind { none, act, mode };

struct ShiftKey
{
    const char* label;
    ShiftKind kind;
    const char* action;  // act: the action name
    Mode mode;           // mode: the picking mode it opens
};

/** The legends printed under the DB-01's step keys (manual p1, p5), in hardware order. kind none = a DB-01 internal
    function with no MIDI path: shown dimmed, the key does nothing. */
const std::array<ShiftKey, stepKeys>& shiftKeys();

/** What the panel shows in a picking mode. */
struct View
{
    int page = 0, bank = 0, ptn = 0, slot = 0, transpose = 0, length = 16, kbBase = keyboardBase;
    juce::Array<int> held;
};

/** What a step key press means in the current mode. */
struct KeyAction
{
    enum class Kind { nothing, setLength, setTranspose, setBank, setPattern, toggle, act, enterMode };
    Kind kind = Kind::nothing;
    int value = 0;
    juce::String action;
    Mode mode = Mode::none;
};

KeyAction stepKeyAction (Mode mode, int key, const View& view);

/** The lit state of each step key in a picking mode (value picked = full, choices = dim). */
std::array<float, stepKeys> modeLights (Mode mode, const View& view);

/** The display text while a picking mode waits for a step key. */
juce::String modeDisplay (Mode mode, const View& view);

/** The label under the display, so the 3 digits are never ambiguous. */
juce::String displayCaption (const juce::String& kind);

/** Keyboard mode, Live's computer-MIDI-keyboard layout: a key -> semitone above the base, or nothing. */
std::optional<int> keyboardSemitone (juce::juce_wchar key);

// ------------------------------------------------------------------ transport: what plays, and what the DB-01 says

enum class Source { none, host, companion };

struct ReturnFacts
{
    bool heard = false;
    juce::String state;              // "start" | "continue" | "stop" | ""
    double at = -1.0e12;
    double clockBpm = 0.0;
    double clockAt = -1.0e12;
};

struct Transport
{
    bool known = false;
    bool playing = false;
    double songTime = 0.0;           // quarter notes
    Source source = Source::none;
    bool clockOut = false;           // we send clock ourselves, so a clock heard may be our own THRU echo
    ReturnFacts ret;
};

enum class RunState { unknown, playing, paused, stopped };
RunState transportState (const Transport& t);

enum class Lamp { off, red, blink, dim };
struct Lamps
{
    Lamp play = Lamp::off, stop = Lamp::off;
};
/** Like the DB-01: STOP lit while stopped, PLAY while running, PLAY blinking while paused. */
Lamps lamps (const Transport& t);

enum class Level { confirmed, conflict, silent, none };
struct Confirmation
{
    Level level = Level::none;
    juce::String text;
};
/** What the DB-01 itself confirms on its MIDI OUT, kept apart from what the transport does. */
Confirmation confirmation (const Transport& t, double now);

/** The shared colour language of every Avocado device. */
enum class Tone { playing, confirmed, pending, paused, off };
struct UnitState
{
    juce::String word;
    Tone tone = Tone::off;
    bool hollow = false;             // assumed: the unit didn't report it
    juce::String caption;
};
UnitState unitState (const Transport& t, double now);

/** 1-based "bar.beat" in 4/4 or the given signature. */
juce::String barBeat (double songTime, int numerator, int denominator);

// ------------------------------------------------------------------ is the DB-01 reachable?

struct LinkFacts
{
    std::optional<juce::StringArray> outputs;  // CoreMIDI destination names, once scanned
    bool identityAssigned = false;             // Avocado MIDI Identity names an interface for the DB-01
    bool identityOnline = false;               // and that interface is plugged in
    bool viaIdentity = true;                   // output goes through Identity's "DB-01" port
    double heardAt = -1.0e12;                  // last MIDI from the DB-01's OUT
};

struct Link
{
    bool connected = true;
    juce::String reason;
};

/** Strongest signal first; unknown counts as connected (the panel only greys out on evidence). */
Link linkStatus (const LinkFacts& f, double now);

// ------------------------------------------------------------------ control mode: what the companion is SET to do
// A software setting only. It never changes, and never proves, the DB-01's own mode: notes reach the voice only in
// the unit's keyboard / arpeggiator mode (SHIFT + PLAY on the unit; no MIDI message exists for it).
enum class ControlMode { internal = 0, external = 1, clock = 2 };
struct Sending
{
    bool notes = false;   ///< the pattern (and panel / keyboard notes) go out
    bool clock = false;   ///< MIDI clock + Start / Continue / Stop go out
};
/** What the engine may send: INTERNAL nothing (the DB-01 is the master), EXTERNAL what the SYNC RUN / SYNC CLK keys
    say, CLOCK only clock + transport for the unit's own patterns. */
Sending sending (ControlMode mode, bool seqParam, bool clockParam);
juce::String controlModeName (ControlMode mode);    // "INTERNAL"
juce::String controlModeArrow (ControlMode mode);   // "DB-01 → MAC"
juce::String controlModeLine (ControlMode mode);    // the reminder shown under the selector

struct SmartFacts
{
    ControlMode mode = ControlMode::external;
    bool hardwareNotesFresh = false;   ///< the DB-01 played notes itself just now (return path, its velocity)
    bool companionRunning = false;
    bool seqParam = true, clockParam = true;
};
/** SMART: the mode the observed activity points to, or nothing when the current one fits. Only ever a suggestion:
    MIDI arriving does not prove the unit's mode, and MIDI sent does not prove it was received. */
std::optional<ControlMode> smartSuggestion (const SmartFacts& f);
juce::String smartReason (ControlMode suggested);
} // namespace db01::panel
