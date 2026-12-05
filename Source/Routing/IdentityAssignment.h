#pragma once

#include <juce_core/juce_core.h>

namespace db01
{
/** Reads (never writes) Avocado MIDI Identity's assignments: which physical MIDI interface currently carries the
    DB-01. Identity forwards its "DB-01" port to that interface's OUT, and the DB-01's own MIDI OUT comes back on the
    same interface's IN, so this is where the return path is heard. */
namespace identity
{
    /** Parses the JSON Identity stores (defaults com.dor.avocadomidihub, key identity.assignments.v1).
        @returns the interface name assigned to the DB-01, or empty when none is */
    juce::String db01InterfaceFromJson (const juce::String& json);

    /** @returns the interface name assigned to the DB-01 in the installed Identity, or empty */
    juce::String db01Interface();
} // namespace identity
} // namespace db01
