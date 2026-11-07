#pragma once
#include <juce_events/juce_events.h>

namespace db01
{
class PluginProcessor;

/** NOTE LINK: moves the notes the DB-01 plays itself (ReturnMonitor) into the companion pattern on the message
    thread, a few times per frame. Stored untransposed, so playback repeats what the unit played. */
class NoteLinkTimer : private juce::Timer
{
public:
    explicit NoteLinkTimer (PluginProcessor& processor);
    ~NoteLinkTimer() override;

private:
    void timerCallback() override;
    PluginProcessor& proc;
};
} // namespace db01
