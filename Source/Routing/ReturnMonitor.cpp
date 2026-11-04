#include "Routing/ReturnMonitor.h"
#include "Core/PanelModel.h"

namespace db01
{
namespace
{
    constexpr double clockGapMs = 500.0; // a pause this long between pulses restarts the tempo estimate

    juce::String describe (const juce::MidiMessage& m)
    {
        const auto chan = " ch" + juce::String (m.getChannel());
        if (m.isNoteOn())
            return "note " + panel::noteName (m.getNoteNumber()) + chan;
        if (m.isNoteOff())
            return "off " + panel::noteName (m.getNoteNumber()) + chan;
        if (m.isController())
            return "CC" + juce::String (m.getControllerNumber()) + "=" + juce::String (m.getControllerValue()) + chan;
        if (m.isProgramChange())
            return "PC " + juce::String (m.getProgramChangeNumber()) + chan;
        if (m.isPitchWheel())
            return "bend" + chan;
        return "0x" + juce::String::toHexString ((int) m.getRawData()[0]);
    }
} // namespace

ReturnMonitor::ReturnMonitor() = default;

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
    s.messages = messages.load();
    const juce::SpinLock::ScopedLockType lock (textLock);
    s.state = state;
    s.last = last;
    return s;
}

void ReturnMonitor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& message)
{
    handle (message, juce::Time::getMillisecondCounterHiRes());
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
    const juce::SpinLock::ScopedLockType lock (textLock);
    last = describe (m);
}
} // namespace db01
