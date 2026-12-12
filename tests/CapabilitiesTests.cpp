#include "Core/Capabilities.h"
#include "Core/PanelModel.h"
#include <set>

namespace db01
{
class CapabilitiesTests : public juce::UnitTest
{
public:
    CapabilitiesTests() : juce::UnitTest ("Capability registry", "DB-01") {}

    void runTest() override
    {
        using namespace capability;

        beginTest ("ids are unique and every fact is complete");
        std::set<juce::String> ids;
        for (const auto& f : facts())
        {
            expect (ids.insert (f.id).second, juce::String ("duplicate id ") + f.id);
            expect (juce::String (f.label).isNotEmpty() && juce::String (f.note).isNotEmpty() && juce::String (f.source).isNotEmpty(), f.id);
            expect (categoryName (f.category).isNotEmpty());
        }
        expect (fact ("nonesuch") == nullptr);

        beginTest ("the SHIFT legends match the face, in step-key order");
        const auto& keys = panel::shiftKeys();
        for (size_t k = 0; k < keys.size(); ++k)
        {
            const auto* f = fact (shiftLegendIds()[k]);
            expect (f != nullptr && juce::String (f->label) == keys[k].label, keys[k].label);
            // a legend the face lets act must be something the companion does itself
            if (keys[k].kind != panel::ShiftKind::none)
                expect (f != nullptr && (f->category == Category::softwareOnly || f->category == Category::verified), keys[k].label);
        }

        beginTest ("no synth knob claims a MIDI path");
        for (const auto* id : { "drive", "detune", "fm-lvl", "sub-lvl", "noise-lvl", "vca-env", "vco-wave", "cutoff",
                                "resonance", "vcf-env", "env-cv-lvl", "vcf-mode", "lfo-rate", "lfo-lvl" })
            expect (fact (id) != nullptr && fact (id)->category == Category::softwareOnly, id);
        expect (fact ("led-yellow")->category == Category::unverified);
        expect (fact ("midi-identity")->category == Category::unsupported);
    }
};

static CapabilitiesTests capabilitiesTests;
} // namespace db01
