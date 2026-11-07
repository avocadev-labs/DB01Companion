#include "Engine/NoteLink.h"
#include "Core/Config.h"
#include <algorithm>
#include <cmath>

namespace db01::notelink
{
int targetStep (bool running, double songTime, double songTimeMs, double bpm, double noteMs, int length, int selected)
{
    const int n = std::max (1, std::min (config::maxSteps, length));
    if (! running)
        return std::max (0, std::min (n - 1, selected));
    const double ppq = songTime + (noteMs - songTimeMs) * bpm / 60000.0;
    const auto step = (long long) std::llround (ppq / config::ppqPerStep);
    return (int) (((step % n) + n) % n);
}
} // namespace db01::notelink
