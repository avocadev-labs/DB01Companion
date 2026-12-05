#pragma once

#include "Bridge/BridgeProtocol.h"
#include "Core/PanelModel.h"

/** The sequencer extension of the Avocado Bridge: a peer (AVO ROUTE's embedded sequencer) shows a device's own
    sequencer panel and plays it with the same presses as the plug-in's face. The plug-in stays the only engine and
    the only MIDI sender: requests are panel presses, never notes, and state travels as display text the plug-in has
    already worked out. Device-neutral: the device id says which panel layout the peer draws. docs/AVOCADO_BRIDGE.md. */
namespace db01::bridge::seq
{
inline constexpr auto deviceId = "db01";
inline constexpr int layoutVersion = 1;

namespace address
{
// peer → plug-in (token first)
inline constexpr auto subscribe = "/avo/seq/subscribe";     // token
inline constexpr auto unsubscribe = "/avo/seq/unsubscribe"; // token
inline constexpr auto press = "/avo/seq/press";             // token control arg y mods
inline constexpr auto drag = "/avo/seq/drag";               // token y
inline constexpr auto release = "/avo/seq/release";         // token
inline constexpr auto wheel = "/avo/seq/wheel";             // token control arg dir mods
// plug-in → peer (destination token, instance id, ...)
inline constexpr auto device = "/avo/seq/device";           // deviceId layoutVersion name
inline constexpr auto legends = "/avo/seq/legends";         // 16 x (label, kind)
inline constexpr auto state = "/avo/seq/state";             // key value key value ...
inline constexpr auto steps = "/avo/seq/steps";             // first, then 16 x "on note gate name"
} // namespace address

struct Request
{
    enum class Kind
    {
        subscribe,
        unsubscribe,
        press,
        drag,
        release,
        wheel
    };

    Kind kind = Kind::subscribe;
    juce::String token, control;
    int arg = 0, dir = 0;
    float y = 0.0f;              ///< panel units (the face's 1260 x 169 system)
    bool shift = false, alt = false, command = false;
};

/** Decodes a sequencer request. @returns nullopt for other addresses or malformed arguments. */
std::optional<Request> parseRequest (const juce::OSCMessage& message);

bool isSeqAddress (const juce::OSCMessage& message);

/** Encoders for the requests, for tests and probes. Modifiers travel as a string of 's', 'a', 'c' ("-" = none). */
juce::OSCMessage makePress (const juce::String& token, const juce::String& control, int arg, float y, const juce::String& mods);
juce::OSCMessage makeWheel (const juce::String& token, const juce::String& control, int arg, int dir, const juce::String& mods);

using Fields = std::vector<std::pair<juce::String, juce::String>>;

juce::OSCMessage makeDevice (const juce::String& to, const juce::String& instance, const juce::String& name);
juce::OSCMessage makeLegends (const juce::String& to, const juce::String& instance);
juce::OSCMessage makeState (const juce::String& to, const juce::String& instance, const Fields& fields);
/** @param cells "on note gate name" per visible step key, 16 of them. */
juce::OSCMessage makeSteps (const juce::String& to, const juce::String& instance, int first, const juce::StringArray& cells);

/** The 7-segment text as lit segments, one cell per "|": "bc|abdeg.|" (a '.' after the letters = decimal point). */
juce::String segmentsText (const juce::String& text);

const char* modeName (panel::Mode mode);
const char* lampName (panel::Lamp lamp);
const char* toneName (panel::Tone tone);
const char* levelName (panel::Level level);
} // namespace db01::bridge::seq
