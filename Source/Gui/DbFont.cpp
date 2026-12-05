#include "Gui/DbFont.h"

namespace db01::dbfont
{
namespace
{
    constexpr float chamfer = 0.27f;

    using Points = std::vector<juce::Point<float>>;

    struct GlyphPath
    {
        bool closed;
        Points points;
    };

    using Glyph = std::vector<GlyphPath>;

    /** Glyph outlines for a letter width w and stroke s, cap height 1. a = half the stroke, so lines are stroke
        centrelines and the outer edges land on 0..w and 0..1. */
    Glyph glyph (juce::juce_wchar ch, float w, float s)
    {
        const float a = s / 2, c = chamfer, m = 0.13f;
        const float L = a, R = w - a, T = a, B = 1 - a, mid = w / 2;
        switch (ch)
        {
            case 'A': return { { false, { { L, 1 }, { L, c }, { c, T }, { w - c, T }, { R, c }, { R, 1 } } }, { false, { { L, 0.56f }, { R, 0.56f } } } };
            case 'B':
                return { { true, { { L, T }, { w - c, T }, { R, c }, { R, 0.5f - m }, { w - m - a, 0.5f }, { R, 0.5f + m },
                                   { R, 1 - c }, { w - c, B }, { L, B } } },
                         { false, { { L, 0.5f }, { w - m - a, 0.5f } } } };
            case 'C': return { { false, { { w, T }, { c, T }, { L, c }, { L, 1 - c }, { c, B }, { w, B } } } };
            case 'D': return { { true, { { L, T }, { w - c, T }, { R, c }, { R, 1 - c }, { w - c, B }, { L, B } } } };
            case 'E': return { { false, { { w, T }, { L, T }, { L, B }, { w, B } } }, { false, { { L, 0.5f }, { w - 0.12f, 0.5f } } } };
            case 'F': return { { false, { { w, T }, { L, T }, { L, 1 } } }, { false, { { L, 0.5f }, { w - 0.12f, 0.5f } } } };
            case 'G': return { { false, { { w, T }, { c, T }, { L, c }, { L, 1 - c }, { c, B }, { R, B }, { R, 0.5f }, { w * 0.55f, 0.5f } } } };
            case 'H': return { { false, { { L, 0 }, { L, 1 } } }, { false, { { R, 0 }, { R, 1 } } }, { false, { { L, 0.5f }, { R, 0.5f } } } };
            case 'I':
            case '1': return { { false, { { a, 0 }, { a, 1 } } } };
            case 'J': return { { false, { { R, 0 }, { R, 1 - c }, { w - c, B }, { 0, B } } } };
            case 'K':
                return { { false, { { L, 0 }, { L, 1 } } }, { false, { { L, 0.5f }, { w - c, 0.5f }, { R, 0.5f - c }, { R, 0 } } },
                         { false, { { w - c, 0.5f }, { R, 0.5f + c }, { R, 1 } } } };
            case 'L': return { { false, { { L, 0 }, { L, B }, { w, B } } } };
            case 'M': return { { false, { { L, 1 }, { L, T }, { R, T }, { R, 1 } } }, { false, { { mid, T }, { mid, 0.7f } } } };
            case 'N': return { { false, { { L, 1 }, { L, T }, { w - c, T }, { R, c }, { R, 1 } } } };
            case 'O': return { { true, { { c, T }, { w - c, T }, { R, c }, { R, 1 - c }, { w - c, B }, { c, B }, { L, 1 - c }, { L, c } } } };
            case 'P': return { { false, { { L, 1 }, { L, T }, { w - c, T }, { R, c }, { R, 0.5f - c / 2 }, { w - c / 2, 0.5f }, { L, 0.5f } } } };
            case 'Q':
                return { { true, { { c, T }, { w - c, T }, { R, c }, { R, 1 - c }, { w - c, B }, { c, B }, { L, 1 - c }, { L, c } } },
                         { false, { { w * 0.6f, 1 - c * 1.2f }, { w, 1 } } } };
            case 'R':
                return { { false, { { L, 1 }, { L, T }, { w - c, T }, { R, c }, { R, 0.5f - c / 2 }, { w - c / 2, 0.5f }, { L, 0.5f } } },
                         { false, { { w * 0.6f, 0.5f }, { R, 0.5f + c }, { R, 1 } } } };
            case 'S':
                return { { false, { { w, T }, { c, T }, { L, c }, { L, 0.5f - c / 2 }, { c / 2 + a, 0.5f }, { w - c / 2 - a, 0.5f },
                                    { R, 0.5f + c / 2 }, { R, 1 - c }, { w - c, B }, { 0, B } } } };
            case 'T': return { { false, { { 0, T }, { w, T } } }, { false, { { mid, T }, { mid, 1 } } } };
            case 'U': return { { false, { { L, 0 }, { L, 1 - c }, { c, B }, { w - c, B }, { R, 1 - c }, { R, 0 } } } };
            case 'V': return { { false, { { L, 0 }, { L, 0.6f }, { mid, B }, { R, 0.6f }, { R, 0 } } } };
            case 'W': return { { false, { { L, 0 }, { L, B }, { R, B }, { R, 0 } } }, { false, { { mid, B }, { mid, 0.3f } } } };
            case 'X': return { { false, { { L, 0 }, { R, 1 } } }, { false, { { R, 0 }, { L, 1 } } } };
            case 'Y': return { { false, { { L, 0 }, { mid, 0.5f }, { R, 0 } } }, { false, { { mid, 0.5f }, { mid, 1 } } } };
            case 'Z': return { { false, { { 0, T }, { R, T }, { R, c }, { L, 1 - c }, { L, B }, { w, B } } } };
            case '0': return { { true, { { L, T }, { R, T }, { R, B }, { L, B } } } };
            case '2': return { { false, { { 0, T }, { w - c, T }, { R, c }, { R, 0.5f }, { L, 0.5f }, { L, B }, { w, B } } } };
            case '3': return { { false, { { 0, T }, { w - c, T }, { R, c }, { R, 1 - c }, { w - c, B }, { 0, B } } }, { false, { { w * 0.3f, 0.5f }, { R, 0.5f } } } };
            case '4': return { { false, { { L, 0 }, { L, 0.62f }, { w, 0.62f } } }, { false, { { w * 0.72f, 0.3f }, { w * 0.72f, 1 } } } };
            case '5': return { { false, { { w, T }, { L, T }, { L, 0.5f }, { w - c, 0.5f }, { R, 0.5f + c }, { R, 1 - c }, { w - c, B }, { 0, B } } } };
            case '6': return { { false, { { w, T }, { c, T }, { L, c }, { L, B }, { R, B }, { R, 0.5f }, { L, 0.5f } } } };
            case '7': return { { false, { { 0, T }, { R, T }, { R, 1 } } } };
            case '8': return { { true, { { c, T }, { w - c, T }, { R, c }, { R, 1 - c }, { w - c, B }, { c, B }, { L, 1 - c }, { L, c } } }, { false, { { L, 0.5f }, { R, 0.5f } } } };
            case '9': return { { false, { { R, 0.5f }, { L, 0.5f }, { L, T }, { R, T }, { R, 1 - c }, { w - c, B }, { 0, B } } } };
            case '-': return { { false, { { 0.05f, 0.5f }, { w - 0.05f, 0.5f } } } };
            case '+': return { { false, { { 0.05f, 0.5f }, { w - 0.05f, 0.5f } } }, { false, { { mid, 0.22f }, { mid, 0.78f } } } };
            case '/': return { { false, { { 0, 1 }, { w, 0 } } } };
            case '.': return { { false, { { a, 1 - s }, { a, 1 } } } };
            case ':': return { { false, { { a, 0.22f }, { a, 0.22f + s } } }, { false, { { a, 1 - s }, { a, 1 } } } };
            case '#':
                return { { false, { { w * 0.35f, 0.1f }, { w * 0.35f, 0.9f } } }, { false, { { w * 0.7f, 0.1f }, { w * 0.7f, 0.9f } } },
                         { false, { { 0, 0.35f }, { w, 0.35f } } }, { false, { { 0, 0.68f }, { w, 0.68f } } } };
            // Punctuation and symbols the panel's status text uses, so every label can stay in the DB lettering.
            case 0xb7: return { { false, { { a, 0.5f - a }, { a, 0.5f + a } } } };
            case '\'': return { { false, { { a, 0 }, { a, 0.3f } } } };
            case '"': return { { false, { { a, 0 }, { a, 0.3f } } }, { false, { { R, 0 }, { R, 0.3f } } } };
            case ',': return { { false, { { a, 1 - s }, { a, 1.15f } } } };
            case '!': return { { false, { { a, 0 }, { a, 0.68f } } }, { false, { { a, 1 - s }, { a, 1 } } } };
            case '?':
                return { { false, { { 0, T }, { w - c, T }, { R, c }, { R, 0.42f }, { mid, 0.56f }, { mid, 0.72f } } },
                         { false, { { mid, 1 - s }, { mid, 1 } } } };
            case '(': return { { false, { { w, T }, { L, c }, { L, 1 - c }, { w, B } } } };
            case ')': return { { false, { { 0, T }, { R, c }, { R, 1 - c }, { 0, B } } } };
            case '=': return { { false, { { 0, 0.34f }, { w, 0.34f } } }, { false, { { 0, 0.66f }, { w, 0.66f } } } };
            case '_': return { { false, { { 0, B }, { w, B } } } };
            case '%':
                return { { false, { { 0, 1 }, { w, 0 } } }, { false, { { a, 0 }, { a, s } } }, { false, { { R, 1 - s }, { R, 1 } } } };
            case 0x25b2: return { { true, { { mid, T }, { R, B }, { L, B } } } };
            case 0x25bc: return { { true, { { L, T }, { R, T }, { mid, B } } } };
            case 0x2713: return { { false, { { L, 0.55f }, { w * 0.38f, B }, { R, T } } } };
            case 0x2195:
                return { { false, { { mid, 0 }, { mid, 1 } } }, { false, { { 0, 0.3f }, { mid, 0 }, { w, 0.3f } } },
                         { false, { { 0, 0.7f }, { mid, 1 }, { w, 0.7f } } } };
            case 0x2026:
                return { { false, { { a, 1 - s }, { a, 1 } } }, { false, { { mid, 1 - s }, { mid, 1 } } },
                         { false, { { R, 1 - s }, { R, 1 } } } };
            default: return {};
        }
    }

