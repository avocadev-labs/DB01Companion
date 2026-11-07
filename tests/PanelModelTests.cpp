#include "Core/PanelModel.h"

namespace db01
{
class PanelModelTests : public juce::UnitTest
{
public:
    PanelModelTests() : juce::UnitTest ("Panel model", "DB-01") {}

    void runTest() override
    {
        using namespace panel;

        beginTest ("display text");
        expectEquals (noteName (60), juce::String ("C3"));
        expectEquals (noteDisplay (49), juce::String ("C.2"));
        expectEquals (gateDisplay (100), juce::String ("tIE"));
        expectEquals (gateDisplay (5), juce::String ("G 5"));
        expectEquals (patternDisplay (0, 0), juce::String ("A01"));
        expectEquals (patternDisplay (7, 15), juce::String ("H16"));
        expectEquals (tempoDisplay (120.4), juce::String ("120"));
        expectEquals (transposeDisplay (-5), juce::String ("t-5"));

        beginTest ("7-segment cells: right-aligned, dot lights the previous decimal point");
        {
            const auto cells = segmentCells ("C.2");
            expectEquals (cells[0].segments, juce::String());
            expect (cells[1].segments == "adef" && cells[1].dp);
            expectEquals (cells[2].segments, juce::String ("abdeg"));
            expectEquals (segmentCells ("a")[2].segments, juce::String ("abcefg"), "falls back to the other case");
        }

        beginTest ("SHIFT layer");
        {
            View v;
            v.page = 1;
            v.transpose = 14;
            expect (stepKeyAction (Mode::last, 3, v).value == 20);
            expect (stepKeyAction (Mode::transp, 2, v).value == 14);
            expect (stepKeyAction (Mode::transp, 13, v).kind == KeyAction::Kind::nothing);
            expect (stepKeyAction (Mode::bank, 9, v).kind == KeyAction::Kind::nothing);
            expect (stepKeyAction (Mode::shift, 11, v).action == "clear");
            expect (stepKeyAction (Mode::shift, 4, v).mode == Mode::last);
            expect (stepKeyAction (Mode::shift, 0, v).mode == Mode::shift, "no MIDI path: stays in SHIFT");
            expect (stepKeyAction (Mode::none, 6, v).kind == KeyAction::Kind::toggle);
            expectEquals (modeLights (Mode::transp, v)[2], 1.0f);
            expectEquals (modeLights (Mode::shift, v)[0], 0.0f);
            expectEquals (modeDisplay (Mode::last, v), juce::String ("L16"));
        }

        beginTest ("keyboard layout");
        expect (keyboardSemitone ('A') == 0 && keyboardSemitone ('k') == 12 && ! keyboardSemitone ('z').has_value());

        beginTest ("transport and confirmation");
        {
            Transport t;
            t.known = true;
            expect (transportState (t) == RunState::stopped);
            t.songTime = 2;
            expect (lamps (t).play == Lamp::blink);
            t.playing = true;
            expect (confirmation (t, 0).level == Level::none);
            t.ret = { true, "stop", 0.0, 0.0, -1.0e12 };
            expect (confirmation (t, 10).level == Level::conflict);
            t.ret.state = "start";
            expect (confirmation (t, 10).level == Level::confirmed);
            expect (unitState (t, 10).caption == "DB-01 CONFIRMS");
            expect (confirmation (t, 10000).level == Level::silent);
        }

        beginTest ("bar.beat");
        expectEquals (barBeat (0, 4, 4), juce::String ("1.1"));
        expectEquals (barBeat (5.5, 4, 4), juce::String ("2.2"));
        expectEquals (barBeat (3, 6, 8), juce::String ("2.1"));

        beginTest ("link status only greys out on evidence");
        {
            LinkFacts f;
            expect (linkStatus (f, 0).connected, "nothing known = connected");
            f.outputs = juce::StringArray { "IAC" };
            expect (linkStatus (f, 0).reason == "NO DOREMiDi");
            f.outputs = juce::StringArray { "DOREMiDi", "D-THING" };
            expect (linkStatus (f, 0).reason == "CABLE ON D-THING");
            f.outputs = juce::StringArray { "DOREMiDi", "D-THING", "DB-01" };
            expect (linkStatus (f, 0).connected);
            f.identityAssigned = true;
            expect (linkStatus (f, 0).reason == "NO DOREMiDi", "Identity's interface offline");
            f.heardAt = 0;
            expect (linkStatus (f, 100).connected, "the DB-01 was just heard");
        }

        beginTest ("control mode: what each mode may send");
        {
            expect (! sending (ControlMode::internal, true, true).notes && ! sending (ControlMode::internal, true, true).clock,
                    "INTERNAL sends nothing");
            expect (sending (ControlMode::external, true, false).notes && ! sending (ControlMode::external, true, false).clock,
                    "EXTERNAL follows the keys");
            expect (! sending (ControlMode::clock, true, false).notes && sending (ControlMode::clock, true, false).clock,
                    "CLOCK sends only clock");
            expectEquals (controlModeLine (ControlMode::external), juce::String::fromUTF8 ("KEYBOARD MODE REQUIRED — SHIFT + PLAY"));
            expectEquals (controlModeArrow (ControlMode::internal), juce::String::fromUTF8 ("DB-01 → MAC"));
        }

        beginTest ("smart suggestion only points, never claims");
        {
            SmartFacts f;
            expect (! smartSuggestion (f).has_value(), "external and idle fits");
            f.hardwareNotesFresh = true;
            expect (smartSuggestion (f) == ControlMode::internal, "the unit plays notes -> INTERNAL");
            f.companionRunning = true;
            expect (! smartSuggestion (f).has_value(), "while our notes run, the unit's notes are step entry");
            f = {};
            f.mode = ControlMode::internal;
            f.companionRunning = true;
            expect (smartSuggestion (f) == ControlMode::external, "our sequencer started -> EXTERNAL");
            f = {};
            f.seqParam = false;
            expect (smartSuggestion (f) == ControlMode::clock, "clock only -> CLOCK");
            f.mode = ControlMode::clock;
            expect (! smartSuggestion (f).has_value());
        }
    }
};

static PanelModelTests panelModelTests;
} // namespace db01
