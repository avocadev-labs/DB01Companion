#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <deque>

namespace db01
{
/** Recent MIDI in both directions, for the MON window. Two producers (the audio thread logs what goes out, the
    MIDI input thread what the DB-01 sends back), each with its own lock-free ring; one consumer on the message
    thread. Clock and Active Sensing are only counted, so a running clock can't push everything else out. */
class MidiLog
{
public:
    enum class Dir { in, out };

    struct Entry
    {
        double atMs = 0.0;
        Dir dir = Dir::out;
        std::array<juce::uint8, 3> bytes {};
        int size = 0;
    };

    static constexpr size_t historySize = 200;

    /** Audio thread: logs every short message in the block. Never blocks or allocates.
        @param block  what is about to go to the DB-01
        @param nowMs  Time::getMillisecondCounterHiRes() */
    void logOut (const juce::MidiBuffer& block, double nowMs) noexcept;

    /** MIDI input thread: logs one received message. Never blocks or allocates. */
    void logIn (const juce::MidiMessage& message, double nowMs) noexcept;

    /** Message thread only: moves new entries into the history.
        @returns the history, oldest first, at most historySize entries */
    const std::deque<Entry>& drain();

    juce::uint64 clocksOut() const noexcept { return outClocks.load(); }
    juce::uint64 clocksIn() const noexcept { return inClocks.load(); }

    /** A short readable form: "PC 3 ch1", "CC32=2 ch1", "note C2 ch1", "Start". */
    static juce::String describe (const juce::MidiMessage& message);

    /** When each kind of message last passed in one direction, and the last non-clock one as text. A note-on heard
        at any velocity but ours is tagged as the DB-01's own (its OUT sends 127; our notes echo back at
        config::velocity through its THRU). Message thread. */
    struct Activity
    {
        double noteAt = -1.0e12, clockAt = -1.0e12, transportAt = -1.0e12;
        juce::String last;
    };
    Activity activity (Dir dir) const;

private:
    struct Ring
    {
        juce::AbstractFifo fifo { 256 };
        std::array<Entry, 256> slots {};
        void push (const Entry& entry) noexcept;
    };

    static bool counted (juce::uint8 status) noexcept { return status == 0xF8 || status == 0xFE; }

    Ring inRing, outRing;
    std::atomic<juce::uint64> inClocks { 0 }, outClocks { 0 };
    struct Marks
    {
        std::atomic<double> note { -1.0e12 }, clock { -1.0e12 }, transport { -1.0e12 };
        std::atomic<juce::uint32> last { 0 };   // size << 24 | b0 << 16 | b1 << 8 | b2, 0 = nothing yet
    };
    Marks inMarks, outMarks;
    static void mark (Marks& m, const juce::uint8* bytes, int size, double nowMs) noexcept;
    std::deque<Entry> history;
};
} // namespace db01