    juce::juce_wchar normalised (juce::juce_wchar ch)
    {
        if (ch == 0x2014 || ch == 0x2013) // em/en dash draw as the DB hyphen
            return '-';
        return juce::CharacterFunctions::toUpperCase (ch);
    }

    float glyphWidth (juce::juce_wchar ch, const Style& style)
    {
        switch (ch)
        {
            case 'I':
            case '1':
            case '.':
            case ':':
            case 0xb7:
            case '\'':
            case ',':
            case '!': return style.stroke;
            case '"': return 0.42f;
            case '(':
            case ')': return 0.42f;
            case '?': return std::min (0.75f, style.wide);
            case '=':
            case '_':
            case '%':
            case 0x25b2:
            case 0x25bc:
            case 0x2713: return 0.8f;
            case 0x2195: return 0.5f;
            case 0x2026: return 0.75f;
            case '-': return std::min (1.3f, style.wide * 1.13f);
            case '0': return std::min (1.1f, style.wide);
            case '/': return 0.6f;
            case '+':
            case '#': return 0.8f;
            case ' ': return 0.55f;
            default: return style.wide;
        }
    }
} // namespace

bool canDraw (const juce::String& text)
{
    for (const auto ch : text)
    {
        const auto up = normalised (ch);
        if (up != ' ' && glyph (up, 1.0f, 0.2f).empty())
            return false;
    }
    return true;
}

float width (const juce::String& text, float h, const Style& style)
{
    float total = 0;
    for (int i = 0; i < text.length(); ++i)
        total += (glyphWidth (normalised (text[i]), style) + (i > 0 ? style.gap : 0.0f)) * h;
    return total;
}

float draw (juce::Graphics& g, const juce::String& text, float x, float y, float h, const Style& style)
{
    const juce::PathStrokeType stroke (style.stroke * h, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);
    float cx = x;
    for (const auto raw : text)
    {
        const auto ch = normalised (raw);
        const float w = glyphWidth (ch, style);
        for (const auto& path : glyph (ch, w, style.stroke))
        {
            juce::Path p;
            for (size_t k = 0; k < path.points.size(); ++k)
            {
                const juce::Point<float> pt (cx + path.points[k].x * h, y + path.points[k].y * h);
                if (k == 0)
                    p.startNewSubPath (pt);
                else
                    p.lineTo (pt);
            }
            if (path.closed)
                p.closeSubPath();
            g.strokePath (p, stroke);
        }
        cx += (w + style.gap) * h;
    }
    return width (text, h, style);
}
} // namespace db01::dbfont
