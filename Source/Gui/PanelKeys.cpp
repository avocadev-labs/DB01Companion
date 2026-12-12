#include "Gui/PanelKeys.h"

namespace db01
{
bool PanelKeys::keyPressed (const juce::KeyPress& key)
{
    const auto m = key.getModifiers();
    const auto mode = control.mode();
    if (key.getKeyCode() == juce::KeyPress::spaceKey && ! m.isAnyModifierKeyDown())
    {
        control.down ("play", 0, 0.0f, {});
        control.up();
    }
    else if (key.getKeyCode() == juce::KeyPress::returnKey && m.isShiftDown())
    {
        typed.clear();
        control.setKeyboardMode (mode != panel::Mode::keys);
    }
    else if (mode == panel::Mode::keys)
    {
        const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
        const int base = control.keyboardBase();
        if (key.getKeyCode() == juce::KeyPress::escapeKey)
        {
            typed.clear();
            control.setKeyboardMode (false);
        }
        else if (ch == 'z' || ch == 'x')
            control.shiftKeyboard (ch == 'x' ? panel::octave : -panel::octave);
        else if (const auto semitone = panel::keyboardSemitone (ch); semitone.has_value() && typed.count (key.getKeyCode()) == 0)
        {
            typed[key.getKeyCode()] = base + *semitone;
            control.playKey (base + *semitone, true);
        }
        else
            return false;
    }
    else if (mode == panel::Mode::shift
             && (key.getKeyCode() == juce::KeyPress::leftKey || key.getKeyCode() == juce::KeyPress::rightKey))
        control.rotate (key.getKeyCode() == juce::KeyPress::leftKey ? -1 : 1);
    else
        return false;
    return true;
}

bool PanelKeys::keyStateChanged (bool isKeyDown)
{
    if (isKeyDown || typed.empty())
        return false;
    for (auto it = typed.begin(); it != typed.end();)
        if (! juce::KeyPress::isKeyCurrentlyDown (it->first))
        {
            control.playKey (it->second, false);
            it = typed.erase (it);
        }
        else
            ++it;
    return true;
}

void PanelKeys::modifierKeysChanged (const juce::ModifierKeys& modifiers)
{
    control.setShiftHeld (modifiers.isShiftDown());
}
} // namespace db01
