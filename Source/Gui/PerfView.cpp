#include "Gui/PerfView.h"

namespace db01
{
namespace
{
    constexpr float designW = 560, designH = 240;
    namespace colour = draw::colour;
    using draw::Align;
    using draw::Face;
} // namespace

PerfView::PerfView (PanelView& panel) : source (panel)
{
    fields = source.perfFields();
    startTimerHz (20);
}

void PerfView::timerCallback()
{
    fields = source.perfFields();
    repaint();
}

void PerfView::paint (juce::Graphics& g)
{
    g.fillAll (colour::shellBottom);
    const float s = std::min ((float) getWidth() / designW, (float) getHeight() / designH);
    g.addTransform (juce::AffineTransform::scale (s).translated (((float) getWidth() - designW * s) / 2,
                                                                 ((float) getHeight() - designH * s) / 2));
    draw::text (g, "BPM", 20, 30, 9, colour::dim, Align::left, Face::db);
    draw::text (g, fields.bpm, 20, 92, 46, colour::white, Align::left, Face::mono);
    draw::text (g, "DB-01 PATTERN", 340, 30, 9, colour::dim, Align::left, Face::db);
    draw::sevenSegment (g, 348, 46, 22, 40, fields.pattern, colour::red);
    draw::text (g, "SLOT " + juce::String (fields.slot) + "   BAR " + juce::String (fields.page) + "/" + juce::String (fields.pages),
                340, 112, 9, colour::legend, Align::left, Face::db);

    draw::text (g, fields.runWord, 20, 138, 20, colour::tone (fields.runTone), Align::left, Face::db);
    draw::text (g, fields.barBeat, 300, 138, 26, colour::legend, Align::right, Face::mono);

    const juce::Rectangle<float> pill (340, 118, 200, 28);
    const auto col = colour::tone (fields.unit.tone);
    g.setColour (col);
    if (fields.unit.hollow)
        g.drawRoundedRectangle (pill.withY (122), 5, 2);
    else
        g.fillRoundedRectangle (pill.withY (122), 5);
    draw::text (g, fields.unit.word, pill.getCentreX(), 142, 12, fields.unit.hollow ? col : colour::black, Align::centre, Face::db);
    draw::text (g, fields.unit.caption, pill.getCentreX(), 166, 7, colour::dim, Align::centre);

    for (int k = 0; k < panel::stepKeys; ++k)
        draw::led (g, 30 + (float) k * 33, 200, 8, colour::coral, fields.heat[(size_t) k]);
    if (fields.link.isNotEmpty())
        draw::text (g, juce::String::fromUTF8 ("NOT CONNECTED \xc2\xb7 ") + fields.link, designW / 2, 232, 9, colour::amber,
                    Align::centre);
}

PerfWindow::PerfWindow (PanelView& panel)
    : juce::DocumentWindow ("DB-01 PERF", draw::colour::shellBottom, juce::DocumentWindow::closeButton)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new PerfView (panel), false);
    setResizable (true, false);
    setResizeLimits (280, 120, 2240, 960);
    centreWithSize ((int) designW, (int) designH);
    setAlwaysOnTop (true);
}
} // namespace db01
