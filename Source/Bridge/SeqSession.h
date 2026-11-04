#pragma once

#include "Bridge/SeqProtocol.h"
#include "Engine/PanelControl.h"
#include <map>

namespace db01::bridge
{
/** This instance's end of the Avocado Bridge, with the sequencer extension.

    Binds the first free port of 47400-47431 on 127.0.0.1 and answers /avo/discover with /avo/hello, like the SYNTRX
    II Companion. A subscribed peer that sends /avo/seq/subscribe gets a remote panel: its own PanelControl (SHIFT
    layer, held key, drag), pressing the same processor as the face. So the pattern, the selection and every
    parameter have one owner, every edit goes through PatternEditor, and only the processor sends MIDI.

    Packets wait in an inbox that the message thread drains (AsyncUpdater). A 25 Hz timer sends each remote panel
    what changed since it was last told, and drops peers whose lease lapsed (releasing a key they held). */
class SeqSession final : private juce::OSCReceiver::Listener<juce::OSCReceiver::RealtimeCallback>,
                         private juce::AsyncUpdater,
                         private juce::Timer
{
public:
    /** @param format "VST3", "AU", "Standalone": shown to peers, which prefer the standalone app. */
    SeqSession (PluginProcessor& processor, juce::String format);
    ~SeqSession() override;

    /** Binds the port. Message thread. @returns false when every port is taken. */
    bool start();

    int getPort() const noexcept { return port; }
    const juce::String& getInstanceId() const noexcept { return instanceId; }
    int getRemoteCount() const noexcept { return (int) remotes.size(); }

    /** Replaces UDP for tests: every outgoing message goes here with its destination port. */
    std::function<void (int, const juce::OSCMessage&)> sendHook;

    /** Handles one message as if it had arrived; tests call it, as a headless binary has no message loop. */
    void handle (const juce::OSCMessage& message);
    /** One timer step: drops lapsed peers and sends what changed. */
    void tick();

private:
    struct Remote
    {
        std::unique_ptr<PanelControl> control;
        juce::String lastState, lastSteps;
    };

    void oscMessageReceived (const juce::OSCMessage& message) override;
    void handleAsyncUpdate() override;
    void timerCallback() override;

    void handleSeq (const seq::Request& request);
    void openRemote (const Subscribers::Entry& entry);
    void flush (const Subscribers::Entry& entry, Remote& remote, double now);
    seq::Fields stateFields (const PanelControl& control, double now) const;
    juce::StringArray stepCells (const PanelControl& control) const;
    void sendHello (const Subscribers::Entry& entry);
    void send (const Subscribers::Entry& entry, const juce::OSCMessage& message);
    void drop (const juce::String& token);

    PluginProcessor& proc;
    const juce::String format;
    const juce::String instanceId;
    int port = 0;

    std::unique_ptr<juce::DatagramSocket> socket;
    juce::OSCReceiver receiver;
    juce::OSCSender sender;
    juce::CriticalSection inboxLock;
    juce::Array<juce::OSCMessage> inbox; ///< filled on the receiver thread
    Subscribers subscribers;
    std::map<juce::String, Remote> remotes; ///< token → remote panel
    panel::LinkFacts linkFacts;
    int scanCountdown = 0;

    static constexpr int flushHz = 25;
    static constexpr int scanEveryTicks = 50; // 2 s, like the face

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SeqSession)
};
} // namespace db01::bridge
