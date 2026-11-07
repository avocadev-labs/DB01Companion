#include "Bridge/SeqSession.h"
#include "Plugin/Parameters.h"

namespace db01::bridge
{
namespace
{
    constexpr auto loopback = "127.0.0.1";
    constexpr auto displayName = "DB-01 Companion";

    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }

    juce::String flag (bool on) { return on ? "1" : "0"; }

    juce::String key (const seq::Fields& fields)
    {
        juce::String out;
        for (const auto& [k, v] : fields)
            out << k << '=' << v << '\n';
        return out;
    }

    PanelControl::Mods mods (const seq::Request& r) { return { r.shift, r.alt, r.command }; }
} // namespace

SeqSession::SeqSession (PluginProcessor& processor, juce::String formatIn)
    : proc (processor), format (std::move (formatIn)), instanceId (juce::Uuid().toString().substring (0, 8))
{
}

SeqSession::~SeqSession()
{
    receiver.removeListener (this);
    receiver.disconnect(); // stops the receive thread before anything it touches goes
    cancelPendingUpdate();
    stopTimer();
    for (const auto& entry : subscribers.entries())
        send (entry, makeBye (entry.token, instanceId));
    remotes.clear();
}

bool SeqSession::start()
{
    if (socket != nullptr)
        return true;
    if (! sender.connect (loopback, firstInstancePort)) // only creates the sending socket
        return false;
    for (int candidate = firstInstancePort; candidate < firstInstancePort + instancePortCount; ++candidate)
    {
        auto bound = std::make_unique<juce::DatagramSocket> (false);
        if (! bound->bindToPort (candidate, loopback))
            continue;
        socket = std::move (bound);
        port = candidate;
        receiver.addListener (this);
        return receiver.connectToSocket (*socket);
    }
    return false;
}

void SeqSession::oscMessageReceived (const juce::OSCMessage& message)
{
    {
        const juce::ScopedLock lock (inboxLock);
        inbox.add (message);
    }
    triggerAsyncUpdate();
}

void SeqSession::handleAsyncUpdate()
{
    juce::Array<juce::OSCMessage> batch;
    {
        const juce::ScopedLock lock (inboxLock);
        batch.swapWith (inbox);
    }
    for (const auto& message : batch)
        handle (message);
}

void SeqSession::handle (const juce::OSCMessage& message)
{
    if (seq::isSeqAddress (message))
    {
        if (const auto request = seq::parseRequest (message))
            handleSeq (*request);
        return;
    }
    const auto request = parseRequest (message);
    if (! request.has_value())
        return;
    if (request->kind == Request::Kind::leave)
    {
        drop (request->token);
        return;
    }
    subscribers.renew (request->token, request->port, nowMs());
    sendHello (*subscribers.find (request->token));
    if (! isTimerRunning())
        startTimerHz (flushHz);
}

void SeqSession::handleSeq (const seq::Request& request)
{
    const auto* entry = subscribers.find (request.token);
    if (entry == nullptr)
        return; // a peer must discover first: that is its lease
    using K = seq::Request::Kind;
    if (request.kind == K::subscribe)
    {
        openRemote (*entry);
        return;
    }
    if (request.kind == K::unsubscribe)
    {
        remotes.erase (request.token);
        return;
    }
    const auto it = remotes.find (request.token);
    if (it == remotes.end())
        return;
    auto& control = *it->second.control;
    switch (request.kind)
    {
        case K::press: control.down (request.control, request.arg, request.y, mods (request)); break;
        case K::drag: control.drag (request.y); break;
        case K::release: control.up(); break;
        case K::wheel: control.wheel (request.control, request.arg, request.dir, mods (request)); break;
        case K::subscribe:
        case K::unsubscribe: break;
    }
    flush (*entry, it->second, nowMs()); // answer a press at once, not on the next tick
}

