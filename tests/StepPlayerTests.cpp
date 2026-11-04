#include "Engine/StepPlayer.h"

namespace db01
{
namespace
{
    struct Event
    {
        int at;
        std::vector<juce::uint8> bytes;
    };

    std::vector<Event> events (const juce::MidiBuffer& buffer)
    {
        std::vector<Event> out;
        for (const auto m : buffer)
            out.push_back ({ m.samplePosition, { m.data, m.data + m.numBytes } });
        return out;
    }

    int count (const std::vector<Event>& list, juce::uint8 status)
    {
        return (int) std::count_if (list.begin(), list.end(), [status] (const Event& e) { return e.bytes[0] == status; });
    }

    // 120 BPM at 48 kHz: one sixteenth = 6000 samples, one clock pulse = 1000 samples.
    BlockTime block (double ppq, int samples, bool running = true) { return { running, ppq, 120.0, 48000.0, samples }; }
} // namespace

class StepPlayerTests : public juce::UnitTest
{
public:
    StepPlayerTests() : juce::UnitTest ("Step player", "DB-01") {}

    void runTest() override
    {
        auto p = pattern::toggle (pattern::toggle (Pattern {}, 0), 1);
        p = pattern::setNote (p, 1, 50);
        const auto table = EventTable::fromPattern (p);

        beginTest ("notes land on their sample, gates release in time, transpose applies");
        {
            StepPlayer player;
            juce::MidiBuffer out;
            player.render (block (0.0, 12000), table, 12, 1, false, true, out);
            const auto e = events (out);
            expectEquals ((int) e.size(), 4);
            expect (e[0].at == 0 && e[0].bytes == std::vector<juce::uint8> { 0x90, 60, 100 });
            expect (e[1].at == 3000 && e[1].bytes[2] == 0, "50 % gate = half a step");
            expect (e[2].at == 6000 && e[2].bytes[1] == 62);
            expectEquals (player.currentStep(), 1);
        }

        beginTest ("a block boundary inside a gate still releases the note");
        {
            StepPlayer player;
            juce::MidiBuffer first, second;
            player.render (block (0.0, 2000), table, 0, 1, false, true, first);
            player.render (block (2000.0 / 24000.0, 2000), table, 0, 1, false, true, second);
            expectEquals (count (events (first), 0x90), 1);
            const auto e = events (second);
            expect (e.size() == 1 && e[0].at == 1000 && e[0].bytes[2] == 0);
        }

        beginTest ("clock: Start at the top, 24 ppqn, Stop when the transport stops");
        {
            StepPlayer player;
            juce::MidiBuffer out;
            player.render (block (0.0, 24000), table, 0, 1, true, false, out);
            const auto e = events (out);
            expectEquals (count (e, 0xFA), 1);
            expectEquals (count (e, 0xF8), 24);
            expectEquals (count (e, 0x90), 0, "SYNC RUN off = clock only");
            juce::MidiBuffer stop;
            player.render (block (1.0, 512, false), table, 0, 1, true, false, stop);
            expectEquals (count (events (stop), 0xFC), 1);
        }

        beginTest ("starting mid-song sends Continue");
        {
            StepPlayer player;
            juce::MidiBuffer out;
            player.render (block (3.0, 512), table, 0, 1, true, true, out);
            expectEquals (count (events (out), 0xFB), 1);
        }

        beginTest ("a jump releases held notes");
        {
            StepPlayer player;
            juce::MidiBuffer first, second;
            player.render (block (0.0, 100), table, 0, 1, false, true, first);
            player.render (block (8.0, 100), table, 0, 1, false, true, second);
            const auto e = events (second);
            expect (! e.empty() && e[0].bytes == std::vector<juce::uint8> { 0x90, 48, 0 });
        }

        beginTest ("RESYNC: Stop + Start on the next bar line, Stop at once while stopped");
        {
            StepPlayer player;
            juce::MidiBuffer a, b;
            // 4800 samples = 0.2 quarter notes: the second block runs 3.9 .. 4.1 and holds the bar line at 4.0
            player.render (block (3.7, 4800), table, 0, 1, false, false, a);
            player.requestRealign();
            player.render (block (3.9, 4800), table, 0, 1, false, false, b);
            const auto e = events (b);
            expect (e.size() == 2 && e[0].bytes[0] == 0xFC && e[1].bytes[0] == 0xFA);
            expect (e[0].at == 2400 && e[1].at == 2400, "on the bar line");

            StepPlayer stopped;
            juce::MidiBuffer s;
            stopped.requestRealign();
            stopped.render (block (0.0, 512, false), table, 0, 1, false, true, s);
            expectEquals (count (events (s), 0xFC), 1);
        }

        beginTest ("a tie across the loop point re-triggers instead of swallowing the note");
        {
            auto tie = pattern::setLength (pattern::toggle (Pattern {}, 0), 1);
            tie = pattern::setGate (tie, 0, 100);
            StepPlayer player;
            juce::MidiBuffer out;
            player.render (block (0.0, 13000), EventTable::fromPattern (tie), 0, 1, false, true, out);
            const auto e = events (out);
            int ons = 0;
            for (const auto& ev : e)
                ons += ev.bytes[0] == 0x90 && ev.bytes[2] > 0 ? 1 : 0;
            expectEquals (ons, 3);
            for (size_t i = 1; i < e.size(); ++i)
                if (e[i].bytes[2] > 0)
                    expect (e[i - 1].bytes[2] == 0 && e[i - 1].at == e[i].at, "off right before the next on");
        }

        beginTest ("PC at Bar: one 16th before the next bar line, never after it has passed");
        {
            // 120 BPM at 48 kHz: one quarter note = 24000 samples
            expectEquals (StepPlayer::patternSendOffset (block (3.5, 12000)), 6000);
            expectEquals (StepPlayer::patternSendOffset (block (3.75, 512)), 0);
            expectEquals (StepPlayer::patternSendOffset (block (0.0, 512)), -1);
            expectEquals (StepPlayer::patternSendOffset (block (3.8, 12000)), -1, "too late for bar 2: waits for bar 3");
            expectEquals (StepPlayer::patternSendOffset (block (7.5, 12000)), 6000);
        }
    }
};

static StepPlayerTests stepPlayerTests;
} // namespace db01
