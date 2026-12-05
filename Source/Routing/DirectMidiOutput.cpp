#include "Routing/DirectMidiOutput.h"

namespace db01
{
DirectMidiOutput::DirectMidiOutput()
    : juce::Thread ("DB-01 MIDI sender")
{
    startRealtimeThread (juce::Thread::RealtimeOptions().withPriority (8));
    deviceListConnection = juce::MidiDeviceListConnection::make ([this] { devicesChanged(); });
}

DirectMidiOutput::~DirectMidiOutput()
{
    signalThreadShouldExit();
    dataReady.signal();
    stopThread (1000);
}

juce::Array<juce::MidiDeviceInfo> DirectMidiOutput::availableDestinations()
{
    return juce::MidiOutput::getAvailableDevices();
}

bool DirectMidiOutput::open (const juce::String& newIdentifier)
{
    const juce::ScopedLock lock (portLock);
    port.reset();
    identifier = newIdentifier;
    deviceName.clear();
    lastError.clear();
    if (newIdentifier.isEmpty())
    {
        rememberedName.clear();
        return true;
    }

    for (const auto& device : availableDestinations())
        if (device.identifier == newIdentifier)
            deviceName = rememberedName = device.name;

    port = juce::MidiOutput::openDevice (newIdentifier);
    if (port == nullptr)
        lastError = deviceName.isEmpty() ? "Port not found" : "Could not open " + deviceName;
    return port != nullptr;
}

bool DirectMidiOutput::openByName (const juce::String& name)
{
    for (const auto& device : availableDestinations())
        if (device.name == name)
            return open (device.identifier);
    return false;
}

void DirectMidiOutput::remember (const juce::String& name)
{
    const juce::ScopedLock lock (portLock);
    rememberedName = name;
}

void DirectMidiOutput::devicesChanged()
{
    juce::String wantedName;
    bool present = false;
    {
        const juce::ScopedLock lock (portLock);
        if (rememberedName.isEmpty())
            return;
        wantedName = rememberedName;
        for (const auto& device : availableDestinations())
            present = present || device.identifier == identifier;
        if (! present && port != nullptr)
        {
            port.reset();
            lastError = deviceName + " disconnected";
        }
        if (present && port != nullptr)
            return;
    }
    // Re-plugging can change the CoreMIDI identifier; the name is stable.
    if (present)
        open (identifier);
    else
        for (const auto& device : availableDestinations())
            if (device.name == wantedName)
            {
                open (device.identifier);
                return;
            }
}

juce::String DirectMidiOutput::getIdentifier() const
{
    const juce::ScopedLock lock (portLock);
    return identifier;
}

DirectMidiOutput::Status DirectMidiOutput::getStatus() const
{
    const juce::ScopedLock lock (portLock);
    return { deviceName, port != nullptr, lastError, sentCount.load(), droppedCount.load() };
}

void DirectMidiOutput::push (const juce::MidiBuffer& buffer, double sampleRate) noexcept
{
    const double blockStartMs = juce::Time::getMillisecondCounterHiRes();
    bool any = false;
    for (const auto metadata : buffer)
    {
        if (metadata.numBytes > 3)
            continue; // the DB-01 ignores SysEx
        const auto scope = fifo.write (1);
        if (scope.blockSize1 + scope.blockSize2 == 0)
        {
            droppedCount.fetch_add (1, std::memory_order_relaxed);
            continue;
        }
        auto& slot = slots[static_cast<size_t> (scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)];
        slot.size = static_cast<juce::uint8> (metadata.numBytes);
        slot.dueMs = blockStartMs + metadata.samplePosition * 1000.0 / sampleRate;
        std::copy_n (metadata.data, metadata.numBytes, slot.bytes);
        any = true;
    }
    if (any)
        dataReady.signal();
}

void DirectMidiOutput::run()
{
    while (! threadShouldExit())
    {
        dataReady.wait (50);
        const auto ready = fifo.getNumReady();
        if (ready == 0)
            continue;

        const juce::ScopedLock lock (portLock);
        const auto scope = fifo.read (ready);
        const auto send = [this] (int start, int count) {
            for (int i = start; i < start + count; ++i)
            {
                const auto& slot = slots[static_cast<size_t> (i)];
                if (port == nullptr)
                    continue;
                const double wait = slot.dueMs - juce::Time::getMillisecondCounterHiRes();
                if (wait > 0.2)
                    juce::Time::waitForMillisecondCounter ((juce::uint32) slot.dueMs);
                port->sendMessageNow (juce::MidiMessage (slot.bytes, slot.size));
                sentCount.fetch_add (1, std::memory_order_relaxed);
            }
        };
        send (scope.startIndex1, scope.blockSize1);
        send (scope.startIndex2, scope.blockSize2);
    }
}
} // namespace db01
