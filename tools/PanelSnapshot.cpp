// PanelSnapshot: renders the DB-01 face offscreen to a PNG, so it can be reviewed without a host.
// Usage: PanelSnapshot <out.png> [scale] [state]   state = demo (default) | shift | empty | icon | menubar
#include "Gui/MenuBarItem.h"
#include "Gui/PanelView.h"
#include "Plugin/Parameters.h"

namespace
{
// A pattern with a few steps on and one tie, like the Max device's preview.
void demoPattern (db01::PluginProcessor& proc)
{
    const int notes[] = { 36, 36, 48, 39, 36, 43, 36, 46, 36, 36, 48, 39, 41, 43, 48, 36 };
    const int on[] = { 0, 2, 3, 6, 8, 10, 11, 14 };
    auto& patterns = proc.patterns();
    patterns.setLength (0, 32);
    for (int k = 0; k < 16; ++k)
        patterns.setNote (0, k, notes[k]);
    for (const auto k : on)
        patterns.toggle (0, k);
    patterns.setGate (0, 10, 100);
    patterns.select (3);
}

juce::Image renderIcon()
{
    juce::Image image (juce::Image::ARGB, 512, 512, true);
    juce::Graphics g (image);
    g.setColour (db01::draw::colour::black);
    g.fillRoundedRectangle (16, 16, 480, 480, 96);
    db01::draw::wordmark (g, "DB-01", 256, 200, 56, db01::draw::colour::white, 1.45f, true);
    for (int k = 0; k < 4; ++k)
        db01::draw::led (g, 136 + (float) k * 80, 360, 22, db01::draw::colour::coral, k == 1 ? 1.0f : 0.42f);
    return image;
}
} // namespace

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2)
    {
        std::cerr << "usage: PanelSnapshot <out.png> [scale] [demo|shift|empty|icon|menubar]\n";
        return 1;
    }
    const juce::File out = juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]);
    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 2.0f;
    const juce::String state = argc > 3 ? argv[3] : "demo";

    juce::Image image;
    if (state == "icon")
        image = renderIcon();
    else if (state == "menubar")
        image = db01::MenuBarItem::badge ((int) (20 * scale));
    else
    {
        db01::PluginProcessor proc;
        if (state != "empty")
            demoPattern (proc);
        if (state == "playing")
        {
            // run the companion's own transport to step 6 so the running-step light is drawn
            proc.prepareToPlay (44100.0, 512);
            proc.pressPlay();
            juce::AudioBuffer<float> audio (2, 512);
            juce::MidiBuffer midi;
            for (int i = 0; i < 52; ++i)
                proc.processBlock (audio, midi);
        }
        db01::PanelView panel (proc);
        panel.setBounds (0, 0, (int) db01::PanelView::width, (int) db01::PanelView::height);
        if (state == "shift")
            panel.modifierKeysChanged (juce::ModifierKeys (juce::ModifierKeys::shiftModifier));
        image = panel.createComponentSnapshot (panel.getLocalBounds(), true, scale);
    }
    out.deleteFile();
    juce::FileOutputStream stream (out);
    if (! stream.openedOk() || ! juce::PNGImageFormat().writeImageToStream (image, stream))
    {
        std::cerr << "could not write " << out.getFullPathName() << "\n";
        return 1;
    }
    std::cout << out.getFullPathName() << "\n";
    return 0;
}
