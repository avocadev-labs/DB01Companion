#include "Bridge/SeqProtocol.h"

namespace db01
{
class SeqProtocolTests : public juce::UnitTest
{
public:
    SeqProtocolTests() : juce::UnitTest ("Bridge sequencer extension", "DB-01") {}

    void runTest() override
    {
        using namespace bridge::seq;

        beginTest ("press: control, arg, panel y and modifiers");
        {
            const auto r = parseRequest (makePress ("tok", "key", 4, 118.5f, "sc"));
            expect (r.has_value() && r->kind == Request::Kind::press);
            expectEquals (r->control, juce::String ("key"));
            expectEquals (r->arg, 4);
            expectWithinAbsoluteError (r->y, 118.5f, 1.0e-4f);
            expect (r->shift && r->command && ! r->alt);
            expect (! parseRequest (makePress ("tok", "key", 1, 0, "-"))->shift);
        }

        beginTest ("wheel: direction is a sign; Max's ints are numbers too");
        {
            const auto r = parseRequest (makeWheel ("tok", "enc-note", 0, -3, "-"));
            expect (r.has_value() && r->kind == Request::Kind::wheel && r->dir == -1);
            juce::OSCMessage drag { juce::OSCAddressPattern (address::drag) };
            drag.addString ("tok");
            drag.addInt32 (90);
            expectWithinAbsoluteError (parseRequest (drag)->y, 90.0f, 1.0e-4f);
        }

        beginTest ("malformed requests are refused");
        {
            juce::OSCMessage noToken { juce::OSCAddressPattern (address::subscribe) };
            expect (! parseRequest (noToken).has_value());
            juce::OSCMessage shortPress { juce::OSCAddressPattern (address::press) };
            shortPress.addString ("tok");
            shortPress.addString ("key");
            expect (! parseRequest (shortPress).has_value());
            expect (! isSeqAddress (juce::OSCMessage (juce::OSCAddressPattern ("/avo/discover"))));
        }

        beginTest ("state: key / value pairs, empty text as '-'");
        {
            const auto m = makeState ("peer", "inst", { { "word", "PLAYING" }, { "warning", "" } });
            expectEquals (m.size(), 6);
            expectEquals (m[2].getString(), juce::String ("word"));
            expectEquals (m[5].getString(), juce::String ("-"));
        }

        beginTest ("legends: the 16 printed SHIFT functions, unsupported ones marked none");
        {
            const auto m = makeLegends ("peer", "inst");
            expectEquals (m.size(), 2 + 32);
            expectEquals (m[2].getString(), juce::String ("ACC"));
            expectEquals (m[3].getString(), juce::String ("none"));
            expectEquals (m[2 + 2 * 14].getString(), juce::String ("BANK"));
            expectEquals (m[3 + 2 * 14].getString(), juce::String ("mode"));
        }

        beginTest ("7-segment text travels as lit segments");
        {
            expectEquals (segmentsText ("120"), juce::String ("bc|abdeg|abcdef"));
            expect (segmentsText ("C.2").contains ("."));
        }
    }
};

static SeqProtocolTests seqProtocolTests;
} // namespace db01
