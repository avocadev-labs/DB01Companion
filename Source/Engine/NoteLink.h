#pragma once

namespace db01::notelink
{
/** Where a note the DB-01 played belongs in the companion pattern.
    Running: the step nearest the song time when the note was heard. The song time is known as of `songTimeMs`
    (the last audio block) and is advanced to `noteMs` at `bpm`, so a note heard just before the block that renders
    its step still lands on that step. Wraps inside `length`. Stopped: the selected step.
    @param running    a transport is running
    @param songTime   quarter notes at songTimeMs
    @param songTimeMs when songTime was sampled (Time::getMillisecondCounterHiRes)
    @param bpm        tempo of that transport
    @param noteMs     when the note was heard
    @param length     pattern length in steps
    @param selected   the selected step
    @returns a step index 0..length-1 */
int targetStep (bool running, double songTime, double songTimeMs, double bpm, double noteMs, int length, int selected);
} // namespace db01::notelink
