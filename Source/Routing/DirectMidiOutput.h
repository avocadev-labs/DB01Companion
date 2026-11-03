#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <atomic>

namespace db01
{
/** A CoreMIDI destination opened by the app itself (standalone output, or the plug-in's
    physical-output bridge when a host doesn't route plug-in MIDI out).

    The audio thread only pushes short messages into a lock-free FIFO; a sender thread
    drains it to the port, so a slow driver never blocks audio. Status reports what this
    side knows (port open, messages handed to CoreMIDI) and never claims the DB-01
    received anything (the return path does that). */
class DirectMidiOutput : private juce::Thread
{
public:
    struct Status
    {
        juce::String deviceName;   ///< empty when no port is selected
        bool isOpen = false;
        juce::String error;        ///< set when opening failed or the port vanished
        juce::uint64 sent = 0;     ///< messages handed to CoreMIDI
        juce::uint64 dropped = 0;  ///< FIFO overflows
    };

    DirectMidiOutput();
    ~DirectMidiOutput() override;

    /** Lists the CoreMIDI destinations: hardware (e.g. DOREMiDi), and virtual ports such as
        the named ports Avocado MIDI Hub's MIDI Identity publishes ("DB-01"). */
    static juce::Array<juce::MidiDeviceInfo> availableDestinations();

    /** Opens the destination with this identifier, or closes the port for an empty one.
        Message thread only.
        @returns true when the port is open afterwards (or closed on request). */
    bool open (const juce::String& identifier);

    /** Opens the first destination whose name equals @p name, e.g. after a reconnect. */
    bool openByName (const juce::String& name);

    /** Remembers a port name to reopen automatically when it appears (e.g. a cable plugged
        in after launch). open() remembers the name of whatever it opens. */
    void remember (const juce::String& name);

    juce::String getIdentifier() const;
    Status getStatus() const;

    /** Queues every short message of @p buffer, each due at its sample offset after the block's start, so notes
        keep their place inside the block. Real-time safe; drops on overflow.
        @param buffer the block's messages
        @param sampleRate converts sample offsets to milliseconds */
    void push (const juce::MidiBuffer& buffer, double sampleRate) noexcept;

private:
    struct ShortMessage
    {
        juce::uint8 bytes[3] {};
        juce::uint8 size = 0;
        double dueMs = 0.0; ///< juce::Time::getMillisecondCounterHiRes() at which to send
    };

    void run() override;
    /** CoreMIDI setup changed: drop a vanished port, reopen the chosen one when it returns. */
    void devicesChanged();

    static constexpr int fifoSize = 2048;
    juce::AbstractFifo fifo { fifoSize };
    std::array<ShortMessage, fifoSize> slots;
    juce::WaitableEvent dataReady;

    mutable juce::CriticalSection portLock; // guards port + identity, never taken on audio thread
    std::unique_ptr<juce::MidiOutput> port;
    juce::String identifier, deviceName, lastError;
    juce::String rememberedName; ///< survives a missing port, for hot-plug reopen
    juce::MidiDeviceListConnection deviceListConnection;

    std::atomic<juce::uint64> sentCount { 0 }, droppedCount { 0 };
};
} // namespace db01
