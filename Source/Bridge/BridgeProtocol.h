#pragma once

#include <juce_osc/juce_osc.h>
#include <optional>

/** Avocado Bridge, protocol v1 (the SYNTRX II Companion's, same ports and liveness): OSC over UDP on 127.0.0.1
    between a plug-in instance (the authority for its own state) and peers such as AVO ROUTE. Every message to a peer
    names the peer's token first, so peers that share a port can tell their traffic apart. docs/AVOCADO_BRIDGE.md. */
namespace db01::bridge
{
inline constexpr int protocolVersion = 1;

/** Plug-in instances bind the first free port of this range; peers probe all of them. */
inline constexpr int firstInstancePort = 47400;
inline constexpr int instancePortCount = 32;

/** A peer that stops sending /avo/discover is dropped after this long. */
inline constexpr double leaseMs = 4000.0;

/** OSC strings can't be empty in Max (they arrive as nothing), so empty text goes out as this. */
inline constexpr auto none = "-";

namespace address
{
// peer → plug-in
inline constexpr auto discover = "/avo/discover";   // token port
inline constexpr auto leave = "/avo/leave";         // token
// plug-in → peer (destination token, instance id, ...)
inline constexpr auto hello = "/avo/hello";         // name format version track midiOut port
inline constexpr auto bye = "/avo/bye";
} // namespace address

/** A parsed v1 peer → plug-in message. */
struct Request
{
    enum class Kind
    {
        discover,
        leave
    };

    Kind kind = Kind::discover;
    juce::String token;
    int port = 0;
};

/** Decodes a v1 message. @returns nullopt when the address or arguments don't match. */
std::optional<Request> parseRequest (const juce::OSCMessage& message);

/** @param port the instance's listening port: replies come from another socket. */
juce::OSCMessage makeHello (const juce::String& to, const juce::String& instance, const juce::String& name,
                            const juce::String& format, const juce::String& track, const juce::String& midiOut, int port);
juce::OSCMessage makeBye (const juce::String& to, const juce::String& instance);

/** Peers currently subscribed, each with the port it listens on and its lease. */
class Subscribers
{
public:
    struct Entry
    {
        juce::String token;
        int port = 0;
        double expiresMs = 0.0;
    };

    /** Adds or renews a peer. @returns true when it was not subscribed before. */
    bool renew (const juce::String& token, int port, double nowMs);
    void remove (const juce::String& token);
    /** Drops lapsed leases. @returns the tokens dropped. */
    juce::StringArray expire (double nowMs);

    const std::vector<Entry>& entries() const noexcept { return list; }
    const Entry* find (const juce::String& token) const;

private:
    std::vector<Entry> list;
};
} // namespace db01::bridge
