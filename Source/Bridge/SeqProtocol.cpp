#include "Bridge/SeqProtocol.h"
#include "Bridge/OscArgs.h"

namespace db01::bridge::seq
{
using osc::addressed;
using osc::intAt;
using osc::numberAt;
using osc::orNone;
using osc::stringAt;
using osc::textAt;

namespace
{
    void applyMods (Request& request, const juce::String& mods)
    {
        request.shift = mods.containsChar ('s');
        request.alt = mods.containsChar ('a');
        request.command = mods.containsChar ('c');
    }

    const char* kindName (panel::ShiftKind kind)
    {
        switch (kind)
        {
            case panel::ShiftKind::act: return "act";
            case panel::ShiftKind::mode: return "mode";
            case panel::ShiftKind::none: break;
        }
        return "none";
    }
} // namespace

bool isSeqAddress (const juce::OSCMessage& message)
{
    return message.getAddressPattern().toString().startsWith ("/avo/seq/");
}

std::optional<Request> parseRequest (const juce::OSCMessage& message)
{
    const auto path = message.getAddressPattern().toString();
    const auto token = stringAt (message, 0);
    if (! token.has_value() || token->isEmpty())
        return std::nullopt;
    Request request;
    request.token = *token;
    if (path == address::subscribe || path == address::unsubscribe || path == address::release)
    {
        request.kind = path == address::subscribe     ? Request::Kind::subscribe
                     : path == address::unsubscribe   ? Request::Kind::unsubscribe
                                                      : Request::Kind::release;
        return request;
    }
    if (path == address::drag)
    {
        const auto y = numberAt (message, 1);
        if (! y.has_value() || ! std::isfinite (*y))
            return std::nullopt;
        request.kind = Request::Kind::drag;
        request.y = *y;
        return request;
    }
    if (path == address::press || path == address::wheel)
    {
        const auto control = stringAt (message, 1);
        const auto arg = intAt (message, 2);
        const auto third = numberAt (message, 3);
        const auto mods = textAt (message, 4);
        if (! control.has_value() || control->isEmpty() || ! arg.has_value() || ! third.has_value()
            || ! std::isfinite (*third) || ! mods.has_value())
            return std::nullopt;
        request.kind = path == address::press ? Request::Kind::press : Request::Kind::wheel;
        request.control = *control;
        request.arg = *arg;
        if (request.kind == Request::Kind::press)
            request.y = *third;
        else
            request.dir = *third > 0 ? 1 : -1;
        applyMods (request, *mods);
        return request;
    }
    return std::nullopt;
}

juce::OSCMessage makePress (const juce::String& token, const juce::String& control, int arg, float y, const juce::String& mods)
{
    juce::OSCMessage message { juce::OSCAddressPattern (address::press) };
    message.addString (token);
    message.addString (control);
    message.addInt32 (arg);
    message.addFloat32 (y);
    message.addString (orNone (mods));
    return message;
}

juce::OSCMessage makeWheel (const juce::String& token, const juce::String& control, int arg, int dir, const juce::String& mods)
{
    juce::OSCMessage message { juce::OSCAddressPattern (address::wheel) };
    message.addString (token);
    message.addString (control);
    message.addInt32 (arg);
    message.addInt32 (dir);
    message.addString (orNone (mods));
    return message;
}

juce::OSCMessage makeDevice (const juce::String& to, const juce::String& instance, const juce::String& name)
{
    auto message = addressed (address::device, to, instance);
    message.addString (deviceId);
    message.addInt32 (layoutVersion);
    message.addString (orNone (name));
    return message;
}

juce::OSCMessage makeLegends (const juce::String& to, const juce::String& instance)
{
    auto message = addressed (address::legends, to, instance);
    for (const auto& key : panel::shiftKeys())
    {
        message.addString (key.label);
        message.addString (kindName (key.kind));
    }
    return message;
}

juce::OSCMessage makeState (const juce::String& to, const juce::String& instance, const Fields& fields)
{
    auto message = addressed (address::state, to, instance);
    for (const auto& [key, value] : fields)
    {
        message.addString (key);
        message.addString (orNone (value));
    }
    return message;
}

juce::OSCMessage makeSteps (const juce::String& to, const juce::String& instance, int first, const juce::StringArray& cells)
{
    auto message = addressed (address::steps, to, instance);
    message.addInt32 (first);
    for (const auto& cell : cells)
        message.addString (cell);
    return message;
}

juce::String segmentsText (const juce::String& text)
{
    juce::StringArray cells;
    for (const auto& cell : panel::segmentCells (text))
        cells.add (cell.segments + (cell.dp ? "." : ""));
    return cells.joinIntoString ("|");
}

const char* modeName (panel::Mode mode)
{
    switch (mode)
    {
        case panel::Mode::shift: return "shift";
        case panel::Mode::last: return "last";
        case panel::Mode::transp: return "transp";
        case panel::Mode::bank: return "bank";
        case panel::Mode::ptn: return "ptn";
        case panel::Mode::keys: return "keys";
        case panel::Mode::none: break;
    }
    return "none";
}

const char* lampName (panel::Lamp lamp)
{
    switch (lamp)
    {
        case panel::Lamp::red: return "red";
        case panel::Lamp::blink: return "blink";
        case panel::Lamp::dim: return "dim";
        case panel::Lamp::off: break;
    }
    return "off";
}

const char* toneName (panel::Tone tone)
{
    switch (tone)
    {
        case panel::Tone::playing: return "playing";
        case panel::Tone::confirmed: return "confirmed";
        case panel::Tone::pending: return "pending";
        case panel::Tone::paused: return "paused";
        case panel::Tone::off: break;
    }
    return "off";
}

const char* levelName (panel::Level level)
{
    switch (level)
    {
        case panel::Level::confirmed: return "confirmed";
        case panel::Level::conflict: return "conflict";
        case panel::Level::silent: return "silent";
        case panel::Level::none: break;
    }
    return "none";
}
} // namespace db01::bridge::seq
