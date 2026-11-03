#include "Gui/Draw.h"
#include "Gui/DbFont.h"

namespace db01::draw
{
namespace colour
{
    juce::Colour rgba (float r, float g, float b, float a) { return juce::Colour::fromFloatRGBA (r, g, b, a); }

    juce::Colour mix (juce::Colour a, juce::Colour b, float k) { return a.interpolatedWith (b, k).withAlpha (1.0f); }

    juce::Colour tone (panel::Tone t)
    {
        switch (t)
        {
            case panel::Tone::playing: return red;
            case panel::Tone::confirmed: return green;
            case panel::Tone::pending: return amber;
            case panel::Tone::paused: return ember;
            case panel::Tone::off: break;
        }
        return grey;
    }
} // namespace colour

void Canvas::hit (const juce::String& id, float x, float y, float w, float h, int arg) const
{
    if (hits != nullptr)
        hits->push_back ({ id, { x, y, w, h }, arg });
}

juce::Font font (Face face, float size)
{
    return juce::Font (juce::FontOptions (face == Face::mono ? "Menlo" : "Arial", 10.0f, juce::Font::bold)
                           .withPointHeight (size));
}

float measure (const juce::String& str, float size, Face face)
{
    if (face == Face::db && dbfont::canDraw (str))
        return dbfont::width (str.toUpperCase(), size * 0.72f, dbfont::labelStyle);
    return juce::GlyphArrangement::getStringWidth (font (face, size), str);
}

namespace
{
    // Cap height of the DB lettering for a given point size, so it sits on the same baseline as the sans labels.
    constexpr float dbCapRatio = 0.72f;

