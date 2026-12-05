#include "Engine/PanelControl.h"
#include "Plugin/Parameters.h"

namespace db01
{
namespace
{
    juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }
} // namespace
namespace
{
    constexpr float dragStartPx = 3, pxPerSemitone = 4, encoderDragPx = 3;

    struct Encoder
    {
        int lo, hi, step;
    };

    const std::map<juce::String, Encoder>& encoders()
    {
        static const std::map<juce::String, Encoder> table {
            { "enc-gate", { config::minGate, config::tieGate, 1 } }, { "enc-note", { 0, 127, 1 } },
            { "mod", { 0, 127, 1 } }, { "bend", { -8192, 8191, 128 } }, { "tempo", { 20, 999, 1 } }
        };
        return table;
    }

    juce::String twoDigits (int n) { return juce::String (n).paddedLeft ('0', 2); }

    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
} // namespace

PanelControl::PanelControl (PluginProcessor& processor) : proc (processor)
{
    for (const auto* id : { params::slot, params::page, params::transpose, params::bank, params::pattern, params::mod,
                            params::bend })
        lastParams[id] = juce::String (id) == params::mod ? (int) std::lround (proc.paramFloat (id)) : proc.paramInt (id);
}

PanelControl::~PanelControl()
{
    proc.releaseHeldNote();
    if (currentMode == panel::Mode::keys)
        proc.releaseKeyboard();
}

// ================================================================== reachability

panel::LinkFacts PanelControl::scanLinkFacts (const PluginProcessor& processor)
{
    panel::LinkFacts facts;
    juce::StringArray names;
    for (const auto& d : juce::MidiOutput::getAvailableDevices())
        names.add (d.name);
    facts.outputs = names;
    const auto iface = processor.returnInputName();
    facts.identityAssigned = iface.isNotEmpty();
    for (const auto& d : juce::MidiInput::getAvailableDevices())
        facts.identityOnline = facts.identityOnline || d.name == iface;
    return facts;
}

panel::Link PanelControl::link (const PluginProcessor& processor, panel::LinkFacts facts, double now)
{
    facts.heardAt = processor.returnPath().snapshot().heardAt;
    facts.viaIdentity = processor.output() == PluginProcessor::Output::direct
                     && processor.outputPortName().equalsIgnoreCase (config::portName);
    return panel::linkStatus (facts, now);
}

PanelControl::PortRow PanelControl::portRow (const PluginProcessor& processor)
{
    if (processor.output() == PluginProcessor::Output::host)
        return { juce::String::fromUTF8 ("OUT  host MIDI \xc2\xb7 route a track From here"), true };
    if (const auto status = processor.directStatus(); status.isOpen)
        return { "PORT  \"" + status.deviceName + "\" ready", true };
    return { "PORT  \"" + processor.outputPortName() + "\" missing", false };
}

// ================================================================== state the face shows

const Pattern& PanelControl::pattern() const { return proc.patterns().pattern (proc.currentSlot()); }

int PanelControl::viewPage() const
{
    const auto play = proc.playState();
    if (proc.paramBool (params::follow) && play.running && play.position >= 0)
        return play.position / panel::stepKeys;
    return proc.paramInt (params::page) - 1;
}

int PanelControl::pages() const { return (pattern().length + panel::stepKeys - 1) / panel::stepKeys; }

PanelControl::Cell PanelControl::cell (int k) const
{
    const auto& s = pattern().steps[(size_t) (viewPage() * panel::stepKeys + k)];
    return { s.on, s.note, s.gate };
}

int PanelControl::selectedOnPage() const
{
    const int rel = proc.patterns().selected() - viewPage() * panel::stepKeys;
    return rel >= 0 && rel < panel::stepKeys ? rel : -1;
}

int PanelControl::positionOnPage() const
{
    const auto play = proc.playState();
    const int rel = play.position - viewPage() * panel::stepKeys;
    return play.position >= 0 && rel >= 0 && rel < panel::stepKeys ? rel : -1;
}

panel::Transport PanelControl::transport() const
{
    const auto play = proc.playState();
    const auto ret = proc.returnPath().snapshot();
    panel::Transport t;
    t.known = true;
    t.playing = play.running;
    t.songTime = play.songTime;
    t.source = play.hostPlaying ? panel::Source::host : play.companionTransport ? panel::Source::companion
                                                                                : panel::Source::host;
    t.clockOut = proc.sending().clock;
    t.ret = { ret.messages > 0, ret.state, ret.stateAt, ret.clockBpm, ret.clockAt };
    return t;
}

