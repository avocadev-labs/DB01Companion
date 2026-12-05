#include "Core/PanelModel.h"
#include "Core/Config.h"
#include <cmath>
#include <map>

namespace db01::panel
{
namespace
{
    const char* const noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* const bankNames = "ABCDEFGH";
    constexpr int blackKeys[] = { 1, 3, 6, 8, 10 };
    const char* const cablePeers[] = { "SYNTRX II", "D-THING" };

    int wrap12 (int n) { return ((n % 12) + 12) % 12; }
    int floorDiv12 (int n) { return (int) std::floor (n / 12.0); }

    bool isBlack (int k)
    {
        return std::find (std::begin (blackKeys), std::end (blackKeys), k % octave) != std::end (blackKeys);
    }

    // Source literals are UTF-8; a plain const char* would be read as Latin-1 ("Â·").
    juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

    juce::String pad3 (const juce::String& s) { return s.paddedLeft (' ', 3); }

    int transposeBase (int transpose) { return floorDiv12 (transpose) * octave; }

    const std::map<juce::juce_wchar, const char*>& segmentTable()
    {
        static const std::map<juce::juce_wchar, const char*> table {
            { '0', "abcdef" }, { '1', "bc" }, { '2', "abdeg" }, { '3', "abcdg" }, { '4', "bcfg" }, { '5', "acdfg" },
            { '6', "acdefg" }, { '7', "abc" }, { '8', "abcdefg" }, { '9', "abcdfg" }, { 'A', "abcefg" },
            { 'b', "cdefg" }, { 'C', "adef" }, { 'c', "deg" }, { 'd', "bcdeg" }, { 'E', "adefg" }, { 'F', "aefg" },
            { 'G', "acdef" }, { 'H', "bcefg" }, { 'h', "cefg" }, { 'I', "ef" }, { 'J', "bcde" }, { 'L', "def" },
            { 'n', "ceg" }, { 'o', "cdeg" }, { 'P', "abefg" }, { 'r', "eg" }, { 'S', "acdfg" }, { 't', "defg" },
            { 'U', "bcdef" }, { 'u', "cde" }, { 'y', "bcdfg" }, { '-', "g" }, { '_', "d" }, { ' ', "" }
        };
        return table;
    }

