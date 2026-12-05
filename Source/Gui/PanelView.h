#pragma once

#include "Engine/PanelControl.h"
#include "Gui/Draw.h"
#include <map>

namespace db01
{
/** The DB-01's face (drawn after the real unit, like the Max device's panel): red 7-segment display, SELECT/GATE and
    BACK/NOTE encoders, round SHIFT/PLAY/STOP/CONT and BAR/OCT keys, 16 step keys with the SHIFT legends, the DB-01
    pattern section, mod/bend domes and the shared SYNC strip. Drawn in 1260 x 169 panel units, scaled to fit.
    The static layer is cached; the live layer repaints only when something it shows changes. */
class PanelView : public juce::Component, private juce::Timer
{
public:
    static constexpr float width = 1260.0f, height = 169.0f;

    explicit PanelView (PluginProcessor& processor);
    ~PanelView() override;

    std::function<void (juce::Point<int>)> onRoute;  ///< ROUTE pressed: show the output menu at this point
    std::function<void()> onPerf;                    ///< PERF pressed
    std::function<void()> onMonitor;                 ///< MON pressed

    /** What the PERF window shows, derived from the same state as the face. */
    struct PerfFields
    {
        juce::String bpm, pattern, barBeat, runWord, link;
        panel::Tone runTone = panel::Tone::off;
        panel::UnitState unit;
        int slot = 1, page = 1, pages = 1;
        std::array<float, panel::stepKeys> heat {};
    };
    PerfFields perfFields() const;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    void modifierKeysChanged (const juce::ModifierKeys&) override;

private:
    using Canvas = draw::Canvas;

    void timerCallback() override;
    void scanPorts();
    juce::String frameKey (double t) const;
    bool animating (double t) const;
    panel::Link link (double t) const;

    // drawing
    void buildShell (float density);
    void drawSections (const Canvas& c, double t);
    void drawShell (const Canvas& c);
    void drawIdentity (const Canvas& c, double t);
    void drawStatusRows (juce::Graphics& g, double t);
    void drawControlMode (const Canvas& c, double t);
    void drawLegends (const Canvas& c, double t);
    void drawTransportText (const Canvas& c, double t);
    void drawDisplay (const Canvas& c, double t);
    void drawEncoders (const Canvas& c);
    void drawStepInfo (const Canvas& c);
    void drawKeyRow (const Canvas& c, double t);
    void drawStepKeys (const Canvas& c, double t);
    void drawKeyLegend (juce::Graphics& g, int k, float cx, float y, bool lit);
    void drawRight (const Canvas& c, double t);
    void drawStrip (const Canvas& c, double t);
    void drawUnitState (juce::Graphics& g, const panel::UnitState& u, float x, float y, float w, float h);
    void drawLink (juce::Graphics& g, const panel::Link& status);

    // input
    const draw::Hit* findHit (juce::Point<float> p) const;
    juce::Point<float> toPanel (juce::Point<float> p) const;
    static PanelControl::Mods mods (const juce::ModifierKeys& m);

    PluginProcessor& proc;
    PanelControl control;
    juce::Image shell;
    float shellDensity = 0;
    float scale = 1, offsetX = 0, offsetY = 0;
    std::vector<draw::Hit> hits;

    std::map<int, int> typed;                 // key code -> note, so an octave change can't strand a note

    juce::uint64 lastSent = 0, lastReturnMessages = 0;
    double outAt = -1.0e12, inAt = -1.0e12;
    panel::LinkFacts linkFacts;
    int scanCountdown = 0;
    juce::String lastKey;
};
} // namespace db01
