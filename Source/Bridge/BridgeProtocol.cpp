#include "Bridge/BridgeProtocol.h"
#include "Bridge/OscArgs.h"

namespace db01::bridge
{
using osc::addressed;
using osc::numberAt;
using osc::orNone;
using osc::stringAt;

std::optional<Request> parseRequest (const juce::OSCMessage& message)
{
    const auto path = message.getAddressPattern().toString();
    const auto token = stringAt (message, 0);
    if (! token.has_value() || token->isEmpty())
        return std::nullopt;

    Request request;
    request.token = *token;
    if (path == address::discover)
    {
        const auto port = numberAt (message, 1);
        if (! port.has_value() || *port < 1.0f || *port > 65535.0f)
            return std::nullopt;
        request.kind = Request::Kind::discover;
        request.port = juce::roundToInt (*port);
        return request;
    }
    if (path == address::leave)
    {
        request.kind = Request::Kind::leave;
        return request;
    }
    return std::nullopt;
}

juce::OSCMessage makeHello (const juce::String& to, const juce::String& instance, const juce::String& name,
                            const juce::String& format, const juce::String& track, const juce::String& midiOut, int port)
{
    auto message = addressed (address::hello, to, instance);
    message.addString (orNone (name));
    message.addString (orNone (format));
    message.addInt32 (protocolVersion);
    message.addString (orNone (track));
    message.addString (orNone (midiOut));
    message.addInt32 (port);
    return message;
}

juce::OSCMessage makeBye (const juce::String& to, const juce::String& instance)
{
    return addressed (address::bye, to, instance);
}

bool Subscribers::renew (const juce::String& token, int port, double nowMs)
{
    for (auto& entry : list)
        if (entry.token == token)
        {
            entry.port = port;
            entry.expiresMs = nowMs + leaseMs;
            return false;
        }
    list.push_back ({ token, port, nowMs + leaseMs });
    return true;
}

void Subscribers::remove (const juce::String& token)
{
    std::erase_if (list, [&] (const Entry& entry) { return entry.token == token; });
}

juce::StringArray Subscribers::expire (double nowMs)
{
    juce::StringArray dropped;
    for (const auto& entry : list)
        if (entry.expiresMs <= nowMs)
            dropped.add (entry.token);
    std::erase_if (list, [nowMs] (const Entry& entry) { return entry.expiresMs <= nowMs; });
    return dropped;
}

const Subscribers::Entry* Subscribers::find (const juce::String& token) const
{
    for (const auto& entry : list)
        if (entry.token == token)
            return &entry;
    return nullptr;
}
} // namespace db01::bridge
