#include "Plugin/NoteLinkTimer.h"
#include "Engine/NoteLink.h"
#include "Plugin/Parameters.h"
#include "Plugin/PluginProcessor.h"

namespace db01
{
namespace
{
    constexpr int pollMs = 20;
}

NoteLinkTimer::NoteLinkTimer (PluginProcessor& processor) : proc (processor) { startTimer (pollMs); }

NoteLinkTimer::~NoteLinkTimer() { stopTimer(); }

void NoteLinkTimer::timerCallback()
{
    ReturnMonitor::HardwareNote heard;
    while (proc.returnPath().popHardwareNote (heard))
    {
        if (! proc.paramBool (params::link))
            continue;
        const auto play = proc.playState();
        const int slot = proc.currentSlot();
        auto& patterns = proc.patterns();
        const int step = notelink::targetStep (play.running, play.songTime, play.songTimeMs, play.bpm, heard.atMs,
                                               patterns.pattern (slot).length, patterns.selected());
        patterns.place (slot, step, juce::jlimit (0, 127, heard.note - proc.paramInt (params::transpose)));
    }
}
} // namespace db01