    std::optional<juce::String> segmentsFor (juce::juce_wchar ch)
    {
        const auto& table = segmentTable();
        for (const auto candidate : { ch, juce::CharacterFunctions::toLowerCase (ch),
                                      juce::CharacterFunctions::toUpperCase (ch) })
            if (const auto it = table.find (candidate); it != table.end())
                return juce::String (it->second);
        return std::nullopt;
    }
} // namespace

juce::String noteName (int note) { return juce::String (noteNames[wrap12 (note)]) + juce::String (floorDiv12 (note) - 2); }

juce::String noteDisplay (int note)
{
    const juce::String name (noteNames[wrap12 (note)]);
    return name.substring (0, 1) + (name.length() > 1 ? "." : "") + juce::String (floorDiv12 (note) - 2);
}

juce::String gateDisplay (int gate)
{
    return gate >= config::tieGate ? juce::String ("tIE") : "G" + juce::String (gate < 10 ? " " : "") + juce::String (gate);
}

juce::String patternDisplay (int bank, int pattern)
{
    return juce::String::charToString ((juce::juce_wchar) bankNames[juce::jlimit (0, 7, bank)])
         + (pattern < 9 ? "0" : "") + juce::String (pattern + 1);
}

juce::String bendDisplay (int bend) { return pad3 (juce::String ((int) std::lround (bend / 8192.0 * 99.0))); }

juce::String transposeDisplay (int transpose)
{
    return "t" + juce::String (transpose < 0 ? "-" : " ") + juce::String (std::abs (transpose));
}

juce::String tempoDisplay (double bpm) { return bpm > 0 ? pad3 (juce::String ((int) std::lround (bpm))) : "---"; }

std::array<SegmentCell, 3> segmentCells (const juce::String& text)
{
    juce::Array<SegmentCell> cells;
    for (const auto ch : text)
    {
        if (ch == '.' && ! cells.isEmpty())
        {
            cells.getReference (cells.size() - 1).dp = true;
            continue;
        }
        cells.add ({ segmentsFor (ch).value_or (juce::String()), false });
    }
    while (cells.size() < 3)
        cells.insert (0, {});
    std::array<SegmentCell, 3> out;
    for (int i = 0; i < 3; ++i)
        out[(size_t) i] = cells[cells.size() - 3 + i];
    return out;
}

const std::array<ShiftKey, stepKeys>& shiftKeys()
{
    static const std::array<ShiftKey, stepKeys> keys { {
        { "ACC", ShiftKind::none, "", Mode::none },
        { "SLIDE", ShiftKind::none, "", Mode::none },
        { "MOD", ShiftKind::none, "", Mode::none },
        { "PITCH ENV", ShiftKind::none, "", Mode::none },
        { "LAST STEP", ShiftKind::mode, "", Mode::last },
        { "PLAY MODE", ShiftKind::none, "", Mode::none },
        { "TRANSP", ShiftKind::mode, "", Mode::transp },
        { "SCALE", ShiftKind::none, "", Mode::none },
        { "ARPEGG", ShiftKind::none, "", Mode::none },
        { "LFO", ShiftKind::none, "", Mode::none },
        { "RND PATT", ShiftKind::none, "", Mode::none },
        { "CLEAR", ShiftKind::act, "clear", Mode::none },
        { "COPY", ShiftKind::act, "copy", Mode::none },
        { "PASTE", ShiftKind::act, "paste", Mode::none },
        { "BANK", ShiftKind::mode, "", Mode::bank },
        { "PATTERN", ShiftKind::mode, "", Mode::ptn },
    } };
    return keys;
}

KeyAction stepKeyAction (Mode mode, int key, const View& view)
{
    using K = KeyAction::Kind;
    switch (mode)
    {
        case Mode::last: return { K::setLength, view.page * stepKeys + key + 1, {}, Mode::none };
        case Mode::transp:
            if (key > octave)
                return {};
            return { K::setTranspose, juce::jlimit (-transposeRange, transposeRange, transposeBase (view.transpose) + key),
                     {}, Mode::none };
        case Mode::bank: return key < config::banks ? KeyAction { K::setBank, key, {}, Mode::none } : KeyAction {};
        case Mode::ptn: return { K::setPattern, key, {}, Mode::none };
        case Mode::shift: break;
        case Mode::none:
        case Mode::keys: return { K::toggle, key, {}, Mode::none };
    }
    const auto& f = shiftKeys()[(size_t) key];
    if (f.kind == ShiftKind::act)
        return { K::act, 0, f.action, Mode::none };
    if (f.kind == ShiftKind::mode)
        return { K::enterMode, 0, {}, f.mode };
    return { K::enterMode, 0, {}, Mode::shift };
}

std::array<float, stepKeys> modeLights (Mode mode, const View& view)
{
    std::array<float, stepKeys> out {};
    for (int k = 0; k < stepKeys; ++k)
    {
        float on = 0.0f;
        switch (mode)
        {
            case Mode::bank: on = k == view.bank ? 1.0f : k < config::banks ? 0.3f : 0.0f; break;
            case Mode::transp:
                on = k > octave ? 0.0f : k == view.transpose - transposeBase (view.transpose) ? 1.0f : isBlack (k) ? 0.3f : 0.5f;
                break;
            case Mode::ptn: on = k == view.ptn ? 1.0f : 0.3f; break;
            case Mode::last: on = view.page * stepKeys + k < view.length ? 0.3f : 0.0f; break;
            case Mode::keys:
                on = k > octave ? 0.0f : view.held.contains (view.kbBase + k) ? 1.0f : isBlack (k) ? 0.3f : 0.5f;
                break;
            case Mode::shift: on = shiftKeys()[(size_t) k].kind == ShiftKind::none ? 0.0f : 0.12f; break;
            case Mode::none: break;
        }
        out[(size_t) k] = on;
    }
    return out;
}

juce::String modeDisplay (Mode mode, const View& view)
{
    switch (mode)
    {
        case Mode::bank: return "b" + juce::String::charToString ((juce::juce_wchar) bankNames[view.bank]) + " ";
        case Mode::ptn: return patternDisplay (view.bank, view.ptn);
        case Mode::transp: return transposeDisplay (view.transpose);
        case Mode::keys: return noteDisplay (view.kbBase);
        case Mode::last: return "L" + juce::String (view.length < 10 ? " " : "") + juce::String (view.length);
        case Mode::none:
        case Mode::shift: break;
    }
    return {};
}

juce::String displayCaption (const juce::String& kind)
{
    static const std::map<juce::String, const char*> captions {
        { "tempo", "BPM" }, { "hosttempo", "HOST BPM" }, { "note", "STEP NOTE" }, { "gate", "STEP GATE" },
        { "len", "LAST STEP" }, { "pattern", "DB-01 PATTERN" }, { "bank", "DB-01 BANK" }, { "keys", "KEYBOARD" },
        { "slot", "COMPANION SLOT" }, { "transpose", "TRANSPOSE" }, { "mod", "MOD CC1" }, { "bend", "BEND %" },
        { "page", "BAR" }
    };
    const auto it = captions.find (kind);
    return it == captions.end() ? juce::String() : juce::String (it->second);
}

std::optional<int> keyboardSemitone (juce::juce_wchar key)
{
    static const std::map<juce::juce_wchar, int> layout {
        { 'a', 0 }, { 'w', 1 }, { 's', 2 }, { 'e', 3 }, { 'd', 4 }, { 'f', 5 }, { 't', 6 }, { 'g', 7 }, { 'y', 8 },
        { 'h', 9 }, { 'u', 10 }, { 'j', 11 }, { 'k', 12 }, { 'o', 13 }, { 'l', 14 }, { 'p', 15 }, { ';', 16 },
        { '\'', 17 }
    };
    const auto it = layout.find (juce::CharacterFunctions::toLowerCase (key));
    return it == layout.end() ? std::nullopt : std::optional<int> (it->second);
}

RunState transportState (const Transport& t)
{
    if (! t.known)
        return RunState::unknown;
    if (t.playing)
        return RunState::playing;
    return t.songTime > 1.0e-3 ? RunState::paused : RunState::stopped;
}

Lamps lamps (const Transport& t)
{
    switch (transportState (t))
    {
        case RunState::playing: return { Lamp::red, Lamp::off };
        case RunState::paused: return { Lamp::blink, Lamp::dim };
        case RunState::stopped: return { Lamp::off, Lamp::red };
        case RunState::unknown: break;
    }
    return {};
}

Confirmation confirmation (const Transport& t, double now)
{
    const auto& r = t.ret;
    const bool clockLive = r.clockBpm > 0 && now - r.clockAt < returnFreshMs * 4;
    if (! r.heard)
        return { Level::none, utf8 ("NO REPLY FROM DB-01 · ITS STATE IS ASSUMED") };
    if (r.state == "stop" && t.playing && r.at > -1.0e12)
        return { Level::conflict, utf8 ("DB-01 OUT SAYS STOP · TRANSPORT IS PLAYING") };
    if ((r.state == "start" || r.state == "continue") && ! t.playing)
        return { Level::conflict, "DB-01 OUT SAYS " + r.state.toUpperCase() + utf8 (" · TRANSPORT IS STOPPED") };
    if (r.state.isNotEmpty() && now - r.at < returnFreshMs)
        return { Level::confirmed, "RETURN HEARD " + r.state.toUpperCase() + (t.clockOut ? utf8 (" · MAY BE OUR ECHO") : juce::String()) };
    if (clockLive)
        return { Level::confirmed, t.clockOut ? "RETURN CLOCK " + juce::String (r.clockBpm, 1) + utf8 (" BPM · MAY BE OUR THRU ECHO")
                                              : "DB-01 OUT CLOCK " + juce::String (r.clockBpm, 1) + " BPM" };
    if (t.playing)
        return { Level::silent, utf8 ("NOTHING ON THE RETURN · CHECK MOT / MCK") };
    return { Level::confirmed, "RETURN LAST HEARD: " + (r.state.isNotEmpty() ? r.state.toUpperCase() : juce::String ("IDLE")) };
}

UnitState unitState (const Transport& t, double now)
{
    const auto s = transportState (t);
    const juce::String word = s == RunState::playing ? "PLAYING" : s == RunState::paused ? "PAUSED"
                            : s == RunState::stopped ? "STOPPED" : "WAITING";
    const auto tone = s == RunState::playing ? Tone::playing : s == RunState::paused ? Tone::paused : Tone::off;
    switch (confirmation (t, now).level)
    {
        case Level::confirmed: return { word, Tone::confirmed, false, "RETURN HEARD" };
        case Level::conflict: return { word, Tone::pending, false, "DB-01 OUT DIFFERS" };
        case Level::silent: return { word, Tone::pending, true, "NO RETURN" };
        case Level::none: break;
    }
    return { word, tone, true, utf8 ("ASSUMED · NO REPLY") };
}

juce::String barBeat (double songTime, int numerator, int denominator)
{
    const double beatLen = 4.0 / (denominator > 0 ? denominator : 4);
    const double barLen = (numerator > 0 ? numerator : 4) * beatLen;
    const double t = std::max (0.0, songTime + 1.0e-6);
    return juce::String ((int) std::floor (t / barLen) + 1) + "." + juce::String ((int) std::floor (std::fmod (t, barLen) / beatLen) + 1);
}

Link linkStatus (const LinkFacts& f, double now)
{
    const Link up;
    if (now - f.heardAt < heardMs)
        return up;
    if (f.outputs.has_value())
    {
        bool doremidi = false, db01Port = false;
        juce::String peer;
        for (const auto& name : *f.outputs)
        {
            const auto upper = name.trim().toUpperCase();
            doremidi = doremidi || upper.contains ("DOREMIDI");
            db01Port = db01Port || upper == config::portName;
            for (const auto* p : cablePeers)
                if (upper == p && peer.isEmpty())
                    peer = p;
        }
        if (! doremidi)
            return { false, "NO DOREMiDi" };
        if (f.viaIdentity && f.identityAssigned)
            return f.identityOnline ? up : Link { false, "NO DOREMiDi" };
        // Identity's ports outlive an unplugged cable, so a peer's port only counts when no DB-01 port exists.
        if (! db01Port && peer.isNotEmpty())
            return { false, "CABLE ON " + peer };
    }
    return up;
}
Sending sending (ControlMode mode, bool seqParam, bool clockParam)
{
    switch (mode)
    {
        case ControlMode::internal: return { false, false };
        case ControlMode::external: return { seqParam, clockParam };
        case ControlMode::clock: return { false, true };
    }
    return {};
}

juce::String controlModeName (ControlMode mode)
{
    return mode == ControlMode::internal ? "INTERNAL" : mode == ControlMode::external ? "EXTERNAL" : "CLOCK";
}

juce::String controlModeArrow (ControlMode mode)
{
    return mode == ControlMode::internal ? utf8 ("DB-01 → MAC")
         : mode == ControlMode::external ? utf8 ("MAC → DB-01")
                                         : utf8 ("SYNC → DB-01");
}

juce::String controlModeLine (ControlMode mode)
{
    return mode == ControlMode::internal ? utf8 ("HARDWARE SEQUENCER — MIDI CAPTURE")
         : mode == ControlMode::external ? utf8 ("KEYBOARD MODE REQUIRED — SHIFT + PLAY")
                                         : utf8 ("EXTERNAL MIDI CLOCK — INTERNAL PATTERNS");
}

std::optional<ControlMode> smartSuggestion (const SmartFacts& f)
{
    const auto out = sending (f.mode, f.seqParam, f.clockParam);
    if (f.hardwareNotesFresh && ! (out.notes && f.companionRunning) && f.mode != ControlMode::internal)
        return ControlMode::internal;
    if (f.mode == ControlMode::internal && f.companionRunning && f.seqParam)
        return ControlMode::external;
    if (f.mode == ControlMode::external && ! f.seqParam && f.clockParam)
        return ControlMode::clock;
    return std::nullopt;
}

juce::String smartReason (ControlMode suggested)
{
    return suggested == ControlMode::internal ? "THE DB-01 IS PLAYING NOTES"
         : suggested == ControlMode::external ? "THE COMPANION SEQUENCER RUNS"
                                              : "CLOCK ONLY IS SELECTED";
}
} // namespace db01::panel