void PanelControl::setControlMode (panel::ControlMode mode)
{
    proc.setParam (params::ctl, (float) mode);
    if (mode == panel::ControlMode::external)
        flashWarning (panel::controlModeLine (mode));
}

std::optional<panel::ControlMode> PanelControl::suggestion (double now) const
{
    if (! proc.paramBool (params::smart))
        return std::nullopt;
    const auto ret = proc.returnPath().snapshot();
    panel::SmartFacts f;
    f.mode = proc.controlMode();
    f.hardwareNotesFresh = now - ret.hardwareNoteAt < panel::heardMs;
    f.companionRunning = proc.playState().running;
    f.seqParam = proc.paramBool (params::seq);
    f.clockParam = proc.paramBool (params::clock);
    return panel::smartSuggestion (f);
}

PanelControl::TransportText PanelControl::transportText (double now) const
{
    const auto tr = transport();
    TransportText out;
    out.state = panel::transportState (tr);
    out.word = out.state == panel::RunState::playing ? "PLAYING" : out.state == panel::RunState::paused ? "PAUSED"
             : out.state == panel::RunState::stopped                                           ? "STOPPED"
                                                                                               : "WAITING";
    out.source = tr.source == panel::Source::host ? juce::String::fromUTF8 ("HOST TRANSPORT \xc2\xb7 OBSERVED")
                                                  : juce::String::fromUTF8 ("COMPANION TRANSPORT \xc2\xb7 OWN KEYS");
    out.confirmation = panel::confirmation (tr, now);
    return out;
}

PanelControl::StepInfo PanelControl::stepInfo() const
{
    const int sel = proc.patterns().selected();
    const auto& s = pattern().steps[(size_t) sel];
    const auto gate = s.gate >= config::tieGate ? juce::String ("TIE") : "GATE " + juce::String (s.gate) + "%";
    const int tp = proc.paramInt (params::transpose);
    const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
    return { "STEP " + twoDigits (sel + 1) + "  " + (s.on ? "ON" : "off") + "  " + panel::noteName (s.note) + "  " + gate,
             "SLOT " + juce::String (proc.currentSlot() + 1) + dot + "LEN " + juce::String (pattern().length) + dot
                 + "TRANSP " + (tp > 0 ? "+" : "") + juce::String (tp) };
}

panel::View PanelControl::view() const
{
    panel::View v;
    v.page = viewPage();
    v.bank = proc.paramInt (params::bank);
    v.ptn = proc.paramInt (params::pattern);
    v.slot = proc.currentSlot();
    v.transpose = proc.paramInt (params::transpose);
    v.length = pattern().length;
    v.kbBase = kbBase;
    v.held = held;
    return v;
}

float PanelControl::stepHeat (int k) const
{
    const auto c = cell (k);
    const bool playing = k == positionOnPage();
    if (playing)
        return c.on ? 1.0f : 0.85f;
    return c.on && viewPage() * panel::stepKeys + k < pattern().length ? 0.42f : 0.0f;
}

std::array<float, panel::stepKeys> PanelControl::keyLights() const
{
    if (currentMode != panel::Mode::none)
        return panel::modeLights (currentMode, view());
    std::array<float, panel::stepKeys> out {};
    for (int k = 0; k < panel::stepKeys; ++k)
        out[(size_t) k] = stepHeat (k);
    return out;
}

std::pair<juce::String, juce::String> PanelControl::display (double now) const
{
    const auto play = proc.playState();
    if (currentMode == panel::Mode::keys && now - shown.at < displayMs)
        return { shown.text, "keys" };
    if (currentMode != panel::Mode::none && currentMode != panel::Mode::shift)
    {
        const auto kind = currentMode == panel::Mode::bank     ? "bank"
                        : currentMode == panel::Mode::ptn      ? "pattern"
                        : currentMode == panel::Mode::transp   ? "transpose"
                        : currentMode == panel::Mode::last     ? "len"
                                                               : "keys";
        return { panel::modeDisplay (currentMode, view()), kind };
    }
    if (now - shown.at < displayMs)
        return { shown.text, shown.kind };
    return { panel::tempoDisplay (play.bpm), play.hostTempo ? "hosttempo" : "tempo" };
}

juce::String PanelControl::warningText (double now) const
{
    if (now - warningAt < warningMs)
        return warning;
    if (! proc.playState().armed)
        return juce::String::fromUTF8 ("arming \xe2\x80\x94 nothing is sent while loading");
    return {};
}

bool PanelControl::pressed (const juce::String& id, double now) const
{
    const auto it = pressAt.find (id);
    return it != pressAt.end() && now - it->second < pressMs;
}

