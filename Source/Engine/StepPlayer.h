#pragma once

#include "Core/Pattern.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace db01
{
/** What the audio thread plays: one optional note-on per step, built from pattern::playEvents on the message
    thread. Plain values, so the audio thread copies it under a try-lock and never allocates. */
struct EventTable
{
    struct Cell
    {
        bool on = false;
        int note = 0;
        double length = 0.0; // in steps
    };
    std::array<Cell, config::maxSteps> cells {};
    int length = config::stepsPerPage;

    /** Untransposed: transpose is applied while playing, so automating it never needs a rebuild. */
    static EventTable fromPattern (const Pattern& p);
};

/** Where the music is during one block, in quarter notes. */
struct BlockTime
{
    bool running = false;
    double ppqStart = 0.0;
    double bpm = config::internalDefaultBpm;
    double sampleRate = 44100.0;
    int numSamples = 0;
};

/** Turns the playhead into DB-01 notes (sixteenth steps, gate, ties) and, optionally, MIDI clock with Start /
    Continue / Stop. Real-time safe: fixed storage, no locks, no allocation once constructed. */
class StepPlayer
{
public:
    /** Renders one block into @p out.
        @param time the block's playhead
        @param table the steps to play
        @param transpose semitones added to every note
        @param channel 1..16
        @param clockOut also send 24 ppqn clock and Start/Continue/Stop
        @param seqOn play the pattern (off = clock only)
        @param out receives the messages at their sample offsets */
    void render (const BlockTime& time, const EventTable& table, int transpose, int channel, bool clockOut, bool seqOn,
                 juce::MidiBuffer& out);

    /** Asks for Stop + Start on the next bar line (RESYNC): the DB-01 restarts from step 1 in time. While stopped,
        the next render sends Stop at once (the unit is reset to step 1). */
    void requestRealign() noexcept { realignPending = true; }

    /** Releases every sounding note now (bypass, channel change, reset). */
    void releaseAll (int channel, juce::MidiBuffer& out, int sampleOffset);

    /** @returns the step inside the pattern length that sounds now, or -1 while stopped */
    int currentStep() const noexcept { return position; }

    /** Where a BAR-timed pattern change goes: one 16th before the next bar line, because the DB-01 needs the
        Program Change to arrive before its pattern restarts (sent on the line it lands a loop late).
        @param time  this block, running
        @returns the sample offset in this block, or -1 when the send point falls in a later block */
    static int patternSendOffset (const BlockTime& time);

private:
    struct PendingOff
    {
        int note = -1;
        double ppq = 0.0;
    };

    void flushOffsBefore (double ppqEnd, const BlockTime& time, int channel, juce::MidiBuffer& out);
    void addNoteOn (int note, double ppq, double lengthSteps, const BlockTime& time, int channel, juce::MidiBuffer& out);
    void addClock (const BlockTime& time, juce::MidiBuffer& out);
    static int offsetOf (double ppq, const BlockTime& time);

    std::array<PendingOff, 16> offs {};
    bool wasRunning = false;
    double expectedPpq = -1.0;
    bool realignPending = false;
    int position = -1;
};
} // namespace db01
