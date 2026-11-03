#include "Core/Pattern.h"
#include <juce_core/juce_core.h>

namespace db01
{
class PatternTests : public juce::UnitTest
{
public:
    PatternTests() : juce::UnitTest ("Pattern", "DB-01") {}

    void runTest() override
    {
        beginTest ("edits clamp and never touch other steps");
        {
            Pattern p;
            p = pattern::setNote (p, 3, 200);
            p = pattern::setGate (p, 3, 1);
            expectEquals (p.steps[3].note, 127);
            expectEquals (p.steps[3].gate, config::minGate);
            expectEquals (p.steps[2].note, config::defaultNote);
            expect (pattern::setNote (p, 64, 1) == p, "an invalid index changes nothing");
            expectEquals (pattern::setLength (p, 0).length, 1);
            expectEquals (pattern::setLength (p, 99).length, config::maxSteps);
        }

        beginTest ("plain steps play at their gate");
        {
            auto p = pattern::toggle (Pattern {}, 0);
            p = pattern::toggle (p, 4);
            const auto events = pattern::playEvents (p, 2);
            expectEquals ((int) events.size(), 2);
            expect (events[0] == PlayEvent { 0, config::defaultNote + 2, 0.5 });
            expectEquals (events[1].step, 4);
        }

        beginTest ("a tie into the same note merges, into another note overlaps");
        {
            auto p = pattern::setGate (pattern::toggle (pattern::toggle (Pattern {}, 0), 1), 0, 100);
            auto events = pattern::playEvents (p, 0);
            expectEquals ((int) events.size(), 1);
            expectWithinAbsoluteError (events[0].length, 1.5, 1.0e-9);

            p = pattern::setNote (p, 1, 50);
            events = pattern::playEvents (p, 0);
            expectEquals ((int) events.size(), 2);
            expectWithinAbsoluteError (events[0].length, 1.0 + config::tieOverlap, 1.0e-9);
        }

        beginTest ("rotate stays inside the length; octave shift clamps");
        {
            auto p = pattern::setLength (pattern::toggle (Pattern {}, 0), 4);
            p = pattern::rotate (p, 1);
            expect (p.steps[1].on && ! p.steps[0].on);
            p = pattern::rotate (p, -2);
            expect (p.steps[3].on, "wraps at the length");
            p = pattern::setNote (p, 3, 120);
            expectEquals (pattern::shiftOctave (p, 1).steps[3].note, 127);
        }

        beginTest ("clear keeps the length");
        {
            const auto p = pattern::clear (pattern::setLength (pattern::toggle (Pattern {}, 2), 24));
            expectEquals (p.length, 24);
            expect (! p.steps[2].on);
        }
    }
};

static PatternTests patternTests;
} // namespace db01