bool PanelControl::animating (double now) const
{
    for (const auto& [id, at] : pressAt)
        if (now - at < pressMs)
            return true;
    return false;
}

juce::String PanelControl::stateKey() const
{
    juce::String key;
    key << (int) currentMode << "|" << kbBase << "|" << held.size() << "|" << shown.text << shown.at << "|" << warningAt
        << "|" << (int) proc.patterns().revision() << "|" << proc.patterns().selected() << "|" << proc.currentSlot();
    return key;
}

void PanelControl::show (const juce::String& kind, const juce::String& txt) { shown = { txt, kind, nowMs() }; }

void PanelControl::flashWarning (const juce::String& txt)
{
    warning = txt;
    warningAt = nowMs();
}

void PanelControl::watchParams()
{
    for (auto& [id, last] : lastParams)
    {
        const int v = id == params::mod ? (int) std::lround (proc.paramFloat (id.toRawUTF8())) : proc.paramInt (id.toRawUTF8());
        if (v == last)
            continue;
        last = v;
        if (id == params::bank || id == params::pattern)
            show ("pattern", panel::patternDisplay (proc.paramInt (params::bank), proc.paramInt (params::pattern)));
        else if (id == params::slot)
            show ("slot", "SL" + juce::String (v));
        else if (id == params::transpose)
            show ("transpose", panel::transposeDisplay (v));
        else if (id == params::mod)
            show ("mod", juce::String (v));
        else if (id == params::bend)
            show ("bend", panel::bendDisplay (v));
        else if (id == params::page)
            show ("page", "br" + juce::String (v));
    }
}

// ================================================================== input

void PanelControl::down (const juce::String& id, int arg, float y, Mods mods)
{
    dragging.reset();
    const double t = nowMs();
    if (mods.shift && id == "key" && currentMode == panel::Mode::none)
        currentMode = panel::Mode::shift;
    pressAt[id == "key" || id == "bankbtn" ? id + juce::String (arg) : id] = t;
    const int slot = proc.currentSlot();

    if (id == "key" && currentMode == panel::Mode::keys)
    {
        if (arg <= panel::octave)
        {
            dragging = Drag { "piano", arg };
            dragging->start = kbBase + arg;
            playKey (dragging->start, true);
        }
    }
    else if (id == "key")
    {
        if (currentMode != panel::Mode::none)
            pressStepKey (arg);
        else if (mods.alt)
            proc.patterns().select (viewPage() * panel::stepKeys + arg);
        else
            pressKey (arg, y, mods.command);
    }
    else if (id == "play" || id == "stop" || id == "cont")
        transportPress (id);
    else if (id == "shift")
    {
        if (currentMode == panel::Mode::keys)
            setKeyboardMode (false);
        else
            currentMode = currentMode != panel::Mode::none ? panel::Mode::none : panel::Mode::shift;
    }
    else if ((id == "barleft" || id == "barright") && currentMode == panel::Mode::shift)
        rotate (id == "barleft" ? -1 : 1); // SHIFT + BAR = rotate the pattern
    else if (id == "barleft" || id == "barright")
        proc.setParam (params::page, (float) juce::jlimit (1, config::pages, proc.paramInt (params::page) + (id == "barleft" ? -1 : 1)));
    else if ((id == "octdown" || id == "octup") && currentMode == panel::Mode::keys)
        shiftKeyboard (id == "octup" ? panel::octave : -panel::octave);
    else if ((id == "octdown" || id == "octup") && currentMode == panel::Mode::transp)
        proc.setParam (params::transpose, (float) juce::jlimit (-panel::transposeRange, panel::transposeRange,
                                                                proc.paramInt (params::transpose) + (id == "octup" ? 12 : -12)));
    else if ((id == "octdown" || id == "octup") && currentMode == panel::Mode::shift)
        proc.setParam (params::slot, (float) juce::jlimit (1, config::slots, slot + 1 + (id == "octup" ? 1 : -1)));
    else if (id == "octdown" || id == "octup")
        proc.patterns().shiftOctave (slot, id == "octup" ? 1 : -1);
    else if (id == "ctl" || id == "suggest") // CONTROL MODE key, or SMART's suggestion accepted by a click
        setControlMode ((panel::ControlMode) juce::jlimit (0, 2, arg));
    else if (id == "clock" || id == "seq" || id == "link" || id == "follow" || id == "autopc" || id == "pcbar" || id == "smart")
    {
        const char* param = id == "clock" ? params::clock : id == "seq" ? params::seq : id == "follow" ? params::follow
                          : id == "link" ? params::link : id == "autopc" ? params::autoPc : id == "smart" ? params::smart
                                                                                                         : params::pcBar;
        proc.setParam (param, proc.paramBool (param) ? 0.0f : 1.0f);
    }
    else if (id == "realign")
        proc.resync();
    else if (id == "perf" && onPerf)
        onPerf();
    else if (id == "mon" && onMonitor)
        onMonitor();
    else if (id == "bankbtn")
        proc.setParam (params::bank, (float) arg);
    else if (id == "bar")
        proc.setParam (params::page, (float) arg + 1);
    else if (id == "sendpc")
        proc.requestPatternSend();
    else if (id == "panic")
        proc.send (midibytes::panic (proc.paramInt (params::channel)));
    else if (id == "chdown" || id == "chup")
    {
        proc.releaseHeldNote();
        proc.releaseKeyboard();
        proc.setParam (params::channel, (float) juce::jlimit (1, 16, proc.paramInt (params::channel) + (id == "chup" ? 1 : -1)));
    }
    else if (encoders().count (id) > 0)
        dragging = Drag { id, 0, y, 0, 0, encoderValue (id) };
}

