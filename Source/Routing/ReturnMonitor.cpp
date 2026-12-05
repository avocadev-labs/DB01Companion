#include "Routing/ReturnMonitor.h"
#include "Core/Config.h"

namespace db01
{
namespace
{
    constexpr double clockGapMs = 500.0; // a pause this long between pulses restarts the tempo estimate
} // namespace

ReturnMonitor::ReturnMonitor (MidiLog* logTo) : log (logTo) {}

ReturnMonitor::~ReturnMonitor()
{
    if (input != nullptr)
        input->stop();
}

bool ReturnMonitor::open (const juce::String& name)
{
    if (name == inputName && (input != nullptr || name.isEmpty()))
        return input != nullptr;
    if (input != nullptr)
        input->stop();
    input.reset();
    inputName.clear();
    for (const auto& device : juce::MidiInput::getAvailableDevices())
        if (name.isNotEmpty() && device.name == name)
        {
            input = juce::MidiInput::openDevice (device.identifier, this);
            if (input != nullptr)
            {
                inputName = name;
                input->start();
            }
            break;
        }
    return input != nullptr;
}

ReturnMonitor::Snapshot ReturnMonitor::snapshot() const
{
    Snapshot s;
    s.inputName = inputName;
    s.stateAt = stateAt.load();
    s.clockBpm = clockBpm.load();
    s.clockAt = clockAt.load();
    s.heardAt = heardAt.load();
    s.hardwareNoteAt = hardwareNoteAt.load();
    s.messages = messages.load();
    const juce::SpinLock::ScopedLockType lock (textLock);
    s.state = state;
    s.last = last;
    return s;
}

void ReturnMonitor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (log != nullptr)
        log->logIn (message, now);
    handle (message, now);
}

void ReturnMonitor::handle (const juce::MidiMessage& m, double nowMs)
{
    messages.fetch_add (1);
    if (m.isMidiClock())
    {
        if (pulseCount > 0 && nowMs - pulses[(size_t) ((pulseCount - 1) % (int) pulses.size())] > clockGapMs)
            pulseCount = 0;
        pulses[(size_t) (pulseCount % (int) pulses.size())] = nowMs;
        ++pulseCount;
        if (pulseCount >= (int) pulses.size())
        {
            const double quarter = nowMs - pulses[(size_t) ((pulseCount - (int) pulses.size()) % (int) pulses.size())];
            if (quarter > 0)
                clockBpm = 60000.0 / quarter;
        }
        clockAt = nowMs;
        heardAt = nowMs;
        return;
    }
    heardAt = nowMs;
    if (m.isMidiStart() || m.isMidiContinue() || m.isMidiStop())
    {
        const juce::SpinLock::ScopedLockType lock (textLock);
        state = m.isMidiStart() ? "start" : m.isMidiContinue() ? "continue" : "stop";
        stateAt = nowMs;
        const auto kind = m.isMidiStart() ? Transport::start : m.isMidiContinue() ? Transport::cont : Transport::stop;
        transport = (((transport.load() >> 2) + 1) << 2) | (juce::uint32) kind;
        return;
    }
    if (m.isActiveSense() || m.isSysEx())
        return;
    if (m.isNoteOn() && m.getVelocity() != config::velocity)
    {
        hardwareNoteAt = nowMs;
        pushHardwareNote ({ m.getNoteNumber(), m.getChannel(), nowMs });
    }
    const juce::SpinLock::ScopedLockType lock (textLock);
    last = MidiLog::describe (m);
}
} // namespace db01

namespace db01
{
// A full ring drops the newest note: a stall on the reader is not worth blocking the MIDI thread for.
void ReturnMonitor::pushHardwareNote (const HardwareNote& note) noexcept
{
    const auto scope = noteFifo.write (1);
    if (scope.blockSize1 == 1)
        noteSlots[(size_t) scope.startIndex1] = note;
}

bool ReturnMonitor::popHardwareNote (HardwareNote& out) noexcept
{
    const auto scope = noteFifo.read (1);
    if (scope.blockSize1 != 1)
        return false;
    out = noteSlots[(size_t) scope.startIndex1];
    return true;
}
} // namespace db01