void SeqSession::openRemote (const Subscribers::Entry& entry)
{
    // Peers repeat subscribe with every heartbeat, so one whose lease lapsed comes back by itself.
    if (remotes.count (entry.token) > 0)
        return;
    auto& remote = remotes[entry.token];
    remote.control = std::make_unique<PanelControl> (proc);
    if (remotes.size() == 1)
        linkFacts = PanelControl::scanLinkFacts (proc);
    send (entry, seq::makeDevice (entry.token, instanceId, displayName));
    send (entry, seq::makeLegends (entry.token, instanceId));
    flush (entry, remote, nowMs());
}

void SeqSession::timerCallback()
{
    tick();
    if (subscribers.entries().empty())
        stopTimer();
}

void SeqSession::tick()
{
    const double now = nowMs();
    for (const auto& token : subscribers.expire (now))
        remotes.erase (token);
    if (remotes.empty())
        return;
    if (--scanCountdown <= 0)
    {
        scanCountdown = scanEveryTicks;
        linkFacts = PanelControl::scanLinkFacts (proc);
    }
    for (auto& [token, remote] : remotes)
        if (const auto* entry = subscribers.find (token))
        {
            remote.control->watchParams();
            flush (*entry, remote, now);
        }
}

void SeqSession::flush (const Subscribers::Entry& entry, Remote& remote, double now)
{
    const auto fields = stateFields (*remote.control, now);
    if (auto k = key (fields); k != remote.lastState)
    {
        remote.lastState = k;
        send (entry, seq::makeState (entry.token, instanceId, fields));
    }
    const auto cells = stepCells (*remote.control);
    const int first = remote.control->viewPage() * panel::stepKeys;
    if (auto k = juce::String (first) + ":" + cells.joinIntoString (","); k != remote.lastSteps)
    {
        remote.lastSteps = k;
        send (entry, seq::makeSteps (entry.token, instanceId, first, cells));
    }
}

