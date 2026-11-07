#include "Core/PanelModel.h"
#include "Engine/PatternEditor.h"
#include "Routing/IdentityAssignment.h"
#include "Routing/ReturnMonitor.h"

namespace db01
{
class RoutingTests : public juce::UnitTest
{
public:
    RoutingTests() : juce::UnitTest ("Routing and editor", "DB-01") {}

    void runTest() override
    {
        beginTest ("Identity: the interface assigned to the DB-01");
        {
            const juce::String json =
                R"([{"virtualUniqueID":1,"interfaceKey":2,"choice":{"custom":{"_0":"D-THING"}},"interfaceName":"DOREMiDi"},)"
                R"({"virtualUniqueID":3,"interfaceKey":4,"choice":{"instrument":{"_0":"db01"}},"interfaceName":"DOREMiDi UMH-30 Port 1"}])";
            expectEquals (identity::db01InterfaceFromJson (json), juce::String ("DOREMiDi UMH-30 Port 1"));
            expectEquals (identity::db01InterfaceFromJson (R"([{"choice":{"custom":{"_0":"DB-01"}},"interfaceName":"X"}])"),
                          juce::String ("X"));
            expectEquals (identity::db01InterfaceFromJson ("[]"), juce::String());
        }

        beginTest ("return path: transport, clock tempo, last message");
        {
            ReturnMonitor monitor;
            monitor.handle (juce::MidiMessage::midiStart(), 10);
            for (int i = 0; i <= 24; ++i)
                monitor.handle (juce::MidiMessage::midiClock(), 100 + i * 20.833333); // 120 BPM
            monitor.handle (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 127), 700);
            const auto s = monitor.snapshot();
            expectEquals (s.state, juce::String ("start"));
            expectWithinAbsoluteError (s.clockBpm, 120.0, 0.1);
            expectEquals (s.last, juce::String ("note C2 ch1"));
            expectEquals (s.heardAt, 700.0);
            expect (monitor.lastTransport().kind == ReturnMonitor::Transport::start);
            expectEquals ((int) monitor.lastTransport().seq, 1);
            monitor.handle (juce::MidiMessage::midiContinue(), 800);
            expect (monitor.lastTransport().kind == ReturnMonitor::Transport::cont);
            monitor.handle (juce::MidiMessage::midiStop(), 900);
            monitor.handle (juce::MidiMessage::midiStop(), 1000);
            expect (monitor.lastTransport().kind == ReturnMonitor::Transport::stop);
            expectEquals ((int) monitor.lastTransport().seq, 4);
        }

        beginTest ("MIDI log: both directions in time order, clock only counted");
        {
            MidiLog log;
            juce::MidiBuffer out;
            out.addEvent (juce::MidiMessage::controllerEvent (1, 32, 2), 0);
            out.addEvent (juce::MidiMessage::programChange (1, 3), 0);
            out.addEvent (juce::MidiMessage::midiClock(), 0);
            log.logOut (out, 10);
            log.logIn (juce::MidiMessage::midiStop(), 20);
            log.logIn (juce::MidiMessage::midiClock(), 21);
            const auto& h = log.drain();
            expectEquals ((int) h.size(), 3);
            expectEquals (MidiLog::describe (juce::MidiMessage (h[1].bytes.data(), h[1].size)), juce::String ("PC 3 ch1"));
            expect (h[2].dir == MidiLog::Dir::in);
            expectEquals (MidiLog::describe (juce::MidiMessage (h[2].bytes.data(), h[2].size)), juce::String ("Stop"));
            expectEquals ((int) log.clocksOut(), 1);
            expectEquals ((int) log.clocksIn(), 1);
        }

        beginTest ("MIDI log: activity marks per direction and kind");
        {
            MidiLog log;
            juce::MidiBuffer out;
            out.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            out.addEvent (juce::MidiMessage::midiClock(), 1);
            log.logOut (out, 10);
            log.logIn (juce::MidiMessage::midiStart(), 20);
            log.logIn (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 127), 30);
            const auto o = log.activity (MidiLog::Dir::out);
            expectEquals (o.noteAt, 10.0);
            expectEquals (o.clockAt, 10.0);
            expect (o.transportAt < 0, "nothing sent on the transport");
            expectEquals (o.last, "note " + panel::noteName (60) + " ch1");
            const auto i = log.activity (MidiLog::Dir::in);
            expectEquals (i.transportAt, 20.0);
            expectEquals (i.noteAt, 30.0);
            expectEquals (i.last, "note " + panel::noteName (62) + " ch1 (DB-01)");
            expect (log.activity (MidiLog::Dir::out).last.isNotEmpty() && ! log.activity (MidiLog::Dir::in).last.contains ("echo"));
        }

        beginTest ("editor: edits bump the revision and republish; paste needs a copy");
        {
            PatternEditor editor;
            int published = 0;
            editor.onChange = [&published] { ++published; };
            editor.toggle (2, 5);
            expect (editor.pattern (2).steps[5].on && editor.selected() == 5);
            expectEquals (published, 1);
            expect (! editor.paste (3));
            editor.copy (2);
            expect (editor.paste (3) && editor.pattern (3).steps[5].on);
            expect (editor.tables()[3].cells[5].on);
            PatternEditor other;
            expect (other.restore (editor.encode()) && other.pattern (2) == editor.pattern (2));
        }
    }
};

static RoutingTests routingTests;
} // namespace db01
