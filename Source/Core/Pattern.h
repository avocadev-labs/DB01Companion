#pragma once

#include "Core/Config.h"
#include <array>
#include <cmath>
#include <vector>

namespace db01
{
struct Step
{
    bool on = false;
    int note = config::defaultNote;
    int gate = config::defaultGate;

    bool operator== (const Step&) const = default;
};

/** One companion pattern: up to 64 steps. Every function below returns a new pattern; nothing mutates. */
struct Pattern
{
    int length = config::stepsPerPage;
    std::array<Step, config::maxSteps> steps {};

    bool operator== (const Pattern&) const = default;
};

/** A note-on the player sends: start step, note and length in steps (gate and ties folded in). */
struct PlayEvent
{
    int step = 0;
    int note = 0;
    double length = 0.0;

    bool operator== (const PlayEvent& o) const
    {
        return step == o.step && note == o.note && std::abs (length - o.length) < 1.0e-9;
    }
};

namespace pattern
{
    bool isIndex (int i);
    Pattern toggle (const Pattern& p, int i);
    Pattern setOn (const Pattern& p, int i, bool on);
    Pattern setNote (const Pattern& p, int i, int note);
    Pattern setGate (const Pattern& p, int i, int gate);
    Pattern setLength (const Pattern& p, int n);
    /** Empties every step and keeps the length. */
    Pattern clear (const Pattern& p);
    /** Rotates the steps inside the length: +1 moves every step one later, -1 one earlier. */
    Pattern rotate (const Pattern& p, int dir);
    /** Moves every note an octave up (+1) or down (-1), clamped to the MIDI range. */
    Pattern shiftOctave (const Pattern& p, int dir);

    /** Note-ons to play. A tied step (gate 100 %) followed by the same note merges into one long note, because a
        repeated note-on under a pending note-off would be cut short; followed by a different note it overlaps it
        slightly (legato).
        @param p the pattern
        @param transpose semitones added to every note
        @returns the events in step order */
    std::vector<PlayEvent> playEvents (const Pattern& p, int transpose);
} // namespace pattern

/** Note names in Live's convention (60 = C3). @returns e.g. "C3", "D#1" */
const char* noteLetter (int note);
int noteOctave (int note);
} // namespace db01