// Everything the face shows, worked out here so the peer only draws: one formatting, one set of rules.
seq::Fields SeqSession::stateFields (const PanelControl& c, double now) const
{
    const auto play = proc.playState();
    const auto tr = c.transport();
    const auto text = c.transportText (now);
    const auto lamps = panel::lamps (tr);
    const auto unit = panel::unitState (tr, now);
    const auto [display, kind] = c.display (now);
    const auto info = c.stepInfo();
    const auto& sel = c.pattern().steps[(size_t) proc.patterns().selected()];
    const auto link = PanelControl::link (proc, linkFacts, now);
    const auto row = PanelControl::portRow (proc);
    const int bank = proc.paramInt (params::bank), ptn = proc.paramInt (params::pattern);
    const auto ctl = proc.controlMode();
    const auto suggested = c.suggestion (now);
    const auto outAct = proc.midiLog().activity (MidiLog::Dir::out);
    const auto inAct = proc.midiLog().activity (MidiLog::Dir::in);
    const auto fresh = [now] (double at, double holdMs) { return flag (now - at < holdMs); };

    juce::StringArray lights;
    for (const auto v : c.keyLights())
        lights.add (juce::String (v, 2));
    const auto tone = text.state == panel::RunState::playing  ? panel::Tone::playing
                    : text.state == panel::RunState::paused   ? panel::Tone::paused
                                                              : panel::Tone::off;
    return {
        { "mode", seq::modeName (c.mode()) },
        { "display", seq::segmentsText (display) },
        { "kind", kind },
        { "caption", panel::displayCaption (kind) },
        { "lights", lights.joinIntoString (",") },
        { "page", juce::String (c.viewPage()) },
        { "pages", juce::String (c.pages()) },
        { "playingPage", juce::String (play.position >= 0 ? play.position / panel::stepKeys : -1) },
        { "selected", juce::String (c.selectedOnPage()) },
        { "position", juce::String (c.positionOnPage()) },
        { "length", juce::String (c.pattern().length) },
        { "slot", juce::String (proc.currentSlot() + 1) },
        { "running", flag (play.running) },
        { "word", text.word },
        { "tone", seq::toneName (tone) },
        { "source", text.source },
        { "confirm", text.confirmation.text },
        { "confirmLevel", seq::levelName (text.confirmation.level) },
        { "lampPlay", seq::lampName (lamps.play) },
        { "lampStop", seq::lampName (lamps.stop) },
        { "bpm", juce::String (play.bpm, 2) },
        { "hostTempo", flag (play.hostTempo) },
        { "barBeat", panel::barBeat (play.songTime, play.numerator, play.denominator) },
        { "unitWord", unit.word },
        { "unitTone", seq::toneName (unit.tone) },
        { "unitHollow", flag (unit.hollow) },
        { "unitCaption", unit.caption },
        { "clock", flag (proc.paramBool (params::clock)) },
        { "seq", flag (proc.paramBool (params::seq)) },
        { "link", flag (proc.paramBool (params::link)) },
        { "follow", flag (proc.paramBool (params::follow)) },
        { "autopc", flag (proc.paramBool (params::autoPc)) },
        { "pcbar", flag (proc.paramBool (params::pcBar)) },
        { "pcqueued", flag (proc.patternSendQueued()) },
        { "resync", flag (proc.resyncPending()) },
        { "bank", juce::String (bank) },
        { "pattern", juce::String (ptn) },
        { "patternDisplay", seq::segmentsText (panel::patternDisplay (bank, ptn)) },
        { "gate", juce::String (sel.gate) },
        { "gateText", sel.gate >= config::tieGate ? juce::String ("TIE") : juce::String (sel.gate) + "%" },
        { "note", juce::String (sel.note) },
        { "noteText", panel::noteName (sel.note) },
        { "stepLine", info.step },
        { "slotLine", info.slot },
        { "warning", c.warningText (now) },
        { "link", flag (link.connected) },
        { "linkReason", link.reason },
        { "port", row.text },
        { "portOk", flag (row.ok) },
        { "channel", juce::String (proc.paramInt (params::channel)) },
        { "ctl", panel::controlModeName (ctl) },
        { "ctlArrow", panel::controlModeArrow (ctl) },
        { "ctlLine", panel::controlModeLine (ctl) },
        { "smart", flag (proc.paramBool (params::smart)) },
        { "suggest", suggested ? panel::controlModeName (*suggested) : juce::String() },
        { "suggestWhy", suggested ? panel::smartReason (*suggested) : juce::String() },
        { "outNote", fresh (outAct.noteAt, 600) },
        { "outClock", fresh (outAct.clockAt, 250) },
        { "outRun", fresh (outAct.transportAt, 900) },
        { "inNote", fresh (inAct.noteAt, 600) },
        { "inClock", fresh (inAct.clockAt, 250) },
        { "inRun", fresh (inAct.transportAt, 900) },
        { "sent", outAct.last },
        { "heard", inAct.last },
    };
}

juce::StringArray SeqSession::stepCells (const PanelControl& control) const
{
    juce::StringArray cells;
    for (int k = 0; k < panel::stepKeys; ++k)
    {
        const auto cell = control.cell (k);
        cells.add (flag (cell.on) + " " + juce::String (cell.note) + " " + juce::String (cell.gate) + " "
                   + panel::noteName (cell.note));
    }
    return cells;
}

void SeqSession::sendHello (const Subscribers::Entry& entry)
{
    const auto out = proc.output() == PluginProcessor::Output::direct ? proc.outputPortName() : juce::String ("host MIDI");
    send (entry, makeHello (entry.token, instanceId, displayName, format, {}, out, port));
}

void SeqSession::send (const Subscribers::Entry& entry, const juce::OSCMessage& message)
{
    if (sendHook)
        sendHook (entry.port, message);
    else
        sender.sendToIPAddress (loopback, entry.port, message);
}

void SeqSession::drop (const juce::String& token)
{
    remotes.erase (token);
    subscribers.remove (token);
}
} // namespace db01::bridge
