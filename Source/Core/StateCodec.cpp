#include "Core/StateCodec.h"

namespace db01::statecodec
{
namespace
{
    Pattern decodeSlot (const juce::var& row)
    {
        Pattern p;
        const auto* items = row.getArray();
        if (items == nullptr || items->isEmpty())
            return p;
        p = pattern::setLength (p, (int) (*items)[0]);
        for (int i = 0; i < config::maxSteps; ++i)
        {
            const int at = 1 + i * 3;
            if (items->size() < at + 3)
                break;
            p = pattern::setGate (pattern::setNote (p, i, (int) (*items)[at + 1]), i, (int) (*items)[at + 2]);
            p = pattern::setOn (p, i, (int) (*items)[at] == 1);
        }
        return p;
    }
} // namespace

juce::String encode (const Slots& slots)
{
    juce::Array<juce::var> rows;
    for (const auto& p : slots)
    {
        juce::Array<juce::var> row;
        row.add (p.length);
        for (const auto& s : p.steps)
        {
            row.add (s.on ? 1 : 0);
            row.add (s.note);
            row.add (s.gate);
        }
        rows.add (row);
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("v", config::stateVersion);
    root->setProperty ("s", rows);
    return juce::JSON::toString (juce::var (root), juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::none));
}

std::optional<Slots> decode (const juce::String& text)
{
    const auto data = juce::JSON::parse (text);
    if (! data.isObject() || (int) data["v"] != config::stateVersion || ! data["s"].isArray())
        return std::nullopt;
    // var's operator[] doesn't check bounds: a shorter list (older or hand-edited Set) leaves the rest empty
    const auto* rows = data["s"].getArray();
    Slots slots;
    for (int k = 0; k < config::slots && k < rows->size(); ++k)
        slots[(size_t) k] = decodeSlot (rows->getReference (k));
    return slots;
}
} // namespace db01::statecodec
