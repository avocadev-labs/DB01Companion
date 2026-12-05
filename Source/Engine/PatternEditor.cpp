#include "Engine/PatternEditor.h"

namespace db01
{
namespace
{
    int slotIndex (int slot) { return juce::jlimit (0, config::slots - 1, slot); }
} // namespace

const Pattern& PatternEditor::pattern (int slot) const { return slots[(size_t) slotIndex (slot)]; }

void PatternEditor::select (int step)
{
    if (! pattern::isIndex (step) || step == selectedStep)
        return;
    selectedStep = step;
    ++rev;
}

void PatternEditor::commit (int slot, const Pattern& next)
{
    auto& target = slots[(size_t) slotIndex (slot)];
    if (target == next)
        return;
    target = next;
    ++rev;
    if (onChange)
        onChange();
}

void PatternEditor::toggle (int slot, int step)
{
    select (step);
    commit (slot, pattern::toggle (pattern (slot), step));
}

void PatternEditor::setNote (int slot, int step, int note)
{
    select (step);
    commit (slot, pattern::setNote (pattern (slot), step, note));
}

void PatternEditor::place (int slot, int step, int note)
{
    commit (slot, pattern::setNote (pattern::setOn (pattern (slot), step, true), step, note));
}

void PatternEditor::setGate (int slot, int step, int gate)
{
    select (step);
    commit (slot, pattern::setGate (pattern (slot), step, gate));
}

void PatternEditor::setLength (int slot, int length) { commit (slot, pattern::setLength (pattern (slot), length)); }
void PatternEditor::clear (int slot) { commit (slot, pattern::clear (pattern (slot))); }
void PatternEditor::copy (int slot) { clipboard = pattern (slot); }

bool PatternEditor::paste (int slot)
{
    if (! clipboard.has_value())
        return false;
    commit (slot, *clipboard);
    return true;
}

void PatternEditor::rotate (int slot, int dir) { commit (slot, pattern::rotate (pattern (slot), dir)); }
void PatternEditor::shiftOctave (int slot, int dir) { commit (slot, pattern::shiftOctave (pattern (slot), dir)); }

std::array<EventTable, config::slots> PatternEditor::tables() const
{
    std::array<EventTable, config::slots> out;
    for (size_t k = 0; k < out.size(); ++k)
        out[k] = EventTable::fromPattern (slots[k]);
    return out;
}

bool PatternEditor::restore (const juce::String& text)
{
    const auto decoded = statecodec::decode (text);
    if (! decoded.has_value())
        return false;
    slots = *decoded;
    ++rev;
    if (onChange)
        onChange();
    return true;
}
} // namespace db01
