#pragma once

#include "Gui/Draw.h"
#include "Plugin/PluginProcessor.h"

namespace db01
{
/** The full-size presentation's frame. Phase 03 fills it with the top bar and the tabs; for now it owns the
    mode's window size and a COMPACT key, so switching modes can be exercised before anything is drawn in it.
    It shares the processor with the compact face: nothing here owns state. */
class FullSizeView : public juce::Component
{
public:
    static constexpr int defaultWidth = 1260, defaultHeight = 720, minWidth = 900, minHeight = 520;

    explicit FullSizeView (PluginProcessor& processor);

    std::function<void()> onCompact;  ///< COMPACT pressed

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    PluginProcessor& proc;
    juce::Rectangle<float> compactKey;
};
} // namespace db01
