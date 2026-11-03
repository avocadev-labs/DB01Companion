#pragma once

#include "Gui/Draw.h"
#include "Plugin/PluginProcessor.h"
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

    struct Cell
    {
        bool on = false;
        int note = 48, gate = 50;
    };

    struct Drag
    {
        juce::String id;
        int key = 0;
        float y = 0;
        int startNote = 0, startGate = 0, start = 0, last = -1;
        bool gateMode = false, moved = false, added = false, wasSelected = false;
    };

    void timerCallback() override;
    void scanPorts();
    juce::String frameKey (double t) const;
    bool animating (double t) const;

    // what the face shows
    const Pattern& pattern() const;
    int viewPage() const;
    Cell cell (int k) const;
    int selectedOnPage() const;
    int positionOnPage() const;
    panel::Transport transport() const;
    panel::Link link (double t) const;
    panel::View view() const;
    float stepHeat (int k) const;
    bool pressed (const juce::String& id, double t) const;
    void show (const juce::String& kind, const juce::String& text);
    void flashWarning (const juce::String& text);

    // drawing
    void buildShell (float density);
    void drawSections (const Canvas& c, double t);
    void drawShell (const Canvas& c);
    void drawIdentity (const Canvas& c, double t);
    void drawStatusRows (juce::Graphics& g);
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
    void click (const draw::Hit& h, const juce::MouseEvent& e);
    void pressStepKey (int k);
    void pressKey (int k, float y, bool gateMode);
    void transportPress (const juce::String& id);
    void setKeyboardMode (bool on);
    void playKey (int note, bool on);
    void shiftKeyboard (int by);
    void runAction (const juce::String& action);
    int encoderValue (const juce::String& id) const;
    void setEncoder (const juce::String& id, int value);
    void editStepNote (int k, int note);
    void editStepGate (int k, int gate);

    PluginProcessor& proc;
    juce::Image shell;
    float shellDensity = 0;
    float scale = 1, offsetX = 0, offsetY = 0;
    std::vector<draw::Hit> hits;

    panel::Mode mode = panel::Mode::none;
    bool shiftHeld = false;
    int kbBase = panel::keyboardBase;
    juce::Array<int> held;
    std::map<int, int> typed;                 // key code -> note, so an octave change can't strand a note
    std::map<juce::String, double> pressAt;
    struct { juce::String text, kind; double at = -1.0e12; } display;
    juce::String warning;
    double warningAt = -1.0e12;
    std::optional<Drag> drag;

    juce::uint64 lastSent = 0, lastReturnMessages = 0;
    double outAt = -1.0e12, inAt = -1.0e12;
    std::map<juce::String, int> lastParams;   // to show a value when a parameter changes from anywhere
    panel::LinkFacts linkFacts;
    int scanCountdown = 0;
    juce::String lastKey;
};
} // namespace db01
