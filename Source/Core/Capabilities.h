#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <vector>

// The hardware capability registry: what the companion can truthfully do with each DB-01 control and MIDI
// function, so every surface (compact face, full-size tabs, presets) labels a control the same way. One source
// of truth for the matrix in docs/CAPABILITIES.md; firmware facts in docs/DB01_MIDI.md.
namespace db01::capability
{
enum class Category
{
    verified,      ///< confirmed by Erica Synths' documentation, the firmware, or a test on the unit
    softwareOnly,  ///< managed inside the companion; the unit never sees or reports it
    approximated,  ///< estimated from signals that exist (MIDI heard, audio measured)
    unsupported,   ///< the hardware offers no path for it
    unverified     ///< documentation is silent or contradictory; needs a test on the unit
};

juce::String categoryName (Category category);  // "VERIFIED", "SOFTWARE ONLY", ...

/** One control or function. `id` is stable (presets and tests use it); `label` is the unit's printed name. */
struct Fact
{
    const char* id;
    const char* label;
    Category category;
    const char* note;    ///< one line: what the unit does, or why the category
    const char* source;  ///< "M p4" = manual page, "FW" = firmware 1.10, "FAQ" = product page, "RIG" = our unit
};

/** Every registered fact, in panel order: sound engine, indicators, sequencer keys, SHIFT legends, MIDI. */
const std::vector<Fact>& facts();

/** @returns the fact with this id, or null */
const Fact* fact (const char* id);

/** The SHIFT legend ids in step-key order (ACC .. PATTERN), for the step-key surfaces. */
const std::array<const char*, 16>& shiftLegendIds();
} // namespace db01::capability