void PanelControl::pressStepKey (int k)
{
    const auto action = panel::stepKeyAction (currentMode, k, view());
    using K = panel::KeyAction::Kind;
    switch (action.kind)
    {
        case K::enterMode: currentMode = action.mode; return;
        case K::setLength: proc.patterns().setLength (proc.currentSlot(), action.value); break;
        case K::setTranspose: proc.setParam (params::transpose, (float) action.value); break;
        case K::setBank: proc.setParam (params::bank, (float) action.value); break;
        case K::setPattern: proc.setParam (params::pattern, (float) action.value); break;
        case K::act: runAction (action.action); break;
        case K::toggle: proc.patterns().toggle (proc.currentSlot(), viewPage() * panel::stepKeys + action.value); break;
        case K::nothing: break;
    }
    currentMode = panel::Mode::none;
}

void PanelControl::runAction (const juce::String& action)
{
    const int slot = proc.currentSlot();
    if (action == "clear")
        proc.patterns().clear (slot);
    else if (action == "copy")
    {
        proc.patterns().copy (slot);
        flashWarning ("pattern " + juce::String (slot + 1) + " copied");
    }
    else if (action == "paste" && ! proc.patterns().paste (slot))
        flashWarning ("nothing copied yet");
}

// An empty step turns on at the press, so letting go can never take it away again. A lit step is selected by its
// first click (the encoders then edit it) and removed by a click once it is already selected. Dragging only edits.
// The step's note sounds on the DB-01 from press to release, following a note drag.
void PanelControl::pressKey (int k, float y, bool gateMode)
{
    const int step = viewPage() * panel::stepKeys + k;
    const auto c = cell (k);
    const bool wasSelected = proc.patterns().selected() == step;
    if (! c.on)
        proc.patterns().toggle (proc.currentSlot(), step);
    else
        proc.patterns().select (step);
    proc.holdNote (c.note);
    Drag d;
    d.id = "key";
    d.key = k;
    d.y = y;
    d.startNote = c.note;
    d.startGate = c.gate;
    d.gateMode = gateMode;
    d.added = ! c.on;
    d.wasSelected = wasSelected;
    dragging = d;
}

void PanelControl::transportPress (const juce::String& id)
{
    if (proc.playState().hostPlaying)
    {
        flashWarning (juce::String::fromUTF8 ("the host is playing \xc2\xb7 use its transport"));
        return;
    }
    if (id == "play")
        proc.pressPlay();
    else if (id == "stop")
        proc.pressStop();
    else
        proc.pressContinue();
}

int PanelControl::encoderValue (const juce::String& id) const
{
    const auto& s = pattern().steps[(size_t) proc.patterns().selected()];
    if (id == "enc-gate")
        return s.gate;
    if (id == "enc-note")
        return s.note;
    if (id == "mod")
        return (int) std::lround (proc.paramFloat (params::mod));
    if (id == "bend")
        return proc.paramInt (params::bend);
    return (int) std::lround (proc.paramFloat (params::tempo));
}

void PanelControl::setEncoder (const juce::String& id, int value)
{
    const auto& e = encoders().at (id);
    const int v = juce::jlimit (e.lo, e.hi, value);
    const int slot = proc.currentSlot(), sel = proc.patterns().selected();
    if (id == "enc-gate")
    {
        proc.patterns().setGate (slot, sel, v);
        show ("gate", panel::gateDisplay (v));
    }
    else if (id == "enc-note")
    {
        proc.patterns().setNote (slot, sel, v);
        show ("note", panel::noteDisplay (v));
    }
    else if (id == "mod")
        proc.setParam (params::mod, (float) v);
    else if (id == "bend")
        proc.setParam (params::bend, (float) v);
    else
        proc.setParam (params::tempo, (float) v);
}

