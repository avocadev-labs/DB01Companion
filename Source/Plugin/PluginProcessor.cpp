#include "Plugin/PluginProcessor.h"
#include "Bridge/SeqSession.h"
#include "Gui/PluginEditor.h"
#include "Plugin/Parameters.h"
#include "Routing/IdentityAssignment.h"

namespace db01
{
namespace
{
    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
} // namespace

PluginProcessor::PluginProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DB01Companion", params::createLayout (wrapperType == wrapperType_Standalone))
{
    editor.onChange = [this] { publishTables(); };
    publishTables();
    armAtMs = nowMs() + config::armMs;
    direct.remember (directPortName);
    direct.openByName (directPortName);
    refreshRouting();
    // AVO ROUTE's embedded panel presses this processor through the bridge; without a free port it simply can't.
    seqSession = std::make_unique<bridge::SeqSession> (*this, getWrapperTypeDescription (wrapperType));
    if (! seqSession->start())
        seqSession.reset();
}

PluginProcessor::~PluginProcessor() = default;

// ---------------------------------------------------------------------------- parameters

int PluginProcessor::paramInt (const char* id) const
{
    return (int) std::lround (apvts.getRawParameterValue (id)->load());
}

bool PluginProcessor::paramBool (const char* id) const { return apvts.getRawParameterValue (id)->load() > 0.5f; }

float PluginProcessor::paramFloat (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

void PluginProcessor::setParam (const char* id, float plainValue)
{
    auto* p = apvts.getParameter (id);
    const auto normalised = p->convertTo0to1 (plainValue);
    if (std::abs (normalised - p->getValue()) < 1.0e-7f)
        return;
    p->beginChangeGesture();
    p->setValueNotifyingHost (normalised);
    p->endChangeGesture();
}

// ---------------------------------------------------------------------------- panel actions

void PluginProcessor::publishTables()
{
    const auto tables = editor.tables();
    const juce::SpinLock::ScopedLockType lock (tableLock);
    sharedTables = tables;
}

void PluginProcessor::send (const midibytes::Bytes& bytes)
{
    // split into short messages by status byte
    size_t i = 0;
    while (i < bytes.size())
    {
        const auto status = bytes[i];
        const int length = status >= 0xF8 ? 1 : (status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0 ? 2 : 3;
        const auto scope = panelFifo.write (1);
        if (scope.blockSize1 + scope.blockSize2 == 0)
            return;
        auto& slot = panelSlots[(size_t) (scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)];
        slot.size = (juce::uint8) juce::jmin (length, (int) (bytes.size() - i));
        std::copy_n (bytes.begin() + (long) i, slot.size, slot.bytes);
        i += (size_t) length;
    }
}

panel::Sending PluginProcessor::sending() const
{
    return panel::sending (controlMode(), paramBool (params::seq), paramBool (params::clock));
}

void PluginProcessor::holdNote (int note)
{
    const int n = juce::jlimit (0, 127, note + paramInt (params::transpose));
    if (n == heldNote)
        return;
    releaseHeldNote();
    if (! sending().notes) // INTERNAL / CLOCK: the unit plays its own notes, we add none
        return;
    send (midibytes::noteOn (paramInt (params::channel), n));
    heldNote = n;
}

void PluginProcessor::releaseHeldNote()
{
    if (heldNote < 0)
        return;
    send (midibytes::noteOff (paramInt (params::channel), heldNote));
    heldNote = -1;
}

void PluginProcessor::keyboardNote (int note, bool on)
{
    if (note < 0 || note > 127)
        return;
    if (on && ! keyboardNotes.contains (note) && sending().notes)
    {
        keyboardNotes.add (note);
        send (midibytes::noteOn (paramInt (params::channel), note));
    }
    else if (! on && keyboardNotes.contains (note))
    {
        keyboardNotes.removeFirstMatchingValue (note);
        send (midibytes::noteOff (paramInt (params::channel), note));
    }
}

void PluginProcessor::releaseKeyboard()
{
    for (const auto note : keyboardNotes)
        send (midibytes::noteOff (paramInt (params::channel), note));
    keyboardNotes.clear();
}

void PluginProcessor::pressPlay() { transportCommand = play; }
void PluginProcessor::pressStop() { transportCommand = stop; }
void PluginProcessor::pressContinue() { transportCommand = cont; }

void PluginProcessor::resync()
{
    send (midibytes::patternSelect (paramInt (params::channel), paramInt (params::bank), paramInt (params::pattern)));
    realignRequest = true;
}

PluginProcessor::PlayState PluginProcessor::playState() const
{
    PlayState s;
    s.running = stRunning;
    s.hostPlaying = stHostPlaying;
    s.hostTempo = stHostTempo;
    s.songTime = stSongTime;
    s.songTimeMs = stSongTimeMs;
    s.bpm = stBpm;
    s.numerator = stNumerator;
    s.denominator = stDenominator;
    s.position = stPosition;
    s.companionTransport = stCompanion;
    s.sent = sentCount;
    s.armed = nowMs() >= armAtMs.load();
    return s;
}

// ---------------------------------------------------------------------------- routing

void PluginProcessor::setOutput (Output mode, const juce::String& portName)
{
    directPortName = portName;
    direct.remember (portName);
    if (mode == Output::direct)
        direct.openByName (portName);
    else
        direct.open ({});
    directOut = mode == Output::direct;
}

void PluginProcessor::setReturnInput (const juce::String& name)
{
    returnChosenByUser = name.isNotEmpty();
    returnName = name;
    returns.open (name);
}

void PluginProcessor::refreshRouting()
{
    if (! returnChosenByUser)
        returnName = identity::db01Interface();
    returns.open (returnName);
    if (directOut && ! direct.getStatus().isOpen)
        direct.openByName (directPortName);
}

// ---------------------------------------------------------------------------- audio

void PluginProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    outBuffer.ensureSize (8192);
}

bool PluginProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void PluginProcessor::addBytes (juce::MidiBuffer& out, const midibytes::Bytes& bytes, int offset)
{
    size_t i = 0;
    while (i < bytes.size())
    {
        const auto status = bytes[i];
        const int length = (status & 0xF0) == 0xC0 || (status & 0xF0) == 0xD0 ? 2 : 3;
        out.addEvent (bytes.data() + i, juce::jmin (length, (int) (bytes.size() - i)), offset);
        i += (size_t) length;
    }
}

void PluginProcessor::drainPanelQueue (juce::MidiBuffer& out, bool armed)
{
    const auto ready = panelFifo.getNumReady();
    if (ready == 0)
        return;
    const auto scope = panelFifo.read (ready);
    const auto take = [&] (int start, int count) {
        for (int i = start; i < start + count; ++i)
            if (armed)
                out.addEvent (panelSlots[(size_t) i].bytes, panelSlots[(size_t) i].size, 0);
    };
    take (scope.startIndex1, scope.blockSize1);
    take (scope.startIndex2, scope.blockSize2);
}

void PluginProcessor::sendPendingPattern (juce::MidiBuffer& out, const BlockTime& time, bool armed, int channel)
{
    if (patternRequest.exchange (false))
        patternPending = true;
    if (patternPending && armed)
    {
        const int at = paramBool (params::pcBar) && time.running ? StepPlayer::patternSendOffset (time) : 0;
        if (at >= 0)
        {
            addBytes (out, midibytes::patternSelect (channel, paramInt (params::bank), paramInt (params::pattern)), at);
            patternPending = false;
        }
    }
    patternQueued = patternPending;
}

void PluginProcessor::sendParameterChanges (juce::MidiBuffer& out, bool armed, int channel)
{
    const double mod = paramFloat (params::mod);
    const int bend = paramInt (params::bend);
    const int bank = paramInt (params::bank);
    const int ptn = paramInt (params::pattern);
    if (armed && lastMod >= 0.0 && std::abs (mod - lastMod) > 1.0e-4)
        addBytes (out, midibytes::modWheel (channel, mod), 0);
    if (armed && bend != lastBend)
        addBytes (out, midibytes::pitchBend (channel, bend), 0);
    if (armed && lastBank >= 0 && (bank != lastBank || ptn != lastPattern) && paramBool (params::autoPc))
        patternPending = true;
    lastMod = mod;
    lastBend = bend;
    lastBank = bank;
    lastPattern = ptn;
}

BlockTime PluginProcessor::blockTime (int numSamples)
{
    bool hostPlaying = false, hostTempo = false;
    double hostPpq = 0.0, bpm = paramFloat (params::tempo);
    int num = 4, den = 4;
    bool hasHostPosition = false;
    if (auto* head = getPlayHead(); head != nullptr && wrapperType != wrapperType_Standalone)
        if (const auto position = head->getPosition())
        {
            hostPlaying = position->getIsPlaying();
            if (const auto b = position->getBpm())
            {
                bpm = *b;
                hostTempo = true;
            }
            if (const auto ppq = position->getPpqPosition())
            {
                hostPpq = *ppq;
                hasHostPosition = true;
            }
            if (const auto sig = position->getTimeSignature())
            {
                num = sig->numerator;
                den = sig->denominator;
            }
        }

    // The companion's own transport: PLAY pauses / resumes in place, CONT resumes, STOP halts and rewinds to the
    // top. The DB-01 firmware rewinds its sequencer on MIDI Start only (Stop halts in place, Continue resumes), so
    // a playhead at 0 makes the StepPlayer send Start instead of Continue on the next PLAY: both restart from step 1.
    const auto command = transportCommand.exchange (none);
    const auto mode = controlMode();
    if (mode != lastMode)
    {
        if (mode == panel::ControlMode::internal)
            internalRunning = false;
        lastMode = mode;
    }
    if (hostPlaying)
        internalRunning = false;
    else if (command == play)
    {
        if (! internalRunning && internalPpq < 1.0e-9)
            internalPpq = 0.0;
        internalRunning = ! internalRunning;
    }
    else if (command == stop)
    {
        internalRunning = false;
        internalPpq = 0.0;
    }
    else if (command == cont)
        internalRunning = true;

    // The DB-01's own transport keys drive the companion too. One that matches what the companion is already doing is
    // ignored, so an echo of our own Start/Stop can't bounce back; Stop pauses, never rewinds.
    const auto unit = returns.lastTransport();
    if (unit.seq != handledReturnTransport && ! hostPlaying)
    {
        if (unit.kind == ReturnMonitor::Transport::stop)
            internalRunning = false;
        else if (! internalRunning)
        {
            if (unit.kind == ReturnMonitor::Transport::start)
                internalPpq = 0.0;
            internalRunning = true;
        }
    }
    handledReturnTransport = unit.seq;

    BlockTime time;
    time.bpm = juce::jlimit (20.0, 999.0, bpm);
    time.sampleRate = sampleRate;
    time.numSamples = numSamples;
    const bool companion = ! hostPlaying && (internalRunning || internalPpq > 0.0 || ! hasHostPosition);
    if (hostPlaying)
    {
        time.running = true;
        time.ppqStart = hostPpq;
    }
    else if (internalRunning)
    {
        time.running = true;
        time.ppqStart = internalPpq;
        internalPpq += numSamples / sampleRate * time.bpm / 60.0;
    }

    stRunning = time.running;
    stHostPlaying = hostPlaying;
    stHostTempo = hostTempo;
    stCompanion = companion;
    stSongTime = hostPlaying || ! companion ? hostPpq : internalPpq;
    stSongTimeMs = nowMs();
    stBpm = time.bpm;
    stNumerator = num;
    stDenominator = den;
    return time;
}

void PluginProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    outBuffer.clear();

    const bool armed = nowMs() >= armAtMs.load();
    const bool ranBefore = stRunning.load();
    const int channel = paramInt (params::channel);
    if (channel != lastChannel)
    {
        player.releaseAll (lastChannel, outBuffer, 0);
        lastChannel = channel;
    }

    // Host MIDI on this track goes on to the DB-01 (clips, a keyboard), as the Max device's track did.
    for (const auto metadata : midi)
        if (metadata.numBytes <= 3)
            outBuffer.addEvent (metadata.data, metadata.numBytes, metadata.samplePosition);

    drainPanelQueue (outBuffer, armed);
    sendParameterChanges (outBuffer, armed, channel);

    const auto time = blockTime (buffer.getNumSamples());
    sendPendingPattern (outBuffer, time, armed, channel);
    if (realignRequest.exchange (false))
        realignArmed = true;
    if (realignArmed && armed)
    {
        player.requestRealign();
        realignArmed = false;
    }

    if (const juce::SpinLock::ScopedTryLockType lock (tableLock); lock.isLocked())
        audioTable = sharedTables[(size_t) juce::jlimit (0, config::slots - 1, paramInt (params::slot) - 1)];

    // CONTROL MODE gates what goes out. A change never strands a note; losing the clock while running stops the
    // unit cleanly, gaining it while running realigns it at the next bar (Stop + Start).
    const auto out = sending();
    if (out.notes != lastSending.notes || out.clock != lastSending.clock)
    {
        player.releaseAll (channel, outBuffer, 0);
        if (lastSending.clock && ! out.clock && (time.running || ranBefore))
            addBytes (outBuffer, { 0xFC }, 0);
        if (! lastSending.clock && out.clock && ranBefore)
            player.requestRealign();
        lastSending = out;
    }
    player.render (time, audioTable, paramInt (params::transpose), channel, out.clock, out.notes, outBuffer);
    stPosition = player.currentStep();

    if (! outBuffer.isEmpty())
    {
        sentCount.fetch_add ((juce::uint64) outBuffer.getNumEvents());
        log.logOut (outBuffer, nowMs());
    }
    midi.clear();
    if (directOut.load())
        direct.push (outBuffer, sampleRate);
    else
        midi.swapWith (outBuffer);
}

juce::AudioProcessorEditor* PluginProcessor::createEditor() { return new PluginEditor (*this); }

void PluginProcessor::setUiMode (UiMode newMode)
{
    if (newMode == ui)
        return;
    ui = newMode;
    uiModeChanged.sendChangeMessage();
}

// ---------------------------------------------------------------------------- state

void PluginProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("patterns", editor.encode(), nullptr);
    state.setProperty ("output", directOut.load() ? "direct" : "host", nullptr);
    state.setProperty ("port", directPortName, nullptr);
    state.setProperty ("return", returnChosenByUser ? returnName : juce::String(), nullptr);
    state.setProperty ("ui", uiModeName (ui), nullptr);
    if (const auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void PluginProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;
    const auto state = juce::ValueTree::fromXml (*xml);
    // Restored parameters must not transmit: re-arm, and take their values as already sent.
    armAtMs = nowMs() + config::armMs;
    apvts.replaceState (state);
    editor.restore (state.getProperty ("patterns").toString());
    const juce::String port = state.getProperty ("port", config::portName);
    setOutput (state.getProperty ("output").toString() == "host" ? Output::host : Output::direct,
               port.isNotEmpty() ? port : juce::String (config::portName));
    setReturnInput (state.getProperty ("return").toString());
    refreshRouting();
    setUiMode (uiModeFromName (state.getProperty ("ui", uiModeName (ui)).toString()));
}
} // namespace db01

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new db01::PluginProcessor(); }
