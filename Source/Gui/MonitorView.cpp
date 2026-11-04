#include "Gui/MonitorView.h"
#include "Gui/Draw.h"

namespace db01
{
namespace
{
    constexpr int width = 420, height = 360;
    constexpr float rowH = 15, headerH = 30, pad = 10;
    namespace colour = draw::colour;
    using draw::Align;
    using draw::Face;
} // namespace

MonitorView::MonitorView (MidiLog& source) : log (source)
{
    startTimerHz (10);
}

void MonitorView::timerCallback() { repaint(); }

void MonitorView::paint (juce::Graphics& g)
{
    g.fillAll (colour::shellBottom);
    const auto& history = log.drain();
    const auto w = (float) getWidth();
    draw::text (g, "OUT  " + juce::String ((juce::int64) log.clocksOut()) + " clock", pad, 19, 9, colour::amber, Align::left, Face::mono);
    draw::text (g, "IN  " + juce::String ((juce::int64) log.clocksIn()) + " clock", w - pad, 19, 9, colour::green, Align::right,
                Face::mono);
    if (history.empty())
    {
        draw::text (g, "nothing sent or heard yet", w / 2, headerH + 30, 9, colour::dim, Align::centre, Face::mono);
        return;
    }
    const double newest = history.back().atMs;
    float y = headerH + rowH;
    for (auto it = history.rbegin(); it != history.rend() && y < (float) getHeight(); ++it, y += rowH)
    {
        const bool out = it->dir == MidiLog::Dir::out;
        const auto message = juce::MidiMessage (it->bytes.data(), it->size);
        const auto age = juce::String ((it->atMs - newest) / 1000.0, 2) + "s";
        draw::text (g, age, pad + 44, y, 8.5f, colour::dim, Align::right, Face::mono);
        draw::text (g, out ? "OUT" : "IN", pad + 54, y, 8.5f, out ? colour::amber : colour::green, Align::left, Face::mono);
        draw::text (g, MidiLog::describe (message), pad + 86, y, 8.5f, colour::legend, Align::left, Face::mono);
        juce::String hex;
        for (int i = 0; i < it->size; ++i)
            hex << juce::String::toHexString ((int) it->bytes[(size_t) i]).paddedLeft ('0', 2).toUpperCase() << " ";
        draw::text (g, hex.trimEnd(), w - pad, y, 8.5f, colour::faint, Align::right, Face::mono);
    }
}

MonitorWindow::MonitorWindow (MidiLog& log)
    : juce::DocumentWindow ("DB-01 MIDI MONITOR", draw::colour::shellBottom, juce::DocumentWindow::closeButton)
{
    setUsingNativeTitleBar (true);
    setContentOwned (new MonitorView (log), false);
    setResizable (true, false);
    setResizeLimits (320, 160, 1200, 1400);
    centreWithSize (width, height);
    setAlwaysOnTop (true);
}
} // namespace db01
