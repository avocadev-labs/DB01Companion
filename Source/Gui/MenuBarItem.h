#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

namespace db01
{
/** The standalone app's menu-bar mark, beside the AR and OT knobs of the Rytm and Octatrack monitors: a round knob with
    "DB" in the unit's own lettering and the one o'clock indicator dot cut out. Left-click shows or hides the window,
    right-click offers Show/Hide and Quit. */
class MenuBarItem : public juce::SystemTrayIconComponent
{
public:
    /** @param window the app's main window, toggled by a click */
    explicit MenuBarItem (juce::Component& window);

    /** The knob badge as a template image: opaque knob, transparent letters and dot.
        @param px side length in pixels
        @returns a square ARGB image */
    static juce::Image badge (int px);

    void mouseDown (const juce::MouseEvent&) override;

private:
    void toggleWindow();

    juce::Component& window;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MenuBarItem)
};
} // namespace db01