void PanelControl::editStepNote (int k, int note)
{
    proc.patterns().setNote (proc.currentSlot(), viewPage() * panel::stepKeys + k, note);
}

void PanelControl::editStepGate (int k, int gate)
{
    proc.patterns().setGate (proc.currentSlot(), viewPage() * panel::stepKeys + k, gate);
}

void PanelControl::drag (float y)
{
    if (! dragging.has_value() || dragging->id == "piano")
        return;
    const float dy = dragging->y - y;
    if (dragging->id != "key")
    {
        const auto& enc = encoders().at (dragging->id);
        setEncoder (dragging->id, dragging->start + (int) std::lround (dy / encoderDragPx) * enc.step);
        return;
    }
    if (! dragging->moved && std::abs (dy) < dragStartPx)
        return;
    dragging->moved = true;
    const int value = dragging->gateMode
                        ? juce::jlimit (config::minGate, config::tieGate, dragging->startGate + (int) std::lround (dy))
                        : juce::jlimit (0, 127, dragging->startNote + (int) std::lround (dy / pxPerSemitone));
    if (value == dragging->last)
        return;
    dragging->last = value;
    if (dragging->gateMode)
    {
        editStepGate (dragging->key, value);
        show ("gate", panel::gateDisplay (value));
    }
    else
    {
        editStepNote (dragging->key, value);
        proc.holdNote (value);
        show ("note", panel::noteDisplay (value));
    }
}

void PanelControl::up()
{
    if (! dragging.has_value())
        return;
    if (dragging->id == "piano")
        playKey (dragging->start, false);
    else if (dragging->id == "bend")
        proc.setParam (params::bend, 0.0f); // bend springs back like a wheel
    else if (dragging->id == "key")
    {
        proc.releaseHeldNote();
        if (! dragging->moved && ! dragging->added && dragging->wasSelected)
            proc.patterns().toggle (proc.currentSlot(), viewPage() * panel::stepKeys + dragging->key);
    }
    dragging.reset();
}

void PanelControl::wheel (const juce::String& id, int arg, int dir, Mods mods)
{
    if (id == "ptnseg")
        proc.setParam (params::pattern, (float) juce::jlimit (0, config::patternsPerBank - 1, proc.paramInt (params::pattern) + dir));
    else if (encoders().count (id) > 0)
        setEncoder (id, encoderValue (id) + dir * encoders().at (id).step * (mods.shift ? 10 : 1));
    else if (id == "key" && currentMode == panel::Mode::none)
    {
        // wheel = semitone, Command + wheel = octave, Option + wheel = gate
        const auto c = cell (arg);
        if (mods.alt)
            editStepGate (arg, juce::jlimit (config::minGate, config::tieGate, c.gate + dir * 5));
        else
            editStepNote (arg, juce::jlimit (0, 127, c.note + dir * (mods.command ? panel::octave : 1)));
    }
}

void PanelControl::setShiftHeld (bool isHeld)
{
    if (isHeld && currentMode == panel::Mode::none)
        currentMode = panel::Mode::shift;
    else if (! isHeld && currentMode == panel::Mode::shift)
        currentMode = panel::Mode::none;
}

// Keyboard mode, like the DB-01's SHIFT + PLAY: the computer keyboard (Live's layout) and the step keys as a
// one-octave piano play the DB-01 directly.
void PanelControl::setKeyboardMode (bool on)
{
    if (! on && currentMode == panel::Mode::keys)
    {
        proc.releaseKeyboard();
        held.clear();
    }
    currentMode = on ? panel::Mode::keys : panel::Mode::none;
}

void PanelControl::playKey (int note, bool on)
{
    if (note < 0 || note > 127)
        return;
    if (on && ! proc.sending().notes)
        flashWarning (utf8 ("notes go out in EXTERNAL mode only"));
    proc.keyboardNote (note, on);
    if (on)
    {
        held.addIfNotAlreadyThere (note);
        show ("keys", panel::noteDisplay (note));
    }
    else
        held.removeFirstMatchingValue (note);
}

void PanelControl::shiftKeyboard (int by)
{
    kbBase = juce::jlimit (0, 127 - panel::octave, kbBase + by);
    show ("keys", panel::noteDisplay (kbBase));
}

void PanelControl::rotate (int dir)
{
    proc.patterns().rotate (proc.currentSlot(), dir);
    pressAt[dir < 0 ? "barleft" : "barright"] = nowMs();
}
} // namespace db01
