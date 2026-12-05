#include "Engine/NoteLink.h"
#include "Engine/PatternEditor.h"
#include "Routing/ReturnMonitor.h"
#include <juce_core/juce_core.h>

using namespace db01;

class NoteLinkTests : public juce::UnitTest
{
public:
    NoteLinkTests() : juce::UnitTest ("NoteLink") {}

    void runTest() override
    {
        beginTest ("stopped: the selected step, clamped to the pattern");
        {
            expectEquals (notelink::targetStep (false, 7.0, 0.0, 120.0, 500.0, 16, 5), 5);
            expectEquals (notelink::targetStep (false, 0.0, 0.0, 120.0, 0.0, 8, 12), 7);
        }

        beginTest ("running: the nearest step to the song time when the note was heard, wrapped");
        {
            // 120 BPM: a step is 125 ms. Song time 1.0 (step 4) sampled at 1000 ms.
            expectEquals (notelink::targetStep (true, 1.0, 1000.0, 120.0, 1004.0, 16, 0), 4);
            expectEquals (notelink::targetStep (true, 1.0, 1000.0, 120.0, 1130.0, 16, 0), 5);
            expectEquals (notelink::targetStep (true, 1.0, 1000.0, 120.0, 990.0, 16, 0), 4);   // heard before the block
            expectEquals (notelink::targetStep (true, 1.0, 1000.0, 120.0, 920.0, 16, 0), 3);
            expectEquals (notelink::targetStep (true, 4.0, 0.0, 120.0, 0.0, 16, 0), 0);        // bar 2 = step 0 again
            expectEquals (notelink::targetStep (true, 2.5, 0.0, 120.0, 0.0, 8, 0), 2);         // 8-step pattern wraps
        }

        beginTest ("the return monitor keeps the DB-01's own notes and drops echoes of ours");
        {
            ReturnMonitor monitor;
            monitor.handle (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127), 10);
            monitor.handle (juce::MidiMessage::noteOn (1, 50, (juce::uint8) config::velocity), 20);  // our echo
            monitor.handle (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 0), 30);                 // our note-off
            monitor.handle (juce::MidiMessage::noteOff (1, 48), 40);                                 // the unit's note-off
            monitor.handle (juce::MidiMessage::noteOn (2, 52, (juce::uint8) 127), 50);
            ReturnMonitor::HardwareNote n;
            expect (monitor.popHardwareNote (n));
            expectEquals (n.note, 48);
            expectEquals (n.channel, 1);
            expectEquals (n.atMs, 10.0);
            expect (monitor.popHardwareNote (n));
            expectEquals (n.note, 52);
            expectEquals (n.channel, 2);
            expect (! monitor.popHardwareNote (n));
        }

        beginTest ("place turns a step on with the note, keeps its gate and the selection");
        {
            PatternEditor editor;
            editor.select (3);
            editor.setGate (0, 9, 80);
            editor.select (3);
            editor.place (0, 9, 130);
            expect (editor.pattern (0).steps[9].on);
            expectEquals (editor.pattern (0).steps[9].note, 127);
            expectEquals (editor.pattern (0).steps[9].gate, 80);
            expectEquals (editor.selected(), 3);
        }
    }
};

static NoteLinkTests noteLinkTests;
