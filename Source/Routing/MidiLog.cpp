#include "Routing/MidiLog.h"
#include "Core/PanelModel.h"

namespace db01
{
void MidiLog::Ring::push (const Entry& entry) noexcept
{
    const auto scope = fifo.write (1);
    if (scope.blockSize1 > 0)
        slots[(size_t) scope.startIndex1] = entry;
    else if (scope.blockSize2 > 0)
        slots[(size_t) scope.startIndex2] = entry;
}

void MidiLog::logOut (const juce::MidiBuffer& block, double nowMs) noexcept
{
    for (const auto metadata : block)
    {
        if (metadata.numBytes < 1 || metadata.numBytes > 3)
            continue;
        if (counted (metadata.data[0]))
        {
            if (metadata.data[0] == 0xF8)
                outClocks.fetch_add (1);
            continue;
        }
        Entry e { nowMs, Dir::out, {}, metadata.numBytes };
        std::copy_n (metadata.data, metadata.numBytes, e.bytes.begin());
        outRing.push (e);
    }
}

void MidiLog::logIn (const juce::MidiMessage& message, double nowMs) noexcept
{
    const int size = message.getRawDataSize();
    if (size < 1 || size > 3)
        return;
    const auto* raw = message.getRawData();
    if (counted (raw[0]))
    {
        if (raw[0] == 0xF8)
            inClocks.fetch_add (1);
        return;
    }
    Entry e { nowMs, Dir::in, {}, size };
    std::copy_n (raw, size, e.bytes.begin());
    inRing.push (e);
}

const std::deque<MidiLog::Entry>& MidiLog::drain()
{
    // Merge the two rings by time so a request and its reply read in order.
    std::vector<Entry> fresh;
    for (auto* ring : { &inRing, &outRing })
    {
        const auto scope = ring->fifo.read (ring->fifo.getNumReady());
        for (int i = 0; i < scope.blockSize1; ++i)
            fresh.push_back (ring->slots[(size_t) (scope.startIndex1 + i)]);
        for (int i = 0; i < scope.blockSize2; ++i)
            fresh.push_back (ring->slots[(size_t) (scope.startIndex2 + i)]);
    }
    std::stable_sort (fresh.begin(), fresh.end(), [] (const Entry& a, const Entry& b) { return a.atMs < b.atMs; });
    for (const auto& e : fresh)
        history.push_back (e);
    while (history.size() > historySize)
        history.pop_front();
    return history;
}

juce::String MidiLog::describe (const juce::MidiMessage& m)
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
        return "bend " + juce::String (m.getPitchWheelValue() - 8192) + chan;
    if (m.isMidiStart())
        return "Start";
    if (m.isMidiContinue())
        return "Continue";
    if (m.isMidiStop())
        return "Stop";
    return "0x" + juce::String::toHexString ((int) m.getRawData()[0]);
}
} // namespace db01
