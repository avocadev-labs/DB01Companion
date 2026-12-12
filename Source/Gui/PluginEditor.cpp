#include "Gui/PluginEditor.h"
#if JucePlugin_Build_Standalone
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace db01
{
PluginEditor::PluginEditor (PluginProcessor& p) : AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.onRoute = [this] (juce::Point<int> at) { showRouteMenu (at); };
    panel.onPerf = [this] { togglePerf(); };
    panel.onMonitor = [this] { toggleMonitor(); };
    setResizable (true, true);
    shownMode = proc.uiMode();
    applyUiMode();
    proc.uiModeChanged.addChangeListener (this);
}

PluginEditor::~PluginEditor()
{
    proc.uiModeChanged.removeChangeListener (this);
}

void PluginEditor::paint (juce::Graphics& g) { g.fillAll (draw::colour::black); }

void PluginEditor::resized()
{
    // each mode keeps the size it was last left at, so switching back lands where the user had it
    (shownMode == UiMode::compact ? compactSize : fullSize) = { getWidth(), getHeight() };
    panel.setBounds (getLocalBounds());
    if (full != nullptr)
        full->setBounds (getLocalBounds());
}

// ---------------------------------------------------------------------------- UI mode

void PluginEditor::applyUiMode()
{
    const bool compact = shownMode == UiMode::compact;
    if (! compact && full == nullptr)
    {
        full = std::make_unique<FullSizeView> (proc);
        full->onCompact = [this] { chooseUiMode (UiMode::compact); };
        addChildComponent (*full);
    }
    panel.setVisible (compact);
    if (full != nullptr)
        full->setVisible (! compact);
    // The target size is taken before the limits change: setResizeLimits constrains the current size at once, and
    // resized() would record that intermediate size as the mode's. The aspect ratio changes before the size, or the
    // constrainer would force the old shape on the new size.
    const auto target = compact ? compactSize : fullSize;
    if (compact)
    {
        getConstrainer()->setFixedAspectRatio (PanelView::width / PanelView::height);
        setResizeLimits (945, 127, 2520, 338);
    }
    else
    {
        getConstrainer()->setFixedAspectRatio (0.0);
        setResizeLimits (FullSizeView::minWidth, FullSizeView::minHeight, 4000, 3000);
    }
    setSize (target.x, target.y);
    (compact ? static_cast<juce::Component&> (panel) : *full).grabKeyboardFocus();
}

void PluginEditor::chooseUiMode (UiMode mode)
{
    proc.setUiMode (mode);
    auto settings = AppSettings::load (AppSettings::defaultFile());
    settings.uiMode = mode;
    settings.save (AppSettings::defaultFile());
}

void PluginEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (proc.uiMode() == shownMode)
        return;
    shownMode = proc.uiMode();
    applyUiMode();
}

bool PluginEditor::keyPressed (const juce::KeyPress& key)
{
    const auto m = key.getModifiers();
    if (! m.isCommandDown() || m.isShiftDown() || m.isAltDown() || m.isCtrlDown())
        return false;
    if (key.getKeyCode() == '1')
        chooseUiMode (UiMode::compact);
    else if (key.getKeyCode() == '2')
        chooseUiMode (UiMode::full);
    else
        return false;
    return true;
}

void PluginEditor::parentHierarchyChanged()
{
    // The standalone wrapper draws its own title bar, which doesn't drag, snap or tile like a Mac window. Switch to the
    // native one; the audio device setting moves into the ROUTE menu. The app also gets its DB knob in the menu bar.
    if (proc.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
        return;
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<PluginEditor> (this)] {
        if (safe == nullptr)
            return;
        auto* window = safe->findParentComponentOfClass<juce::DocumentWindow>();
        if (window == nullptr)
            return;
        if (! window->isUsingNativeTitleBar())
        {
            window->setUsingNativeTitleBar (true);
            safe->panel.grabKeyboardFocus();
        }
        if (safe->menuBarItem == nullptr)
            safe->menuBarItem = std::make_unique<MenuBarItem> (*window);
    });
}

void PluginEditor::togglePerf()
{
    if (perf == nullptr)
        perf = std::make_unique<PerfWindow> (panel);
    perf->setVisible (! perf->isVisible());
    if (perf->isVisible())
        perf->toFront (false);
}

void PluginEditor::toggleMonitor()
{
    if (monitor == nullptr)
        monitor = std::make_unique<MonitorWindow> (proc.midiLog());
    monitor->setVisible (! monitor->isVisible());
    if (monitor->isVisible())
        monitor->toFront (false);
}

void PluginEditor::showRouteMenu (juce::Point<int> at)
{
    using Output = PluginProcessor::Output;
    juce::PopupMenu menu;
    const bool direct = proc.output() == Output::direct;
    menu.addSectionHeader ("SEND TO");
    int id = 1;
    juce::StringArray outputs;
    for (const auto& d : DirectMidiOutput::availableDestinations())
    {
        outputs.add (d.name);
        const bool identity = d.name == config::portName;
        menu.addItem (id++, d.name + (identity ? "  (MIDI Identity)" : ""), true, direct && proc.outputPortName() == d.name);
    }
    if (! outputs.contains (config::portName))
        menu.addItem (id++, juce::String ("\"") + config::portName + "\" (MIDI Identity) - not found", false,
                      direct && proc.outputPortName() == config::portName);
    constexpr int hostId = 500;
    menu.addItem (hostId, "Host MIDI out (route a MIDI track From this one)", true, ! direct);

    menu.addSeparator();
    menu.addSectionHeader ("LISTEN TO THE DB-01 OUT ON");
    constexpr int autoId = 1000, firstInput = 1001;
    menu.addItem (autoId, "Identity's interface for the DB-01", true, false);
    juce::StringArray inputs;
    for (const auto& d : juce::MidiInput::getAvailableDevices())
    {
        inputs.add (d.name);
        menu.addItem (firstInput + inputs.size() - 1, d.name, true, proc.returnInputName() == d.name);
    }

    constexpr int audioId = 2000;
    if (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        menu.addSeparator();
        menu.addItem (audioId, juce::String::fromUTF8 ("Audio device\xe2\x80\xa6 (the sequencer runs on the audio clock)"));
    }

    constexpr int fullSizeId = 3000;
    menu.addSeparator();
    menu.addItem (fullSizeId, juce::String ("Full Size view  (") + juce::String::fromUTF8 ("\xe2\x8c\x98") + "2)");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ localPointToGlobal (at), localPointToGlobal (at) }),
                        [this, outputs, inputs] (int chosen) {
                            if (chosen <= 0)
                                return;
                            if (chosen == fullSizeId)
                                chooseUiMode (UiMode::full);
                            else if (chosen == audioId)
                            {
#if JucePlugin_Build_Standalone
                                if (auto* holder = juce::StandalonePluginHolder::getInstance())
                                    holder->showAudioSettingsDialog();
#endif
                            }
                            else if (chosen == hostId)
                                proc.setOutput (Output::host, proc.outputPortName());
                            else if (chosen == autoId)
                            {
                                proc.setReturnInput ({});
                                proc.refreshRouting();
                            }
                            else if (chosen >= firstInput)
                                proc.setReturnInput (inputs[chosen - firstInput]);
                            else if (chosen - 1 < outputs.size())
                                proc.setOutput (Output::direct, outputs[chosen - 1]);
                        });
}
} // namespace db01
