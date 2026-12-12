// EditorCheck: the real editor on a real window, driven through its peer the way the OS delivers keys. Checks that
// the view keys (⌘1 / ⌘2) switch between COMPACT and FULL SIZE, that each view comes back at its own size, that
// something keeps keyboard focus after a switch (or the next key would be lost), and that the Mac-wide settings
// remember the choice. The user's own Settings.xml is put back afterwards. Exit code = number of failures.
#include "Gui/PluginEditor.h"
#include <iostream>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::cout << (ok ? "PASS  " : "FAIL  ") << what << "\n";
    failures += ok ? 0 : 1;
}

juce::String sizeOf (const juce::Component& c) { return juce::String (c.getWidth()) + " x " + juce::String (c.getHeight()); }

void checkSize (const juce::Component& c, int w, int h, const char* what)
{
    const bool ok = c.getWidth() == w && c.getHeight() == h;
    std::cout << (ok ? "PASS  " : "FAIL  ") << what << (ok ? "" : juce::String ("  (got " + sizeOf (c) + ")").toRawUTF8()) << "\n";
    failures += ok ? 0 : 1;
}

void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

/** A key with Command held, delivered to the window like the OS would. @returns true when a component took it */
bool commandKey (juce::Component& inWindow, int keyCode)
{
    auto* peer = inWindow.getPeer();
    return peer != nullptr && peer->handleKeyPress (juce::KeyPress (keyCode, juce::ModifierKeys::commandModifier, 0));
}

bool focused() { return juce::Component::getCurrentlyFocusedComponent() != nullptr; }
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto settingsFile = db01::AppSettings::defaultFile();
    const auto userSettings = db01::AppSettings::load (settingsFile);
    const bool hadSettings = settingsFile.existsAsFile();

    db01::PluginProcessor proc;
    proc.setOutput (db01::PluginProcessor::Output::host, "DB-01");
    proc.setUiMode (db01::UiMode::compact);
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setVisible (true);
    // frameless, like a host's plug-in view: a title bar would take its height out of the editor's first layout
    editor->addToDesktop (juce::ComponentPeer::windowIsResizable);
    pump (200);
    checkSize (*editor, 1260, 169, "compact opens at 1260 x 169");

    // a host gives focus when the user clicks the face; the editor has no window of its own there
    editor->getChildComponent (0)->grabKeyboardFocus();
    pump (50);
    check (focused(), "the face takes focus");

    check (commandKey (*editor, '2'), "cmd-2 is taken");
    pump (200);
    check (proc.uiMode() == db01::UiMode::full, "cmd-2 switches the processor to FULL SIZE");
    checkSize (*editor, 1260, 720, "FULL SIZE opens at its default 1260 x 720");
    check (focused(), "something keeps focus in FULL SIZE");
    check (db01::AppSettings::load (settingsFile).uiMode == db01::UiMode::full, "the Mac-wide settings remember FULL SIZE");

    editor->setSize (1400, 800);
    pump (50);
    check (commandKey (*editor, '1'), "cmd-1 is taken");
    pump (200);
    check (proc.uiMode() == db01::UiMode::compact, "cmd-1 returns to COMPACT");
    checkSize (*editor, 1260, 169, "COMPACT comes back at the size it was left");
    check (focused(), "the face has focus again");

    check (commandKey (*editor, '2'), "cmd-2 again is taken");
    pump (200);
    checkSize (*editor, 1400, 800, "FULL SIZE comes back at the size it was left");
    check (! commandKey (*editor, '3'), "other command keys are left to the host");

    editor.reset();
    if (hadSettings)
        userSettings.save (settingsFile);
    else
        settingsFile.deleteFile();
    std::cout << (failures == 0 ? "ALL CHECKS PASSED" : "CHECKS FAILED") << std::endl;
    return failures;
}
