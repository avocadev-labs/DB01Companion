// ProcessorCheck: drives the real PluginProcessor without a host. Output = host MIDI (nothing reaches CoreMIDI),
// the companion's own transport plays a pattern, and the notes, arming and state round trip are checked.
// Exit code = number of failures.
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
    int noteOns = 0, noteOffs = 0, other = 0, firstNote = -1;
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
            else
                ++c.other;
        }
    }
    return c;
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

    proc.pressPlay();
    run (proc, 1);
    check (! proc.playState().running && proc.playState().songTime > 0, "PLAY again pauses in place");
    proc.pressStop();
    run (proc, 1);
    check (proc.playState().songTime < 1.0e-9, "STOP while stopped returns to the top");

    juce::MemoryBlock state;
    proc.getStateInformation (state);
    db01::PluginProcessor restored;
    restored.setStateInformation (state.getData(), (int) state.getSize());
    check (restored.patterns().pattern (0) == proc.patterns().pattern (0), "patterns survive save / load");
    check (restored.output() == db01::PluginProcessor::Output::host && restored.paramInt (db01::params::transpose) == 12,
           "routing and parameters survive save / load");

    std::cout << (failures == 0 ? "ALL CHECKS PASSED" : "CHECKS FAILED") << std::endl;
    return failures;
}
