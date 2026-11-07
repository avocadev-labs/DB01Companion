#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Host parameters: what the Max device exposed as Live parameters, minus Live-only ones (ROUTE, SYNC BPM). Step edits
// are not parameters on purpose: a host recalling them at load must never edit the pattern.
namespace db01::params
{
inline constexpr const char* slot = "slot";
inline constexpr const char* page = "page";
inline constexpr const char* follow = "follow";
inline constexpr const char* seq = "seq";             // SYNC RUN: the pattern plays with the transport
inline constexpr const char* clock = "clock";         // SYNC CLK: the companion sends MIDI clock + Start/Stop
inline constexpr const char* ctl = "ctl";             // CONTROL MODE: INTERNAL / EXTERNAL / CLOCK (panel::ControlMode)
inline constexpr const char* smart = "smart";         // SMART: suggest a control mode from the MIDI seen
inline constexpr const char* link = "link";           // NOTE LINK: notes the DB-01 plays itself land in the pattern
inline constexpr const char* transpose = "transpose";
inline constexpr const char* channel = "channel";
inline constexpr const char* bank = "bank";
inline constexpr const char* pattern = "pattern";
inline constexpr const char* autoPc = "autopc";
inline constexpr const char* pcBar = "pcbar";      // pattern changes wait for the send point before the next bar
inline constexpr const char* mod = "mod";
inline constexpr const char* bend = "bend";
inline constexpr const char* tempo = "tempo";         // the companion's own tempo, when the host gives none

juce::AudioProcessorValueTreeState::ParameterLayout createLayout (bool clockOnByDefault);
} // namespace db01::params
