#pragma once

#include "Routing/MidiLog.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace db01
{
/** The MON window: the last messages sent to and heard from the DB-01, newest on top, for debugging pattern
    changes and transport. Clock is shown as a running count in the header, not as rows. */
class MonitorView : public juce::Component, private juce::Timer
{
public:
    explicit MonitorView (MidiLog& log);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    MidiLog& log;
};

/** A window that floats over the host and closes itself (it is only hidden, the editor owns it). */
class MonitorWindow : public juce::DocumentWindow
{
public:
    explicit MonitorWindow (MidiLog& log);
    void closeButtonPressed() override { setVisible (false); }
};
} // namespace db01
