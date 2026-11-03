#include "Core/StateCodec.h"

namespace db01
{
class StateCodecTests : public juce::UnitTest
{
public:
    StateCodecTests() : juce::UnitTest ("State codec", "DB-01") {}

    void runTest() override
    {
        beginTest ("round trip");
        {
            statecodec::Slots slots {};
            slots[0] = pattern::setGate (pattern::toggle (pattern::setLength (Pattern {}, 32), 5), 5, 100);
            slots[7] = pattern::setNote (Pattern {}, 63, 12);
            const auto decoded = statecodec::decode (statecodec::encode (slots));
            expect (decoded.has_value());
            expect (*decoded == slots);
        }

        beginTest ("reads the Max device's blob (short rows are padded with defaults)");
        {
            const auto decoded = statecodec::decode (R"({"v":1,"s":[[8,1,40,100,0,48,50],[16]]})");
            expect (decoded.has_value());
            expectEquals ((*decoded)[0].length, 8);
            expect ((*decoded)[0].steps[0] == Step { true, 40, 100 });
            expect ((*decoded)[0].steps[2] == Step {});
            expect ((*decoded)[5] == Pattern {});
        }

        beginTest ("rejects other text");
        expect (! statecodec::decode ("not json").has_value());
        expect (! statecodec::decode (R"({"v":2,"s":[]})").has_value());
    }
};

static StateCodecTests stateCodecTests;
} // namespace db01
