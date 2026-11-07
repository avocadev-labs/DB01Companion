#pragma once

#include "Routing/MidiLog.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>

namespace db01
{
/** Listens on the DB-01's MIDI OUT (the IN of the interface it is cabled to) and keeps what it reports: transport
    messages, its clock tempo, and when it was last heard. Listen-only: it never opens a second route to the
    hardware. MIDI callbacks write atomics and a lock-guarded text; the panel reads a Snapshot. */
class ReturnMonitor : private juce::MidiInputCallback
{
public:
    struct Snapshot
    {
        juce::String inputName;       ///< empty when no input is open
        juce::String state;           ///< "start" | "continue" | "stop" | ""
        double stateAt = -1.0e12;     ///< Time::getMillisecondCounterHiRes() of the transport message
        double clockBpm = 0.0;
        double clockAt = -1.0e12;
        double heardAt = -1.0e12;     ///< any message
        juce::uint64 messages = 0;
        juce::String last;            ///< short description of the last channel message
        double hardwareNoteAt = -1.0e12;   ///< last note-on at a velocity other than ours = the DB-01's own
    };

    /** @param logTo  also records every received message for the MON window (may be null) */
    explicit ReturnMonitor (MidiLog* logTo = nullptr);
    ~ReturnMonitor() override;

    /** Opens the input with this name (or closes it for an empty one). Message thread only.
        @returns true when an input is open afterwards */
    bool open (const juce::String& name);

    Snapshot snapshot() const;

    enum class Transport { none, start, cont, stop };
    /** The DB-01's last transport key; `seq` bumps on every Start/Continue/Stop. */
    struct TransportEvent
    {
        juce::uint32 seq = 0;
        Transport kind = Transport::none;
    };
    /** Lock-free (one packed atomic), so the audio thread can poll it. */
    TransportEvent lastTransport() const noexcept
    {
        const auto v = transport.load();
        return { v >> 2, (Transport) (v & 3) };
    }

    /** A note the DB-01 played itself. Its OUT sends every note-on at velocity 127, while our own notes come back
        through its THRU at config::velocity, so the velocity tells them apart. */
    struct HardwareNote
    {
        int note = 0;
        int channel = 1;
        double atMs = 0.0;   ///< Time::getMillisecondCounterHiRes() when it was heard
    };

    /** Takes the oldest hardware note not yet read (one reader). @returns false when none is waiting */
    bool popHardwareNote (HardwareNote& out) noexcept;

    /** One received message turned into the facts above. Public for the unit tests. */
    void handle (const juce::MidiMessage& message, double nowMs);

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message) override;

    MidiLog* log;
    std::unique_ptr<juce::MidiInput> input;
    juce::String inputName;

    mutable juce::SpinLock textLock;
    juce::String state, last;
    std::atomic<double> stateAt { -1.0e12 }, clockAt { -1.0e12 }, heardAt { -1.0e12 }, clockBpm { 0.0 }, hardwareNoteAt { -1.0e12 };
    std::atomic<juce::uint64> messages { 0 };
    std::atomic<juce::uint32> transport { 0 }; // seq << 2 | Transport
    void pushHardwareNote (const HardwareNote& note) noexcept;
    juce::AbstractFifo noteFifo { 64 };
    std::array<HardwareNote, 64> noteSlots {};

    // clock tempo: the time of the pulse 24 pulses ago (one quarter note), kept in a ring
    std::array<double, 25> pulses {};
    int pulseCount = 0;
};
} // namespace db01
