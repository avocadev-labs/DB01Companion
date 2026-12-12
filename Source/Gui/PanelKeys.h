#pragma once

#include "Engine/PanelControl.h"
#include <map>

namespace db01
{
/** The computer keyboard on a DB-01 panel, shared by every face (compact and full size) so the shortcuts cannot
    drift: Space = PLAY, Shift held = the SHIFT layer, Shift + Enter = keyboard mode (Live's layout, Z / X octave,
    Esc leaves), Shift + arrows = rotate. A face forwards its key events here and repaints when one is handled.
    Keeps which key codes sound which notes, so an octave change can't strand a note. */
class PanelKeys
{
public:
    explicit PanelKeys (PanelControl& panelControl) : control (panelControl) {}

    /** @returns true when the key was handled */
    bool keyPressed (const juce::KeyPress& key);
    /** @returns true when a held note was released */
    bool keyStateChanged (bool isKeyDown);
    void modifierKeysChanged (const juce::ModifierKeys& modifiers);

private:
    PanelControl& control;
    std::map<int, int> typed;  // key code -> note
};
} // namespace db01
