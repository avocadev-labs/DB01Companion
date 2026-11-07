#include "Plugin/Parameters.h"
#include "Core/Config.h"
#include "Core/PanelModel.h"

namespace db01::params
{
namespace
{
    using Attributes = juce::AudioParameterIntAttributes;

    std::unique_ptr<juce::AudioParameterInt> intParam (const char* id, const char* name, int lo, int hi, int def,
                                                       std::function<juce::String (int, int)> text = nullptr)
    {
        auto attributes = Attributes();
        if (text)
            attributes = attributes.withStringFromValueFunction (std::move (text));
        return std::make_unique<juce::AudioParameterInt> (juce::ParameterID { id, 1 }, name, lo, hi, def, attributes);
    }

    std::unique_ptr<juce::AudioParameterBool> boolParam (const char* id, const char* name, bool def)
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
    }
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout createLayout (bool clockOnByDefault)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add (intParam (slot, "Slot", 1, config::slots, 1));
    layout.add (intParam (page, "Page", 1, config::pages, 1));
    layout.add (boolParam (follow, "Follow", true));
    layout.add (boolParam (seq, "SYNC RUN", true));
    layout.add (boolParam (clock, "SYNC CLK", clockOnByDefault));
    layout.add (boolParam (link, "NOTE LINK", true));
    layout.add (intParam (ctl, "Control Mode", 0, 2, (int) panel::ControlMode::external,
                          [] (int v, int) { return panel::controlModeName ((panel::ControlMode) v); }));
    layout.add (boolParam (smart, "SMART", false));
    layout.add (intParam (transpose, "Transpose", -panel::transposeRange, panel::transposeRange, 0));
    layout.add (intParam (channel, "MIDI Channel", 1, 16, 1));
    layout.add (intParam (bank, "DB-01 Bank", 0, config::banks - 1, 0,
                          [] (int v, int) { return juce::String::charToString ((juce::juce_wchar) ('A' + v)); }));
    layout.add (intParam (pattern, "DB-01 Pattern", 0, config::patternsPerBank - 1, 0,
                          [] (int v, int) { return juce::String (v + 1); }));
    layout.add (boolParam (autoPc, "Auto PC", false));
    layout.add (boolParam (pcBar, "PC at Bar", false));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { mod, 1 }, "Mod",
                                                             juce::NormalisableRange<float> (0.0f, 127.0f), 0.0f));
    layout.add (intParam (bend, "Bend", -8192, 8191, 0));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { tempo, 1 }, "Tempo",
                                                             juce::NormalisableRange<float> (20.0f, 999.0f, 0.01f),
                                                             (float) config::internalDefaultBpm));
    return layout;
}
} // namespace db01::params
