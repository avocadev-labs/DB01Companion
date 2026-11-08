#pragma once

#include "Gui/FullSizeView.h"
#include "Gui/PanelView.h"
#include "Gui/MenuBarItem.h"
#include "Gui/PerfView.h"
#include "Gui/MonitorView.h"

namespace db01
{
/** The plug-in window in one of two presentations of the same processor: the compact DB-01 face, scaled with a
    fixed aspect ratio, or the full-size frame (Gui/FullSizeView). Plus the ROUTE menu and the PERF / MON windows.
    ⌘1 / ⌘2 switch; the choice is saved with the instance and remembered Mac-wide for the next one. */
class PluginEditor : public juce::AudioProcessorEditor, private juce::ChangeListener
{
public:
    explicit PluginEditor (PluginProcessor&);
    ~PluginEditor() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    void parentHierarchyChanged() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    /** ROUTE: where the companion's MIDI goes, and where it listens for the DB-01's own MIDI OUT. */
    void showRouteMenu (juce::Point<int> at);
    void togglePerf();
    void toggleMonitor();
    /** The user picked a mode: the processor keeps it, AppSettings remembers it for the next instance. */
    void chooseUiMode (UiMode mode);
    /** Shows the processor's mode: visibility, size limits and the window size the mode was last left at. */
    void applyUiMode();
    void changeListenerCallback (juce::ChangeBroadcaster*) override;

    PluginProcessor& proc;
    PanelView panel;
    std::unique_ptr<FullSizeView> full;   ///< built on first use
    UiMode shownMode = UiMode::compact;
    juce::Point<int> compactSize { (int) PanelView::width, (int) PanelView::height };
    juce::Point<int> fullSize { FullSizeView::defaultWidth, FullSizeView::defaultHeight };
    std::unique_ptr<PerfWindow> perf;
    std::unique_ptr<MonitorWindow> monitor;
    std::unique_ptr<MenuBarItem> menuBarItem;  ///< standalone only

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditor)
};
} // namespace db01