    float dbText (juce::Graphics& g, const juce::String& str, float x, float y, float size, juce::Colour c, Align align,
                  float maxW)
    {
        const auto& style = dbfont::labelStyle;
        auto s = str.toUpperCase();
        float h = size * dbCapRatio;
        float w = dbfont::width (s, h, style);
        if (maxW > 0 && w > maxW)
        {
            h = std::max ((float) panel::minTextPx * dbCapRatio, h * maxW / w);
            while (s.length() > 1 && dbfont::width (s, h, style) > maxW)
                s = s.dropLastCharacters (1).trimEnd();
            w = dbfont::width (s, h, style);
        }
        const float left = align == Align::centre ? x - w / 2 : align == Align::right ? x - w : x;
        g.setColour (c);
        return dbfont::draw (g, s, left, y - h, h, style);
    }
} // namespace

float text (juce::Graphics& g, const juce::String& str, float x, float y, float size, juce::Colour c, Align align,
            Face face, float maxW)
{
    if (face == Face::db && dbfont::canDraw (str))
        return dbText (g, str, x, y, std::max ((float) panel::minTextPx, size + fontBump), c, align, maxW);
    if (face == Face::db)
        face = Face::sans;

    auto s = str;
    float sz = std::max ((float) panel::minTextPx, size + fontBump);
    float w = measure (s, sz, face);
    if (maxW > 0 && w > maxW)
    {
        sz = std::max ((float) panel::minTextPx, sz * maxW / w);
        w = measure (s, sz, face);
        if (w > maxW)
        {
            const auto ellipsis = juce::String::fromUTF8 ("\xe2\x80\xa6");
            int n = s.length() - 1;
            while (n > 1 && measure (s.substring (0, n).trimEnd() + ellipsis, sz, face) > maxW)
                --n;
            s = s.substring (0, n).trimEnd() + ellipsis;
            w = measure (s, sz, face);
        }
    }
    const float left = align == Align::centre ? x - w / 2 : align == Align::right ? x - w : x;
    juce::GlyphArrangement glyphs; // float positions: the panel is drawn scaled, so whole units would wobble
    glyphs.addLineOfText (font (face, sz), s, left, y);
    g.setColour (c);
    glyphs.draw (g);
    return w;
}

void fillCircle (juce::Graphics& g, float cx, float cy, float r) { g.fillEllipse (cx - r, cy - r, r * 2, r * 2); }

void radial (juce::Graphics& g, float cx, float cy, float r, std::initializer_list<std::pair<float, juce::Colour>> stops)
{
    juce::ColourGradient gradient;
    gradient.isRadial = true;
    gradient.point1 = { cx, cy };
    gradient.point2 = { cx + r, cy };
    for (const auto& [at, c] : stops)
        gradient.addColour (at, c);
    g.setGradientFill (gradient);
}

void glow (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, float strength)
{
    radial (g, cx, cy, r, { { 0.0f, c.withAlpha (0.55f * strength) }, { 0.45f, c.withAlpha (0.2f * strength) },
                            { 1.0f, c.withAlpha (0.0f) } });
    fillCircle (g, cx, cy, r);
}

void led (juce::Graphics& g, float cx, float cy, float r, juce::Colour c, float on)
{
    using namespace colour;
    if (on > 0)
        glow (g, cx, cy, r * 3, c, on);
    radial (g, cx - r * 0.3f, cy - r * 0.3f, r * 1.4f,
            { { 0.0f, on > 0 ? mix (c, white, 0.5f) : rgba (0.2f, 0.2f, 0.22f) },
              { 1.0f, on > 0 ? mix (c, rgba (0, 0, 0), 1.0f - on * 0.85f) : rgba (0.06f, 0.06f, 0.07f) } });
    fillCircle (g, cx, cy, r);
}

void symbol (juce::Graphics& g, const juce::String& name, float cx, float cy)
{
    g.setColour (colour::legend);
    const juce::PathStrokeType stroke (0.9f);
    juce::Path p;
    if (name == "play" || name == "cont")
    {
        const float x0 = name == "cont" ? cx - 4.5f : cx - 2.5f;
        p.addTriangle (x0, cy - 3, x0 + 5, cy, x0, cy + 3);
        if (name == "cont")
        {
            p.startNewSubPath (cx + 3, cy - 3);
            p.lineTo (cx + 3, cy + 3);
        }
        g.strokePath (p, stroke);
    }
    else if (name == "stop")
    {
        g.drawRect (juce::Rectangle<float> (cx - 2.8f, cy - 2.8f, 5.6f, 5.6f), 0.9f);
    }
    else if (name == "left" || name == "right")
    {
        const float d = name == "left" ? -1.0f : 1.0f;
        p.addTriangle (cx - d * 2, cy - 2.5f, cx + d * 2, cy, cx - d * 2, cy + 2.5f);
        g.fillPath (p);
    }
    else if (name == "shift")
    {
        g.drawRect (juce::Rectangle<float> (cx - 15, cy - 5, 30, 10.5f), 0.9f);
        text (g, "SHIFT", cx, cy + 3, 6.5f, colour::legend, Align::centre, Face::db);
    }
}

void roundKey (const Canvas& c, const juce::String& id, float cx, float cy, const juce::String& sym,
               const juce::String& label, float lit, juce::Colour col, bool pressed)
{
    using namespace colour;
    auto& g = c.g;
    const float r = roundKeyRadius;
    if (c.shell)
    {
        if (sym.isNotEmpty())
            symbol (g, sym, cx, cy + r + 8);
        if (label.isNotEmpty())
            text (g, label, cx, cy + r + (sym.isNotEmpty() ? 18.0f : 11.0f), 6.5f, legend, Align::centre, Face::db);
        return;
    }
    const float press = pressed ? 1.0f : 0.0f;
    if (lit > 0)
        glow (g, cx, cy, 15, col, lit);
    g.setColour (rgba (0, 0, 0, 0.6f));
    fillCircle (g, cx, cy + 1.2f, r + 0.5f);
    const auto top = lit > 0 ? mix (capOff, mix (col, white, 0.35f), lit) : rgba (0.50f, 0.50f, 0.52f);
    const auto bottom = lit > 0 ? mix (rgba (0.25f, 0.25f, 0.27f), col, lit) : rgba (0.27f, 0.27f, 0.29f);
    radial (g, cx - 2, cy - 2.5f + press, r + 3, { { 0.0f, top }, { 1.0f, bottom } });
    fillCircle (g, cx, cy + press, r - press * 0.4f);
    c.hit (id, cx - r - 3, cy - r - 3, r * 2 + 6, r * 2 + 6);
}

void domeKnob (juce::Graphics& g, float cx, float cy, float r, float value01)
{
    using namespace colour;
    g.setColour (rgba (0, 0, 0, 0.7f));
    fillCircle (g, cx, cy + 2, r);
    radial (g, cx - r * 0.35f, cy - r * 0.45f, r * 1.3f,
            { { 0.0f, rgba (0.40f, 0.40f, 0.43f) }, { 0.35f, rgba (0.12f, 0.12f, 0.13f) }, { 1.0f, rgba (0.02f, 0.02f, 0.025f) } });
    fillCircle (g, cx, cy, r);
    g.setColour (rgba (1, 1, 1, 0.18f));
    g.fillEllipse (cx - r * 0.55f, cy - r * 0.75f, r * 0.7f, r * 0.38f);
    const float a = (0.75f + 1.5f * juce::jlimit (0.0f, 1.0f, value01)) * juce::MathConstants<float>::pi;
    g.setColour (white);
    g.drawLine ({ cx + std::cos (a) * r * 0.35f, cy + std::sin (a) * r * 0.35f, cx + std::cos (a) * (r - 2),
                  cy + std::sin (a) * (r - 2) },
                2.0f);
}

void dome (const Canvas& c, const juce::String& id, float cx, float cy, float r, float value01,
           const juce::String& label, const juce::String& sub)
{
    constexpr float labelW = 62.0f;
    auto& g = c.g;
    if (! c.shell)
    {
        domeKnob (g, cx, cy, r, value01);
        if (sub.isNotEmpty())
            text (g, sub, cx, cy + r + 23, 6.5f, colour::dim, Align::centre, Face::sans, labelW);
        c.hit (id, cx - r - 6, cy - r - 6, r * 2 + 12, r * 2 + 14);
        return;
    }
    g.setColour (colour::faint);
    for (int i = 0; i <= 10; ++i)
    {
        const float a = (0.75f + 1.5f * (float) i / 10.0f) * juce::MathConstants<float>::pi;
        const bool major = i % 5 == 0;
        const float outer = r + (major ? 5.5f : 4.5f);
        g.drawLine ({ cx + std::cos (a) * (r + 2.5f), cy + std::sin (a) * (r + 2.5f), cx + std::cos (a) * outer,
                      cy + std::sin (a) * outer },
                    major ? 1.1f : 0.7f);
    }
    text (g, label, cx, cy + r + 14, 7, colour::legend, Align::centre, Face::db, labelW);
}

namespace
{
    void segmentDigit (juce::Graphics& g, float x, float y, float w, float h, const panel::SegmentCell& cell, juce::Colour c)
    {
        const float t = std::max (2.0f, w * 0.17f), m = h / 2;
        const std::pair<char, juce::Rectangle<float>> bars[] = {
            { 'a', { x + t, y, w - 2 * t, t } }, { 'd', { x + t, y + h - t, w - 2 * t, t } },
            { 'g', { x + t, y + m - t / 2, w - 2 * t, t } }, { 'f', { x, y + t * 0.6f, t, m - t } },
            { 'b', { x + w - t, y + t * 0.6f, t, m - t } }, { 'e', { x, y + m + t * 0.4f, t, m - t } },
            { 'c', { x + w - t, y + m + t * 0.4f, t, m - t } }
        };
        for (const auto& [name, bar] : bars)
        {
            const bool on = cell.segments.containsChar (name);
            if (on)
            {
                g.setColour (c.withMultipliedAlpha (0.35f));
                g.fillRoundedRectangle (bar.expanded (1.0f), t / 2 + 1);
            }
            g.setColour (on ? c : colour::segOff);
            g.fillRoundedRectangle (bar, t / 2);
        }
        g.setColour (cell.dp ? c : colour::segOff);
        fillCircle (g, x + w + t * 0.9f, y + h - t / 2, t / 2);
    }
} // namespace

void sevenSegment (juce::Graphics& g, float x, float y, float cw, float ch, const juce::String& str, juce::Colour c)
{
    const auto cells = panel::segmentCells (str);
    const float pitch = cw + cw * 0.45f;
    g.setColour (colour::rgba (0.02f, 0, 0));
    g.fillRoundedRectangle (x - 6, y - 5, (float) cells.size() * pitch + 8, ch + 10, 3);
    for (size_t i = 0; i < cells.size(); ++i)
        segmentDigit (g, x + (float) i * pitch, y, cw, ch, cells[i], c);
}

void rectKey (const Canvas& c, const juce::String& id, float x, float y, float w, float h, const juce::String& label,
              bool lit, juce::Colour col, bool pressed, int arg)
{
    using namespace colour;
    if (c.shell)
        return;
    auto& g = c.g;
    if (lit)
        glow (g, x + w / 2, y + h / 2, 12, col, 0.5f);
    g.setColour (lit ? col : pressed ? grey : faint);
    g.fillRoundedRectangle (x, y, w, h, 2);
    text (g, label, x + w / 2, y + h / 2 + 3, 6.5f, lit ? white : legend, Align::centre, Face::db, w - 4);
    c.hit (id, x, y, w, h, arg);
}

float wordmark (juce::Graphics& g, const juce::String& word, float x, float y, float h, juce::Colour c, float wide,
                bool centred)
{
    auto style = dbfont::wordmarkStyle;
    style.wide = wide;
    const float w = dbfont::width (word, h, style);
    g.setColour (c);
    return dbfont::draw (g, word, centred ? x - w / 2 : x, y, h, style);
}
} // namespace db01::draw
