#include "Core/MidiBytes.h"
#include "Core/Config.h"
#include <algorithm>
#include <cmath>

namespace db01::midibytes
{
namespace
{
    std::uint8_t ch (int channel) { return (std::uint8_t) (std::clamp (channel, 1, 16) - 1); }
    std::uint8_t b7 (int v) { return (std::uint8_t) std::clamp (v, 0, 127); }
} // namespace

Bytes patternSelect (int channel, int bank, int pattern)
{
    const auto c = ch (channel);
    return { (std::uint8_t) (0xB0 | c), config::ccBankMsb, 0,
             (std::uint8_t) (0xB0 | c), config::ccBankLsb, (std::uint8_t) std::clamp (bank, 0, config::banks - 1),
             (std::uint8_t) (0xC0 | c), (std::uint8_t) std::clamp (pattern, 0, config::patternsPerBank - 1) };
}

Bytes modWheel (int channel, double value)
{
    const auto v14 = (int) std::lround (std::clamp (value, 0.0, 127.0) / 127.0 * 16383.0);
    const auto c = (std::uint8_t) (0xB0 | ch (channel));
    return { c, config::ccModWheel, (std::uint8_t) (v14 >> 7), c, config::ccModWheelLsb, (std::uint8_t) (v14 & 0x7F) };
}

Bytes pitchBend (int channel, int value)
{
    const int v = std::clamp (value + config::bendCentre, 0, 16383);
    return { (std::uint8_t) (0xE0 | ch (channel)), (std::uint8_t) (v & 0x7F), (std::uint8_t) (v >> 7) };
}

Bytes noteOn (int channel, int note) { return { (std::uint8_t) (0x90 | ch (channel)), b7 (note), config::velocity }; }

Bytes noteOff (int channel, int note) { return { (std::uint8_t) (0x90 | ch (channel)), b7 (note), 0 }; }

Bytes panic (int channel)
{
    auto bytes = Bytes { (std::uint8_t) (0xB0 | ch (channel)), config::ccAllNotesOff, 0 };
    const auto bend = pitchBend (channel, 0);
    bytes.insert (bytes.end(), bend.begin(), bend.end());
    return bytes;
}
} // namespace db01::midibytes
