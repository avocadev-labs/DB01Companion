#include "Core/MidiBytes.h"
#include <juce_core/juce_core.h>

namespace db01
{
class MidiBytesTests : public juce::UnitTest
{
public:
    MidiBytesTests() : juce::UnitTest ("MIDI bytes", "DB-01") {}

    void runTest() override
    {
        using B = midibytes::Bytes;

        beginTest ("pattern select = bank MSB 0, bank LSB, program change");
        expect (midibytes::patternSelect (2, 3, 15) == B { 0xB1, 0, 0, 0xB1, 32, 3, 0xC1, 15 });
        expect (midibytes::patternSelect (1, 99, -4) == B { 0xB0, 0, 0, 0xB0, 32, 7, 0xC0, 0 }, "clamped");

        beginTest ("mod wheel is 14-bit CC1 + CC33 and keeps whole 7-bit values");
        expect (midibytes::modWheel (1, 127) == B { 0xB0, 1, 127, 0xB0, 33, 127 });
        expect (midibytes::modWheel (1, 0) == B { 0xB0, 1, 0, 0xB0, 33, 0 });
        expectEquals ((int) midibytes::modWheel (1, 64)[2], 64);

        beginTest ("bend centres at 8192");
        expect (midibytes::pitchBend (1, 0) == B { 0xE0, 0, 64 });
        expect (midibytes::pitchBend (16, 8191) == B { 0xEF, 127, 127 });

        beginTest ("note off is a note on with velocity 0; panic re-centres bend");
        expect (midibytes::noteOff (1, 48) == B { 0x90, 48, 0 });
        expect (midibytes::panic (1) == B { 0xB0, 123, 0, 0xE0, 0, 64 });
    }
};

static MidiBytesTests midiBytesTests;
} // namespace db01
