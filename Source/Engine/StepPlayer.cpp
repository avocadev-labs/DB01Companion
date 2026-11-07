#include "Engine/StepPlayer.h"
#include "Core/MidiBytes.h"
#include <cmath>

namespace db01
{
namespace
{
    constexpr double ppqPerStep = config::ppqPerStep;
    constexpr double ppqPerBar = 4.0;
    // A playhead this far from where the last block ended is a jump (loop, locate), not a continuation.
    constexpr double jumpTolerance = 1.0e-3;

    void addBytes (juce::MidiBuffer& out, const midibytes::Bytes& bytes, int offset)
    {
        out.addEvent (juce::MidiMessage (bytes.data(), (int) bytes.size()), offset);
    }

    void addByte (juce::MidiBuffer& out, juce::uint8 byte, int offset)
    {
        out.addEvent (juce::MidiMessage (byte), offset);
    }
} // namespace

EventTable EventTable::fromPattern (const Pattern& p)
{
    EventTable table;
    table.length = p.length;
    for (const auto& e : pattern::playEvents (p, 0))
        table.cells[(size_t) e.step] = { true, e.note, e.length };
    return table;
}

int StepPlayer::patternSendOffset (const BlockTime& time)
{
    constexpr double lead = 0.25; // one 16th, in quarter notes
    double sendAt = std::floor (time.ppqStart / ppqPerBar + 1.0) * ppqPerBar - lead;
    if (sendAt < time.ppqStart - jumpTolerance)
        sendAt += ppqPerBar;
    const double ppqEnd = time.ppqStart + time.numSamples / time.sampleRate * time.bpm / 60.0;
    return sendAt < ppqEnd ? offsetOf (std::max (sendAt, time.ppqStart), time) : -1;
}

int StepPlayer::offsetOf (double ppq, const BlockTime& time)
{
    const double samples = (ppq - time.ppqStart) * 60.0 / time.bpm * time.sampleRate;
    return juce::jlimit (0, juce::jmax (0, time.numSamples - 1), (int) std::floor (samples));
}

void StepPlayer::render (const BlockTime& time, const EventTable& table, int transpose, int channel, bool clockOut, bool seqOn,
                         juce::MidiBuffer& out)
{
    if (! time.running)
    {
        if (realignPending)
        {
            addByte (out, 0xFC, 0);
            realignPending = false;
        }
        if (wasRunning)
        {
            releaseAll (channel, out, 0);
            if (clockOut)
                addByte (out, 0xFC, 0);
        }
        wasRunning = false;
        position = -1;
        expectedPpq = -1.0;
        return;
    }

    const double ppqLength = time.numSamples / time.sampleRate * time.bpm / 60.0;
    const double ppqEnd = time.ppqStart + ppqLength;
    const bool jumped = wasRunning && std::abs (time.ppqStart - expectedPpq) > jumpTolerance;
    if (jumped)
        releaseAll (channel, out, 0);

    if (clockOut && ! wasRunning)
        addByte (out, time.ppqStart < jumpTolerance ? 0xFA : 0xFB, 0);

    if (realignPending)
    {
        const double bar = std::ceil (time.ppqStart / ppqPerBar - jumpTolerance) * ppqPerBar;
        if (bar < ppqEnd)
        {
            const int at = offsetOf (bar, time);
            addByte (out, 0xFC, at);
            addByte (out, 0xFA, at);
            realignPending = false;
        }
    }

    if (clockOut)
        addClock (time, out);

    flushOffsBefore (ppqEnd, time, channel, out);

    const int length = juce::jlimit (1, config::maxSteps, table.length);
    const auto firstStep = (int) std::ceil (time.ppqStart / ppqPerStep - jumpTolerance);
    for (auto step = firstStep; (double) step * ppqPerStep < ppqEnd; ++step)
    {
        const int inPattern = step % length;
        const auto& cell = table.cells[(size_t) inPattern];
        if (seqOn && cell.on)
            addNoteOn (juce::jlimit (0, 127, cell.note + transpose), (double) step * ppqPerStep, cell.length, time, channel, out);
        // Offs that fall due inside this block after the new note-on are sent once it is placed.
        flushOffsBefore (ppqEnd, time, channel, out);
    }

    position = (int) std::floor (ppqEnd / ppqPerStep - jumpTolerance) % length;
    if (! seqOn)
        position = -1;
    wasRunning = true;
    expectedPpq = ppqEnd;
}

void StepPlayer::addNoteOn (int note, double ppq, double lengthSteps, const BlockTime& time, int channel,
                            juce::MidiBuffer& out)
{
    const int at = offsetOf (ppq, time);
    // A note still held on the same pitch (a tie across the loop point) would swallow the new note-on.
    for (auto& off : offs)
        if (off.note == note)
        {
            addBytes (out, midibytes::noteOff (channel, note), at);
            off.note = -1;
        }
    addBytes (out, midibytes::noteOn (channel, note), at);

    const double offPpq = ppq + lengthSteps * ppqPerStep;
    for (auto& off : offs)
        if (off.note < 0)
        {
            off = { note, offPpq };
            return;
        }
    // No free slot: release at once rather than hang a note.
    addBytes (out, midibytes::noteOff (channel, note), at);
}

void StepPlayer::flushOffsBefore (double ppqEnd, const BlockTime& time, int channel, juce::MidiBuffer& out)
{
    for (auto& off : offs)
        if (off.note >= 0 && off.ppq < ppqEnd)
        {
            addBytes (out, midibytes::noteOff (channel, off.note), offsetOf (off.ppq, time));
            off.note = -1;
        }
}

void StepPlayer::addClock (const BlockTime& time, juce::MidiBuffer& out)
{
    const double ppqEnd = time.ppqStart + time.numSamples / time.sampleRate * time.bpm / 60.0;
    const double tick = 1.0 / config::clockPpqn;
    for (auto n = (int) std::ceil (time.ppqStart / tick - jumpTolerance); (double) n * tick < ppqEnd; ++n)
        addByte (out, 0xF8, offsetOf ((double) n * tick, time));
}

void StepPlayer::releaseAll (int channel, juce::MidiBuffer& out, int sampleOffset)
{
    for (auto& off : offs)
        if (off.note >= 0)
        {
            addBytes (out, midibytes::noteOff (channel, off.note), sampleOffset);
            off.note = -1;
        }
}
} // namespace db01
