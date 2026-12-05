#include "Core/Pattern.h"
#include <algorithm>
#include <cmath>

namespace db01
{
namespace
{
    int clampInt (int v, int lo, int hi) { return std::clamp (v, lo, hi); }
} // namespace

namespace pattern
{
    bool isIndex (int i) { return i >= 0 && i < config::maxSteps; }

    Pattern toggle (const Pattern& p, int i)
    {
        return isIndex (i) ? setOn (p, i, ! p.steps[(size_t) i].on) : p;
    }

    Pattern setOn (const Pattern& p, int i, bool on)
    {
        if (! isIndex (i))
            return p;
        auto next = p;
        next.steps[(size_t) i].on = on;
        return next;
    }

    Pattern setNote (const Pattern& p, int i, int note)
    {
        if (! isIndex (i))
            return p;
        auto next = p;
        next.steps[(size_t) i].note = clampInt (note, 0, 127);
        return next;
    }

    Pattern setGate (const Pattern& p, int i, int gate)
    {
        if (! isIndex (i))
            return p;
        auto next = p;
        next.steps[(size_t) i].gate = clampInt (gate, config::minGate, config::tieGate);
        return next;
    }

    Pattern setLength (const Pattern& p, int n)
    {
        auto next = p;
        next.length = clampInt (n, 1, config::maxSteps);
        return next;
    }

    Pattern clear (const Pattern& p)
    {
        Pattern next;
        next.length = p.length;
        return next;
    }

    Pattern rotate (const Pattern& p, int dir)
    {
        const int n = p.length;
        auto next = p;
        for (int i = 0; i < n; ++i)
            next.steps[(size_t) i] = p.steps[(size_t) (((i - dir) % n + n) % n)];
        return next;
    }

    Pattern shiftOctave (const Pattern& p, int dir)
    {
        auto next = p;
        for (auto& s : next.steps)
            s.note = clampInt (s.note + 12 * dir, 0, 127);
        return next;
    }

    std::vector<PlayEvent> playEvents (const Pattern& p, int transpose)
    {
        std::vector<PlayEvent> events;
        const int n = p.length;
        int i = 0;
        while (i < n)
        {
            const auto& s = p.steps[(size_t) i];
            if (! s.on)
            {
                ++i;
                continue;
            }
            int end = i;
            while (p.steps[(size_t) end].gate >= config::tieGate && end + 1 < n
                   && p.steps[(size_t) end + 1].on && p.steps[(size_t) end + 1].note == s.note)
                ++end;
            const auto& last = p.steps[(size_t) end];
            const bool nextOn = end + 1 < n && p.steps[(size_t) end + 1].on;
            const double tail = last.gate >= config::tieGate ? 1.0 + (nextOn ? config::tieOverlap : 0.0)
                                                             : last.gate / 100.0;
            const double length = std::round ((end - i + tail) * 1000.0) / 1000.0;
            events.push_back ({ i, clampInt (s.note + transpose, 0, 127), length });
            i = end + 1;
        }
        return events;
    }
} // namespace pattern

const char* noteLetter (int note)
{
    static const char* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((note % 12) + 12) % 12];
}

int noteOctave (int note) { return note / 12 - 2; }
} // namespace db01
