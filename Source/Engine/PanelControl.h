#pragma once

#include "Core/PanelModel.h"
#include "Plugin/PluginProcessor.h"
#include <map>

namespace db01
{
/** What a press on the DB-01 face does, without the face. One per surface that shows the panel: the editor's
    PanelView, and every remote panel on the Avocado Bridge (AVO ROUTE's embedded sequencer). Each surface has its
    own SHIFT layer, held keys and display flash; the pattern, the selection and the parameters are the processor's,
    so every surface edits the same state through the same calls. Message thread only.

    Positions are in panel units (the face's 1260 x 169 coordinate system), so drags feel the same everywhere. */
class PanelControl
{
public:
    struct Mods
    {
        bool shift = false, alt = false, command = false;
    };

    struct Cell
    {
        bool on = false;
        int note = config::defaultNote, gate = config::defaultGate;
    };

    /** The two lines next to the encoders. */
    struct StepInfo
    {
        juce::String step, slot;
    };

    /** The transport words under the display. */
    struct TransportText
    {
        juce::String word, source;
        panel::RunState state = panel::RunState::unknown;
        panel::Confirmation confirmation;
    };

    static constexpr double pressMs = 140, displayMs = 1500, warningMs = 2500;

    /** The output row of the status block: where the companion's MIDI goes, and whether that port is open. */
    struct PortRow
    {
        juce::String text;
        bool ok = false;
    };

    /** Scans CoreMIDI and Identity for the reachability check (a few ms: call it every couple of seconds). */
    static panel::LinkFacts scanLinkFacts (const PluginProcessor& processor);
    static panel::Link link (const PluginProcessor& processor, panel::LinkFacts facts, double now);
    static PortRow portRow (const PluginProcessor& processor);

    explicit PanelControl (PluginProcessor& processor);
    ~PanelControl();

    // ------------------------------------------------------------------ input
    /** A press on control @p id (the face's hit ids: "key", "play", "bankbtn", "enc-note", ...).
        @param arg the key / bank / bar index for ids that have one
        @param y   panel y of the press, where a drag starts */
    void down (const juce::String& id, int arg, float y, Mods mods);
    /** The pointer moved to panel y while pressed. */
    void drag (float y);
    void up();
    /** One wheel notch, @p dir +1 / -1. */
    void wheel (const juce::String& id, int arg, int dir, Mods mods);

    /** The computer's Shift key acts as the DB-01's SHIFT: held = SHIFT layer, released = off. */
    void setShiftHeld (bool held);
    /** Keyboard mode (SHIFT + PLAY on the DB-01): the step keys and the computer keyboard play the DB-01. */
    void setKeyboardMode (bool on);
    void playKey (int note, bool on);
    void shiftKeyboard (int by);
    /** SHIFT + BAR: rotates the pattern. */
    void rotate (int dir);

    /** Shows a parameter changed from anywhere (click, automation, another surface) on the display. Call from the
        surface's timer. */
    void watchParams();

    // ------------------------------------------------------------------ what the face shows
    panel::Mode mode() const noexcept { return currentMode; }
    int keyboardBase() const noexcept { return kbBase; }
    bool keyboardHolds (int note) const { return held.contains (note); }
    const Pattern& pattern() const;
    int viewPage() const;
    int pages() const;
    Cell cell (int k) const;
    int selectedOnPage() const;
    int positionOnPage() const;
    panel::View view() const;
    float stepHeat (int k) const;
    /** Step key lights: the picking mode's choices, else the step heat. */
    std::array<float, panel::stepKeys> keyLights() const;
    panel::Transport transport() const;
    TransportText transportText (double now) const;
    StepInfo stepInfo() const;

    /** What the 7-segment display shows now, and its caption kind (tempo, note, pattern, ...). */
    std::pair<juce::String, juce::String> display (double now) const;
    /** SMART's suggestion (params::smart on and the MIDI seen points elsewhere), never applied by itself. */
    std::optional<panel::ControlMode> suggestion (double now) const;
    /** The warning line, empty when none is fresh (or while loading arms). */
    juce::String warningText (double now) const;
    bool pressed (const juce::String& id, double now) const;
    bool animating (double now) const;
    /** Changes whenever a frame would look different (except blinking and the transport readouts). */
    juce::String stateKey() const;

    std::function<void()> onPerf;  ///< PERF pressed (a face that has the window)
    std::function<void()> onMonitor;  ///< MON pressed (a face that has the window)

private:
    struct Drag
    {
        juce::String id;
        int key = 0;
        float y = 0;
        int startNote = 0, startGate = 0, start = 0, last = -1;
        bool gateMode = false, moved = false, added = false, wasSelected = false;
    };

    void show (const juce::String& kind, const juce::String& text);
    void flashWarning (const juce::String& text);
    void setControlMode (panel::ControlMode mode);
    void pressStepKey (int k);
    void pressKey (int k, float y, bool gateMode);
    void transportPress (const juce::String& id);
    void runAction (const juce::String& action);
    int encoderValue (const juce::String& id) const;
    void setEncoder (const juce::String& id, int value);
    void editStepNote (int k, int note);
    void editStepGate (int k, int gate);

    PluginProcessor& proc;
    panel::Mode currentMode = panel::Mode::none;
    int kbBase = panel::keyboardBase;
    juce::Array<int> held;
    std::map<juce::String, double> pressAt;
    struct { juce::String text, kind; double at = -1.0e12; } shown;
    juce::String warning;
    double warningAt = -1.0e12;
    std::optional<Drag> dragging;
    std::map<juce::String, int> lastParams;
};
} // namespace db01
