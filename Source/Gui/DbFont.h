#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// The DB-01's own lettering as a stroke font: wide squared outline letters with 45° chamfers on the outer corners,
// as printed on the unit ("DB-01", "BASSLINE"). Erica Synths publishes no font file for it (their website only
// serves Roboto), so the glyphs are drawn as paths. Covers A-Z, 0-9, common punctuation
// and the panel symbols (· ▲ ▼ ✓ ↕ …); lower case is drawn upper, dashes as the hyphen.
namespace db01::dbfont
{
struct Style
{
    float wide = 1.15f;    ///< width of the broad letters, in cap heights
    float stroke = 0.2f;   ///< stroke width, in cap heights
    float gap = 0.38f;     ///< space between letters, in cap heights
};

/** The wordmark style ("DB-01" uses wide 1.45) and the tighter one used for panel labels. */
inline constexpr Style wordmarkStyle { 1.15f, 0.2f, 0.38f };
inline constexpr Style labelStyle { 0.68f, 0.16f, 0.24f };

/** @returns true when every character of @p text has a glyph */
bool canDraw (const juce::String& text);

/** @param h cap height @returns the drawn width of @p text */
float width (const juce::String& text, float h, const Style& style);

/** Draws @p text with its top-left corner at (x, y).
    @param h cap height
    @returns the drawn width */
float draw (juce::Graphics& g, const juce::String& text, float x, float y, float h, const Style& style);
} // namespace db01::dbfont
