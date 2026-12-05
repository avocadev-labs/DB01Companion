#pragma once

#include "Gui/PanelView.h"
#include "Gui/MenuBarItem.h"
#include "Gui/PerfView.h"
#include "Gui/MonitorView.h"

namespace db01
{
/** The plug-in window: the DB-01 face, scaled with a fixed aspect ratio, plus the ROUTE menu and the PERF window. */
class PluginEditor : public juce::AudioProcessorEditor
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    void parentHierarchyChanged() override;

private:
    /** ROUTE: where the companion's MIDI goes, and where it listens for the DB-01's own MIDI OUT. */
    void showRouteMenu (juce::Point<int> at);
    void togglePerf();
    void toggleMonitor();

    PluginProcessor& proc;
    PanelView panel;
    std::unique_ptr<PerfWindow> perf;
    std::unique_ptr<MonitorWindow> monitor;
    std::unique_ptr<MenuBarItem> menuBarItem;  ///< standalone only

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
} // namespace db01
