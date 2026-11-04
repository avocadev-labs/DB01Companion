#pragma once

#include "Bridge/BridgeProtocol.h"

/** Argument helpers shared by the bridge's message codecs (v1 and the sequencer extension). */
namespace db01::bridge::osc
{
inline juce::String orNone (const juce::String& text)
{
    return text.isEmpty() ? juce::String (none) : text;
}

inline std::optional<juce::String> stringAt (const juce::OSCMessage& message, int index)
{
    if (index >= message.size() || ! message[index].isString())
        return std::nullopt;
    return message[index].getString();
}

/** A string argument with the "-" placeholder turned back into empty text. */
inline std::optional<juce::String> textAt (const juce::OSCMessage& message, int index)
{
    auto text = stringAt (message, index);
    if (text.has_value() && *text == none)
        text->clear();
    return text;
}

/** Max sends whole numbers as int32 and the rest as float32, so accept both. */
inline std::optional<float> numberAt (const juce::OSCMessage& message, int index)
{
    if (index >= message.size())
        return std::nullopt;
    const auto& argument = message[index];
    if (argument.isFloat32())
        return argument.getFloat32();
    if (argument.isInt32())
        return static_cast<float> (argument.getInt32());
    return std::nullopt;
}

inline std::optional<int> intAt (const juce::OSCMessage& message, int index)
{
    const auto number = numberAt (message, index);
    if (! number.has_value() || ! std::isfinite (*number))
        return std::nullopt;
    return juce::roundToInt (*number);
}

/** A message whose first two arguments are the destination token and our instance id. */
inline juce::OSCMessage addressed (const char* path, const juce::String& to, const juce::String& instance)
{
    juce::OSCMessage message { juce::OSCAddressPattern (path) };
    message.addString (to);
    message.addString (instance);
    return message;
}
} // namespace db01::bridge::osc
