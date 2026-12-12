// ProcessorCheck: drives the real PluginProcessor without a host. Output = host MIDI (nothing reaches CoreMIDI),
// the companion's own transport plays a pattern, and the notes, arming and state round trip are checked; then the
// Avocado Bridge sequencer link is driven like AVO ROUTE's embedded panel does. Exit code = number of failures.
#include "Bridge/SeqSession.h"
#include "Plugin/Parameters.h"
#include "Plugin/PluginProcessor.h"
#include <iostream>

namespace
{
int failures = 0;

void check (bool ok, const char* what)
{
    std::cout << (ok ? "PASS  " : "FAIL  ") << what << "\n";
    failures += ok ? 0 : 1;
}

struct Counts
{
    int noteOns = 0, noteOffs = 0, other = 0, firstNote = -1, clocks = 0;
    int starts = 0, continues = 0, stops = 0;
};

Counts run (db01::PluginProcessor& proc, int blocks)
{
    juce::AudioBuffer<float> audio (2, 512);
    Counts c;
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        proc.processBlock (audio, midi);
        for (const auto m : midi)
        {
            const auto msg = m.getMessage();
            if (msg.isNoteOn())
            {
                ++c.noteOns;
                if (c.firstNote < 0)
                    c.firstNote = msg.getNoteNumber();
            }
            else if (msg.isNoteOff())
                ++c.noteOffs;
            else if (msg.isMidiClock())
                ++c.clocks;
            else if (msg.isMidiStart())
                ++c.starts;
            else if (msg.isMidiContinue())
                ++c.continues;
            else if (msg.isMidiStop())
                ++c.stops;
            else
                ++c.other;
        }
    }
    return c;
}

/** What a bridge peer received; the newest state and steps read back by key / key index. */
struct Peer
{
    std::vector<juce::OSCMessage> got;

    int count (const char* address) const
    {
        return (int) std::count_if (got.begin(), got.end(),
                                    [&] (const auto& m) { return m.getAddressPattern().toString() == address; });
    }

    juce::String field (const char* key) const
    {
        for (auto it = got.rbegin(); it != got.rend(); ++it)
            if (it->getAddressPattern().toString() == db01::bridge::seq::address::state)
                for (int i = 2; i + 1 < it->size(); i += 2)
                    if ((*it)[i].getString() == key)
                        return (*it)[i + 1].getString();
        return {};
    }

    juce::String step (int k) const
    {
        for (auto it = got.rbegin(); it != got.rend(); ++it)
            if (it->getAddressPattern().toString() == db01::bridge::seq::address::steps)
                return (*it)[3 + k].getString();
        return {};
    }
};

juce::OSCMessage tokenOnly (const char* address, const char* token)
{
    juce::OSCMessage m { juce::OSCAddressPattern (address) };
    m.addString (token);
    return m;
}

juce::OSCMessage discover (const char* token, int port)
{
    auto m = tokenOnly (db01::bridge::address::discover, token);
    m.addInt32 (port);
    return m;
}

