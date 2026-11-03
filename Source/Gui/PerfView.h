#pragma once

#include "Gui/PanelView.h"

namespace db01
{
/** The floating PERF window: big BPM, DB-01 pattern, slot, bar.beat, run word, the DB-01's own state and 16 step
    lamps, readable from across the room. Reads the panel's fields; it has no controls. */
class PerfView : public juce::Component, private juce::Timer
{
public:
    explicit PerfView (PanelView& panel);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    PanelView& source;
    PanelView::PerfFields fields;
};

/** A window that floats over the host and closes itself (it is only hidden, the editor owns it). */
class PerfWindow : public juce::DocumentWindow
{
public:
    explicit PerfWindow (PanelView& panel);
    void closeButtonPressed() override { setVisible (false); }
};
} // namespace db01
