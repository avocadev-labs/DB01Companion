#pragma once

#include "Core/StateCodec.h"
#include "Engine/StepPlayer.h"

namespace db01
{
/** The eight companion patterns and the edits the panel makes to them. Message thread only; every edit bumps the
    revision and calls onChange, which republishes the play tables to the audio thread. */
class PatternEditor
{
public:
    using Slots = statecodec::Slots;

    const Pattern& pattern (int slot) const;
    /** The selected step, 0..63 (the encoders edit it). */
    int selected() const noexcept { return selectedStep; }
    void select (int step);

    void toggle (int slot, int step);
    void setNote (int slot, int step, int note);
    /** NOTE LINK: a note the DB-01 played lands on a step: on, with that note, gate kept. The selection stays. */
    void place (int slot, int step, int note);
    void setGate (int slot, int step, int gate);
    void setLength (int slot, int length);
    void clear (int slot);
    void copy (int slot);
    /** @returns false when nothing was copied yet */
    bool paste (int slot);
    void rotate (int slot, int dir);
    void shiftOctave (int slot, int dir);

    std::array<EventTable, config::slots> tables() const;

    juce::String encode() const { return statecodec::encode (slots); }
    /** @returns false (and changes nothing) when the text is not a saved pattern set */
    bool restore (const juce::String& text);

    juce::uint32 revision() const noexcept { return rev; }
    std::function<void()> onChange;

private:
    void commit (int slot, const Pattern& next);

    Slots slots {};
    std::optional<Pattern> clipboard;
    int selectedStep = 0;
    juce::uint32 rev = 0;
};
} // namespace db01