// Two remote panels (AVO ROUTE's embedded sequencer, twice) press the same processor as the face does.
void bridgeChecks()
{
    using namespace db01::bridge;
    db01::PluginProcessor proc;
    proc.setOutput (db01::PluginProcessor::Output::host, "DB-01");
    proc.prepareToPlay (48000.0, 512);
    std::map<int, Peer> peers; // outlives the session: its destructor says bye through the hook
    SeqSession session (proc, "Test");
    session.sendHook = [&] (int port, const juce::OSCMessage& m) { peers[port].got.push_back (m); };

    session.handle (tokenOnly (seq::address::subscribe, "a"));
    check (session.getRemoteCount() == 0, "bridge: a subscribe before discover is ignored");
    session.handle (discover ("a", 47901));
    session.handle (discover ("b", 47902));
    check (peers[47901].count (address::hello) == 1, "bridge: discover is answered with hello");
    session.handle (tokenOnly (seq::address::subscribe, "a"));
    session.handle (tokenOnly (seq::address::subscribe, "b"));
    session.handle (tokenOnly (seq::address::subscribe, "a"));
    auto& a = peers[47901];
    auto& b = peers[47902];
    check (a.count (seq::address::device) == 1 && a.count (seq::address::legends) == 1 && a.field ("mode") == "none"
               && a.step (0).startsWith ("0 48 50"),
           "bridge: subscribe gets device, legends, state and the visible steps");

    session.handle (seq::makePress ("a", "key", 2, 120, "-"));
    session.handle (tokenOnly (seq::address::release, "a"));
    check (proc.patterns().pattern (0).steps[2].on && a.step (2).startsWith ("1 "),
           "bridge: a press turns the step on through PatternEditor");
    session.tick();
    check (b.step (2).startsWith ("1 "), "bridge: the other panel sees the edit on the next tick");

    session.handle (seq::makePress ("b", "key", 2, 120, "-"));
    session.handle (juce::OSCMessage (juce::OSCAddressPattern (seq::address::drag), juce::String ("b"), 100.0f));
    session.handle (tokenOnly (seq::address::release, "b"));
    check (proc.patterns().pattern (0).steps[2].note == 53 && proc.patterns().pattern (0).steps[2].on,
           "bridge: dragging a step up 20 panel units raises it 5 semitones and keeps it on");

    session.handle (seq::makePress ("a", "shift", 0, 90, "-"));
    check (a.field ("mode") == "shift" && b.field ("mode") == "none", "bridge: SHIFT is per panel");
    session.handle (seq::makePress ("a", "key", 14, 120, "-"));
    check (a.field ("mode") == "bank", "bridge: SHIFT + key 15 opens BANK");
    session.handle (seq::makePress ("a", "key", 3, 120, "-"));
    session.handle (tokenOnly (seq::address::release, "a"));
    check (proc.paramInt (db01::params::bank) == 3 && a.field ("mode") == "none" && a.field ("bank") == "3",
           "bridge: picking a bank sets the parameter and leaves the mode");

    session.handle (seq::makePress ("a", "play", 0, 90, "-"));
    run (proc, 2);
    session.tick();
    check (proc.playState().running && a.field ("running") == "1" && a.field ("lampPlay") == "red",
           "bridge: PLAY runs the companion's own transport and the panel shows it");

    session.handle (tokenOnly (address::leave, "b"));
    check (session.getRemoteCount() == 1, "bridge: leave drops the remote panel");
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    db01::PluginProcessor proc;
    proc.setOutput (db01::PluginProcessor::Output::host, "DB-01");
    proc.prepareToPlay (48000.0, 512);
    proc.patterns().toggle (0, 0);
    proc.patterns().toggle (0, 4);
    proc.setParam (db01::params::transpose, 12);

    proc.send (db01::midibytes::noteOn (1, 60));
    proc.pressPlay();
    const auto early = run (proc, 4);
    check (early.noteOns == 1 && early.firstNote == 48 + 12, "pattern plays at once, transposed; panel notes are held back");

    juce::Thread::sleep (db01::config::armMs + 100);
    proc.send (db01::midibytes::panic (1));
    const auto armed = run (proc, 1);
    check (armed.other >= 2, "after arming, panel messages are sent");

    // 120 BPM: one bar = 2 s = 188 blocks of 512 at 48 kHz; two steps on per 16 = 2 notes per bar
    const auto bar = run (proc, 188);
    check (bar.noteOns == 2 && bar.noteOffs >= 2, "two notes per bar with their releases");
    check (proc.playState().running && proc.playState().companionTransport, "the companion's own transport runs");

    // Transport against the DB-01 (SYNC CLK on): a pause keeps the place and resumes with Continue; STOP rewinds and
    // the next PLAY goes out as Start, the only message that rewinds the unit's own sequencer.
    proc.setParam (db01::params::clock, 1.0f);
    proc.pressPlay();
    const auto paused = run (proc, 1);
    check (! proc.playState().running && proc.playState().songTime > 0 && paused.stops == 1,
           "PLAY again pauses in place and sends Stop");
    proc.pressContinue();
    const auto resumed = run (proc, 1);
    check (proc.playState().running && resumed.continues == 1 && resumed.starts == 0,
           "CONT resumes with Continue");
    proc.pressStop();
    const auto stopped = run (proc, 1);
    check (! proc.playState().running && proc.playState().songTime < 1.0e-9 && stopped.stops == 1,
           "STOP halts, sends Stop and returns to the top");
    proc.pressPlay();
    const auto restarted = run (proc, 1);
    check (proc.playState().running && restarted.starts == 1 && restarted.continues == 0,
           "PLAY after STOP sends Start, not Continue, so the DB-01 restarts from step 1 too");
    proc.pressPlay();
    proc.pressStop();
    run (proc, 1);
    check (proc.playState().songTime < 1.0e-9, "STOP while paused returns to the top");

    // CONTROL MODE: what leaves the engine, and that a switch never strands a note or doubles a clock
    proc.setParam (db01::params::clock, 1);
    proc.pressPlay();
    const auto external = run (proc, 188);
    // 188 blocks is a hair over one bar, so the next bar's first note may already be in
    std::cout << "      external: ons " << external.noteOns << " clocks " << external.clocks << " starts " << external.starts
              << " stops " << external.stops << "\n";
    check (external.noteOns >= 2 && external.noteOns <= 3 && external.clocks >= 90 && external.starts == 1 && external.stops == 0,
           "EXTERNAL: notes, clock and Start go out");
    proc.setParam (db01::params::ctl, (float) db01::panel::ControlMode::clock);
    const auto toClock = run (proc, 188);
    check (toClock.noteOns == 0 && toClock.clocks >= 90 && external.noteOns + toClock.noteOns == external.noteOffs + toClock.noteOffs,
           "CLOCK: no more notes, none left hanging, the clock keeps running");
    proc.setParam (db01::params::ctl, (float) db01::panel::ControlMode::internal);
    const auto toInternal = run (proc, 2);
    check (toInternal.stops == 1 && ! proc.playState().running, "INTERNAL: one Stop goes out and the companion transport pauses");
    proc.keyboardNote (60, true);
    proc.keyboardNote (60, false);
    const auto internal = run (proc, 188);
    check (internal.noteOns + internal.clocks + internal.starts + internal.continues + internal.stops == 0, "INTERNAL: nothing goes out, keyboard notes included");
    proc.setParam (db01::params::ctl, (float) db01::panel::ControlMode::external);
    proc.pressPlay();
    const auto back = run (proc, 188);
    check (back.noteOns >= 1 && back.starts + back.continues >= 1 && back.clocks >= 90, "EXTERNAL again: notes, Start and clock resume");
    // UI mode: a view choice only. Switching while running changes nothing the engine does or sends.
    const auto portBefore = proc.outputPortName();
    proc.setUiMode (db01::UiMode::full);
    const auto switched = run (proc, 94);
    check (proc.uiMode() == db01::UiMode::full && proc.playState().running && switched.noteOns >= 1 && switched.clocks >= 45
               && proc.output() == db01::PluginProcessor::Output::host && proc.outputPortName() == portBefore,
           "UI mode switch keeps the transport running, the notes and clock flowing and the routing as it was");
    proc.pressStop();
    run (proc, 2);
    proc.pressStop();
    run (proc, 1);

    juce::MemoryBlock state;
    proc.getStateInformation (state);
    db01::PluginProcessor restored;
    restored.setStateInformation (state.getData(), (int) state.getSize());
    check (restored.patterns().pattern (0) == proc.patterns().pattern (0), "patterns survive save / load");
    check (restored.output() == db01::PluginProcessor::Output::host && restored.paramInt (db01::params::transpose) == 12,
           "routing and parameters survive save / load");
    check (restored.uiMode() == db01::UiMode::full, "the UI mode survives save / load");

    bridgeChecks();
    std::cout << (failures == 0 ? "ALL CHECKS PASSED" : "CHECKS FAILED") << std::endl;
    return failures;
}
