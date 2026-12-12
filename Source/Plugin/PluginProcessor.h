#pragma once

#include "Core/AppSettings.h"
#include "Core/MidiBytes.h"
#include "Core/PanelModel.h"
#include "Engine/PatternEditor.h"
#include "Plugin/NoteLinkTimer.h"
#include "Engine/StepPlayer.h"
#include "Routing/DirectMidiOutput.h"
#include "Routing/ReturnMonitor.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace db01
{
namespace bridge
{
    class SeqSession;
}

/** The DB-01 Companion: a 64-step, 8-slot sequencer that plays the DB-01 over MIDI, plus its pattern select, mod
    wheel, bend and transport. Notes are timed on the audio thread against the host's playhead, or against the
    companion's own transport while the host is stopped (and in the standalone app). Silent stereo output. */
class PluginProcessor : public juce::AudioProcessor
{
public:
    /** Where the companion's MIDI goes. */
    enum class Output { direct, host };

    /** What the panel shows about playback, read on the message thread. */
    struct PlayState
    {
        bool running = false;
        bool hostPlaying = false;
        bool hostTempo = false;      ///< the host reports a tempo (the companion's own is then unused)
        double songTime = 0.0;       ///< quarter notes, of whichever transport the panel shows
        double songTimeMs = 0.0;     ///< when songTime was sampled (Time::getMillisecondCounterHiRes)
        double bpm = 120.0;
        int numerator = 4, denominator = 4;
        int position = -1;           ///< sounding step inside the pattern, -1 while stopped
        bool companionTransport = false;
        juce::uint64 sent = 0;       ///< messages sent so far (the MIDI IN lamp)
        bool armed = false;
    };

    PluginProcessor();
    ~PluginProcessor() override;

    // ------------------------------------------------------------------ AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ------------------------------------------------------------------ panel API (message thread)
    juce::AudioProcessorValueTreeState& parameters() noexcept { return apvts; }
    int paramInt (const char* id) const;
    bool paramBool (const char* id) const;
    float paramFloat (const char* id) const;
    /** Sets a host parameter as a gesture (the host records it). */
    void setParam (const char* id, float plainValue);

    PatternEditor& patterns() noexcept { return editor; }
    int currentSlot() const { return paramInt ("slot") - 1; }

    /** Queues bytes for the DB-01; sent on the next audio block once armed. */
    void send (const midibytes::Bytes& bytes);

    /** A held step key sounds its note (transposed like playback) until released; one note at a time. */
    void holdNote (int note);
    void releaseHeldNote();
    /** Keyboard mode notes, on until released. */
    void keyboardNote (int note, bool on);
    void releaseKeyboard();

    /** Transport keys. They act on the companion's own transport while the host is stopped. */
    void pressPlay();
    void pressStop();
    void pressContinue();
    /** RESYNC: resend the DB-01 pattern, restart the unit on the next bar (now, while stopped). */
    void resync();
    bool resyncPending() const noexcept { return realignRequest.load() || realignArmed.load(); }
    /** SEND: Bank Select + Program Change for the chosen bank/pattern, now or (PC at Bar, while running) one 16th
        before the next bar. Every request before it goes out collapses into one send. */
    void requestPatternSend() noexcept { patternRequest = true; }
    bool patternSendQueued() const noexcept { return patternQueued.load(); }

    /** Everything sent to and heard from the DB-01, for the MON window. */
    MidiLog& midiLog() noexcept { return log; }

    PlayState playState() const;

    /** CONTROL MODE (params::ctl) and what it lets the engine send. */
    panel::ControlMode controlMode() const { return (panel::ControlMode) juce::jlimit (0, 2, paramInt ("ctl")); }
    panel::Sending sending() const;

    Output output() const noexcept { return directOut.load() ? Output::direct : Output::host; }
    /** @param portName CoreMIDI destination name for Output::direct ("DB-01" = Identity's port) */
    void setOutput (Output mode, const juce::String& portName);
    juce::String outputPortName() const { return directPortName; }
    DirectMidiOutput::Status directStatus() const { return direct.getStatus(); }

    ReturnMonitor& returnPath() noexcept { return returns; }
    const ReturnMonitor& returnPath() const noexcept { return returns; }
    /** The input the return path listens on: Identity's interface for the DB-01, or the user's choice. */
    juce::String returnInputName() const { return returnName; }
    void setReturnInput (const juce::String& name);
    /** Re-reads Identity and reopens ports that came back. Called by the panel's slow poll. */
    void refreshRouting();

    /** The Avocado Bridge sequencer link (AVO ROUTE's embedded panel); null when every bridge port is taken. */
    const bridge::SeqSession* seqBridge() const noexcept { return seqSession.get(); }

    /** Which presentation the editor shows: a view choice saved with the instance, never touching the engine.
        A new instance starts from the Mac-wide AppSettings; the editor remembers the user's choice there. */
    UiMode uiMode() const noexcept { return ui; }
    void setUiMode (UiMode newMode);
    /** Fires (asynchronously) when the mode changed, from setUiMode or a state restore. */
    juce::ChangeBroadcaster uiModeChanged;

private:
    struct ShortMessage
    {
        juce::uint8 bytes[3] {};
        juce::uint8 size = 0;
    };

    void publishTables();
    void drainPanelQueue (juce::MidiBuffer& out, bool armed);
    void sendParameterChanges (juce::MidiBuffer& out, bool armed, int channel);
    void sendPendingPattern (juce::MidiBuffer& out, const BlockTime& time, bool armed, int channel);
    BlockTime blockTime (int numSamples);
    static void addBytes (juce::MidiBuffer& out, const midibytes::Bytes& bytes, int offset);

    juce::AudioProcessorValueTreeState apvts;
    PatternEditor editor;
    StepPlayer player;
    DirectMidiOutput direct;
    MidiLog log;
    ReturnMonitor returns { &log };
    NoteLinkTimer noteLink { *this };

    juce::SpinLock tableLock;
    std::array<EventTable, config::slots> sharedTables {};
    EventTable audioTable;

    juce::AbstractFifo panelFifo { 512 };
    std::array<ShortMessage, 512> panelSlots {};

    juce::MidiBuffer outBuffer;
    double sampleRate = 44100.0;

    // transport
    enum Command { none = 0, play, stop, cont };
    std::atomic<int> transportCommand { none };
    std::atomic<bool> realignRequest { false }, realignArmed { false };
    bool internalRunning = false;
    panel::ControlMode lastMode = panel::ControlMode::external;
    juce::uint32 handledReturnTransport = 0;
    std::atomic<bool> patternRequest { false }, patternQueued { false };
    bool patternPending = false;
    double internalPpq = 0.0;

    // published for the panel
    std::atomic<bool> stRunning { false }, stHostPlaying { false }, stHostTempo { false }, stCompanion { true };
    std::atomic<double> stSongTime { 0.0 }, stSongTimeMs { 0.0 }, stBpm { 120.0 };
    std::atomic<int> stNumerator { 4 }, stDenominator { 4 }, stPosition { -1 };
    std::atomic<juce::uint64> sentCount { 0 };

    // arming: nothing from the panel or parameters is sent until this time (loading must not transmit)
    std::atomic<double> armAtMs { 0.0 };
    double lastMod = -1.0;
    int lastBend = 0, lastBank = -1, lastPattern = -1, lastChannel = 1;

    UiMode ui = AppSettings::load (AppSettings::defaultFile()).uiMode;

    std::atomic<bool> directOut { true };
    juce::String directPortName { config::portName };
    juce::String returnName;
    bool returnChosenByUser = false;
    panel::Sending lastSending;
    int heldNote = -1;
    juce::Array<int> keyboardNotes;

    // last: remote panels press through the processor, so they go first
    std::unique_ptr<bridge::SeqSession> seqSession;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginProcessor)
};
} // namespace db01
