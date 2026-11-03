#pragma once

#include "Core/Pattern.h"
#include <juce_core/juce_core.h>
#include <optional>

// The eight companion patterns as one compact JSON string. The format is the Max for Live device's pattr blob
// ({"v":1,"s":[[length, on,note,gate, ...], ...]}), so a pattern set can move between the two.
namespace db01::statecodec
{
using Slots = std::array<Pattern, config::slots>;

juce::String encode (const Slots& slots);

/** @returns exactly config::slots patterns, or nothing when the text is not a state this format describes */
std::optional<Slots> decode (const juce::String& text);
} // namespace db01::statecodec
