#pragma once

#include "Core/PanelModel.h"
#include <juce_gui_basics/juce_gui_basics.h>

// Drawing helpers for the DB-01 face, in panel units (1260 x 169). Ported from the Max device's jsui panel so the
// two look the same: colours, fitted text, lamps, round keys, dome knobs, the 7-segment display and the lettering.
namespace db01::draw
{
namespace colour
{
    juce::Colour rgba (float r, float g, float b, float a = 1.0f);
    juce::Colour mix (juce::Colour a, juce::Colour b, float k);
    juce::Colour tone (panel::Tone t);

    inline const juce::Colour shellTop = rgba (0.075f, 0.075f, 0.08f), shellBottom = rgba (0.035f, 0.035f, 0.04f);
    inline const juce::Colour legend = rgba (0.86f, 0.86f, 0.88f), dim = rgba (0.47f, 0.47f, 0.5f);
    inline const juce::Colour faint = rgba (0.30f, 0.30f, 0.32f), white = rgba (0.95f, 0.95f, 0.96f);
    inline const juce::Colour red = rgba (1.0f, 0.18f, 0.12f), green = rgba (0.38f, 0.86f, 0.46f);
    inline const juce::Colour amber = rgba (1.0f, 0.62f, 0.15f), ember = rgba (0.9f, 0.35f, 0.25f);
    inline const juce::Colour grey = rgba (0.55f, 0.55f, 0.57f), segOff = rgba (0.20f, 0.04f, 0.03f);
    inline const juce::Colour capOff = rgba (0.62f, 0.62f, 0.64f), capOffEdge = rgba (0.38f, 0.38f, 0.40f);
    inline const juce::Colour coral = rgba (1.0f, 0.42f, 0.34f), coralGlow = rgba (1.0f, 0.32f, 0.22f);
    inline const juce::Colour black = rgba (0.02f, 0.02f, 0.025f);
} // namespace colour

inline constexpr float fontBump = 2.0f;  // every label two points above its design size, for legibility
inline constexpr float roundKeyRadius = 8.0f;
inline constexpr float ledRadius = 3.5f;

enum class Align { left, centre, right };
enum class Face { sans, mono, db };  // db = the unit's own lettering (Gui/DbFont)

/** A clickable area recorded while the face is painted. */
struct Hit
{
    juce::String id;
    juce::Rectangle<float> area;
    int arg = 0;
};

/** Where the helpers draw: the cached static layer (shell) or the live layer, which also records hit areas. */
struct Canvas
{
    juce::Graphics& g;
    bool shell = false;
    std::vector<Hit>* hits = nullptr;

    void hit (const juce::String& id, float x, float y, float w, float h, int arg = 0) const;
};

juce::Font font (Face face, float size);

/** One label at its design size + fontBump, never below the readability floor. A label wider than maxW (0 = no
    limit) is set smaller down to that floor, then cut with "…".
    @returns the drawn width */
float text (juce::Graphics& g, const juce::String& str, float x, float y, float size, juce::Colour c,
            Align align = Align::left, Face face = Face::sans, float maxW = 0.0f);
float measure (const juce::String& str, float size, Face face = Face::sans);

void fillCircle (juce::Graphics& g, float cx, float cy, float r);
void radial (juce::Graphics& g, float cx, float cy, float r, std::initializer_list<std::pair<float, juce::Colour>> stops);
void glow (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, float strength);
void led (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, float on);

/** Panel legends drawn as shapes: "play", "cont", "stop", "left", "right", "shift". */
void symbol (juce::Graphics& g, const juce::String& name, float cx, float cy);

/** A small round grey key like the DB-01's SHIFT/PLAY/BAR keys; lit = how strongly its lamp glows. */
void roundKey (const Canvas& c, const juce::String& id, float cx, float cy, const juce::String& sym,
               const juce::String& label, float lit, juce::Colour col, bool pressed);

/** A glossy black dome knob with a pointer and a printed tick scale. */
void dome (const Canvas& c, const juce::String& id, float cx, float cy, float r, float value01,
           const juce::String& label, const juce::String& sub);
void domeKnob (juce::Graphics& g, float cx, float cy, float r, float value01);

/** Three red 7-segment digits (panel::segmentCells) on a dark window. */
void sevenSegment (juce::Graphics& g, float x, float y, float cw, float ch, const juce::String& str, juce::Colour c);

/** A small square-cornered key with its label inside; lit = filled in its colour with a glow. */
void rectKey (const Canvas& c, const juce::String& id, float x, float y, float w, float h, const juce::String& label,
              bool lit, juce::Colour col, bool pressed, int arg = 0);

/** The unit's lettering ("DB-01", "BASSLINE"): wide squared outline letters with chamfered corners.
    @param wide width of the broad letters in cap heights
    @returns the drawn width */
float wordmark (juce::Graphics& g, const juce::String& word, float x, float y, float h, juce::Colour c, float wide,
                bool centred = false);
} // namespace db01::draw
