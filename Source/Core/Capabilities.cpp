#include "Core/Capabilities.h"
#include <cstring>

namespace db01::capability
{
namespace
{
    using C = Category;

    // Sound engine: firmware 1.10 compares CC 0, 1, 32, 33 and 123 only, so no knob or switch has a MIDI path.
    constexpr const char* noCc = "No MIDI CC exists for it (the firmware handles CC 0/1/32/33/123 only): the companion keeps a reference value";

    const std::vector<Fact> table {
        { "drive", "DRIVE", C::softwareOnly, noCc, "M p4, FW" },
        { "detune", "DETUNE", C::softwareOnly, noCc, "M p4, FW" },
        { "fm-lvl", "FM LVL", C::softwareOnly, noCc, "M p4, FW" },
        { "sub-lvl", "SUB LVL", C::softwareOnly, noCc, "M p4, FW" },
        { "noise-lvl", "NOISE LVL", C::softwareOnly, noCc, "M p4, FW" },
        { "vca-env", "VCA ENV", C::softwareOnly, "Release time; full clockwise = drone. The audio envelope the companion measures is not this knob", "M p4, FW" },
        { "vco-wave", "VCO WAVE", C::softwareOnly, "Three-position switch; no MIDI path", "M p4" },
        { "cutoff", "CUTOFF", C::softwareOnly, "Initial cutoff; the MOD track, live automation and the C.OFF CV jack add to it. No MIDI path", "M p4, p9, FW" },
        { "resonance", "RESONANCE", C::softwareOnly, noCc, "M p4, FW" },
        { "vcf-env", "VCF ENV", C::softwareOnly, noCc, "M p4, FW" },
        { "env-cv-lvl", "ENV/CV LVL", C::softwareOnly, noCc, "M p4, FW" },
        { "vcf-mode", "VCF MODE", C::softwareOnly, "BP / LP switch; no MIDI path", "M p4" },
        { "lfo-rate", "LFO RATE", C::softwareOnly, "Divider / multiplier when LFO SYN is on; no MIDI path", "M p4, p14, FW" },
        { "lfo-lvl", "LFO LVL", C::softwareOnly, noCc, "M p4, FW" },

        { "led-red", "RED LED", C::unverified, "Above VCA ENV. Described nowhere official; any animation is a simulation", "M p1 art" },
        { "led-yellow", "YELLOW LED", C::unverified, "Above VCF ENV. Described nowhere official; any animation is a simulation", "M p1 art" },
        { "display", "DISPLAY", C::softwareOnly, "The companion's 3 digits show its own state; the unit's display cannot be read", "M p5" },

        { "rec", "REC", C::unsupported, "Saves patterns, settings and live automation on the unit only; no MIDI path", "M p5, p9, p16" },
        { "cont", "CONT", C::softwareOnly, "Not on the unit: sends MIDI Continue (acted on with CLK = MID)", "FW" },
        { "shuffle", "SHUFFLE", C::unsupported, "SELECT/GATE while running; no MIDI path", "M p6" },
        { "config", "CONFIG", C::unsupported, "CLK, MIN, MOT, MCK, MIP, PBR, BRF, VOL, TUN, BKP, CAL, VER, RST are set on the unit only", "M p18" },

        { "step-acc", "ACC", C::unsupported, "Accent opens VCA and VCF slightly; velocity is ignored by the firmware", "M p8, FW" },
        { "step-slide", "SLIDE", C::approximated, "TIE sends overlapping notes; whether the unit glides on them is untested", "M p9, FW" },
        { "step-mod", "MOD", C::unverified, "The MOD track adds CV to cutoff; CC1 is accepted but what it modulates is undocumented", "M p9, FW" },
        { "step-pitch-env", "PITCH ENV", C::unsupported, "Per-step pitch envelope; no MIDI path", "M p10" },
        { "step-last", "LAST STEP", C::softwareOnly, "Sets the companion pattern's length", "M p7" },
        { "step-play-mode", "PLAY MODE", C::unsupported, "FWD / BWD / RND / PP / PPZ and step probability on the unit only", "M p7" },
        { "step-transp", "TRANSP", C::softwareOnly, "Transposes the companion pattern", "M p10" },
        { "step-scale", "SCALE", C::unsupported, "8 factory + 16 user scales on the unit only", "M p11" },
        { "step-arpegg", "ARPEGG", C::unsupported, "Set on the unit; in that mode it plays external MIDI notes", "M p12, FAQ" },
        { "step-lfo", "LFO", C::unsupported, "LFO menu on the unit only", "M p14" },
        { "step-rnd", "RND PATT", C::unsupported, "Randomises the unit's pattern only", "M p13" },
        { "step-clear", "CLEAR", C::softwareOnly, "Clears the companion pattern", "M p15" },
        { "step-copy", "COPY", C::softwareOnly, "Copies the companion pattern", "M p15" },
        { "step-paste", "PASTE", C::softwareOnly, "Pastes into the companion pattern", "M p16" },
        { "step-bank", "BANK", C::verified, "Bank Select CC0 + CC32 chooses the unit's bank for the next Program Change (fw 1.07+); untested on our unit", "CL 1.07, FW" },
        { "step-pattern", "PATTERN", C::verified, "Program Change loads the unit's pattern; MIP decides when (fw 1.10). The unit never reports which pattern plays", "CL 1.10, FW" },

        { "midi-note-in", "NOTE IN", C::verified, "Plays only in keyboard (SHIFT + PLAY, sequencer stopped) or arpeggiator mode; no MIDI message switches that", "FAQ, M p4, FW" },
        { "midi-velocity", "VELOCITY", C::unsupported, "Ignored except 0; the companion sends a fixed 100", "FW" },
        { "midi-clock", "CLOCK", C::verified, "F8 drives the unit's sequencer with CLK = MID; its own clock is heard on the return path", "M p18, FW, RIG" },
        { "midi-transport", "START / CONTINUE / STOP", C::verified, "Acted on with CLK = MID; Start rewinds, Stop does not. The unit sends Stop (heard); Start not yet observed", "FW, RIG" },
        { "midi-mod", "MOD WHEEL", C::unverified, "CC1 + CC33 accepted; the modulation target is undocumented", "M p4, FW" },
        { "midi-bend", "PITCH BEND", C::verified, "Range = the unit's PBR setting", "M p4, FW" },
        { "midi-panic", "ALL NOTES OFF", C::verified, "CC123 clears the held-note stack", "FW" },
        { "midi-identity", "HARDWARE IDENTITY", C::unsupported, "No SysEx, no Active Sensing: an open port never proves a DB-01 is there or what mode it is in", "FW, RIG" },
    };

    constexpr std::array<const char*, 16> legends {
        "step-acc", "step-slide", "step-mod", "step-pitch-env", "step-last", "step-play-mode", "step-transp", "step-scale",
        "step-arpegg", "step-lfo", "step-rnd", "step-clear", "step-copy", "step-paste", "step-bank", "step-pattern"
    };
} // namespace

juce::String categoryName (Category category)
{
    switch (category)
    {
        case Category::verified: return "VERIFIED";
        case Category::softwareOnly: return "SOFTWARE ONLY";
        case Category::approximated: return "APPROXIMATED";
        case Category::unsupported: return "UNSUPPORTED";
        case Category::unverified: return "UNVERIFIED";
    }
    return {};
}

const std::vector<Fact>& facts() { return table; }

const Fact* fact (const char* id)
{
    for (const auto& f : table)
        if (std::strcmp (f.id, id) == 0)
            return &f;
    return nullptr;
}

const std::array<const char*, 16>& shiftLegendIds() { return legends; }
} // namespace db01::capability
