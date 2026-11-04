#include "Gui/PanelView.h"
#include "Plugin/Parameters.h"

namespace db01
{
namespace
{
    using draw::Align;
    using draw::Face;
    namespace colour = draw::colour;

    constexpr int frameMs = 33;
    constexpr int scanEveryFrames = 60;      // ~2 s: MIDI ports and Identity
    constexpr double blinkMs = 400, pressMs = 140, flashMs = 160, displayMs = 1500, warningMs = 2500;
    constexpr float dragStartPx = 3, pxPerSemitone = 4, encoderDragPx = 3;
    constexpr float encX = 576, encPitch = 66, infoX = 686, infoW = 226, statusW = 178;
    constexpr float keyX = 270, keyPitch = 40, keyY = 104, keyRowY = 88, bezel = 32, capR = 10.5f;
    constexpr float rules[] = { 264, 916, 1128 };
    constexpr float stripX = 1136, stripW = 116, syncH = 18, perfW = 40;
    constexpr float bankX = 926, bankY = 62, bankW = 20, bankH = 16, bankPitch = 23;
    constexpr float linkDim = 0.45f, linkX = 760, linkY = 3, linkW = 290, linkH = 19;
    constexpr float shellDensityBase = 2.0f;

    // The main bar is lettered only in the DB-01's own face; characters it has no glyph for fall back to sans.
    float label (juce::Graphics& g, const juce::String& str, float x, float y, float size, juce::Colour c,
                Align align = Align::left, float maxW = 0.0f)
    {
        return draw::text (g, str, x, y, size, c, align, Face::db, maxW);
    }

    float keyCentre (int k) { return keyX + (float) k * keyPitch + keyPitch / 2; }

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
} // namespace

PanelView::PanelView (PluginProcessor& processor) : proc (processor)
{
    setWantsKeyboardFocus (true);
    setOpaque (false);
    for (const auto* id : { params::slot, params::page, params::transpose, params::bank, params::pattern, params::mod,
                            params::bend })
        lastParams[id] = juce::String (id) == params::mod ? (int) std::lround (proc.paramFloat (id)) : proc.paramInt (id);
    lastSent = proc.playState().sent;
    scanPorts();
    startTimer (frameMs);
}

PanelView::~PanelView() { proc.releaseHeldNote(); }

// ================================================================== state the face shows

const Pattern& PanelView::pattern() const { return proc.patterns().pattern (proc.currentSlot()); }

int PanelView::viewPage() const
{
    const auto play = proc.playState();
    if (proc.paramBool (params::follow) && play.running && play.position >= 0)
        return play.position / panel::stepKeys;
    return proc.paramInt (params::page) - 1;
}

PanelView::Cell PanelView::cell (int k) const
{
    const auto& s = pattern().steps[(size_t) (viewPage() * panel::stepKeys + k)];
    return { s.on, s.note, s.gate };
}

int PanelView::selectedOnPage() const
{
    const int rel = proc.patterns().selected() - viewPage() * panel::stepKeys;
    return rel >= 0 && rel < panel::stepKeys ? rel : -1;
}

int PanelView::positionOnPage() const
{
    const auto play = proc.playState();
    const int rel = play.position - viewPage() * panel::stepKeys;
    return play.position >= 0 && rel >= 0 && rel < panel::stepKeys ? rel : -1;
}

panel::Transport PanelView::transport() const
{
    const auto play = proc.playState();
    const auto ret = proc.returnPath().snapshot();
    panel::Transport t;
    t.known = true;
    t.playing = play.running;
    t.songTime = play.songTime;
    t.source = play.hostPlaying ? panel::Source::host : play.companionTransport ? panel::Source::companion
                                                                                : panel::Source::host;
    t.ret = { ret.messages > 0, ret.state, ret.stateAt, ret.clockBpm, ret.clockAt };
    return t;
}

panel::Link PanelView::link (double t) const
{
    auto facts = linkFacts;
    facts.heardAt = proc.returnPath().snapshot().heardAt;
    facts.viaIdentity = proc.output() == PluginProcessor::Output::direct
                     && proc.outputPortName().equalsIgnoreCase (config::portName);
    return panel::linkStatus (facts, t);
}

panel::View PanelView::view() const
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

float PanelView::stepHeat (int k) const
{
    const auto c = cell (k);
    const bool playing = k == positionOnPage();
    if (playing)
        return c.on ? 1.0f : 0.85f;
    return c.on && viewPage() * panel::stepKeys + k < pattern().length ? 0.42f : 0.0f;
}

bool PanelView::pressed (const juce::String& id, double t) const
{
    const auto it = pressAt.find (id);
    return it != pressAt.end() && t - it->second < pressMs;
}

void PanelView::show (const juce::String& kind, const juce::String& txt)
{
    display = { txt, kind, juce::Time::getMillisecondCounterHiRes() };
}

void PanelView::flashWarning (const juce::String& txt)
{
    warning = txt;
    warningAt = juce::Time::getMillisecondCounterHiRes();
}

PanelView::PerfFields PanelView::perfFields() const
{
    const double t = juce::Time::getMillisecondCounterHiRes();
    const auto play = proc.playState();
    const auto tr = transport();
    const auto s = panel::transportState (tr);
    PerfFields f;
    f.bpm = juce::String (play.bpm, 2);
    f.pattern = panel::patternDisplay (proc.paramInt (params::bank), proc.paramInt (params::pattern));
    f.barBeat = panel::barBeat (play.songTime, play.numerator, play.denominator);
    f.runWord = s == panel::RunState::playing ? "PLAYING" : s == panel::RunState::paused ? "PAUSED" : "STOPPED";
    f.runTone = s == panel::RunState::playing ? panel::Tone::playing : s == panel::RunState::paused ? panel::Tone::paused
                                                                                                     : panel::Tone::off;
    f.unit = panel::unitState (tr, t);
    f.link = link (t).reason;
    f.slot = proc.currentSlot() + 1;
    f.page = viewPage() + 1;
    f.pages = (pattern().length + panel::stepKeys - 1) / panel::stepKeys;
    for (int k = 0; k < panel::stepKeys; ++k)
        f.heat[(size_t) k] = stepHeat (k);
    return f;
}

// ================================================================== timing

void PanelView::scanPorts()
{
    juce::StringArray names;
    for (const auto& d : juce::MidiOutput::getAvailableDevices())
        names.add (d.name);
    linkFacts.outputs = names;
    const auto iface = proc.returnInputName();
    linkFacts.identityAssigned = iface.isNotEmpty();
    linkFacts.identityOnline = false;
    for (const auto& d : juce::MidiInput::getAvailableDevices())
        linkFacts.identityOnline = linkFacts.identityOnline || d.name == iface;
}

bool PanelView::animating (double t) const
{
    if (t - outAt < flashMs || t - inAt < flashMs)
        return true;
    for (const auto& [id, at] : pressAt)
        if (t - at < pressMs)
            return true;
    return false;
}

juce::String PanelView::frameKey (double t) const
{
    const auto play = proc.playState();
    const auto tr = transport();
    const auto s = panel::transportState (tr);
    const bool blinks = s == panel::RunState::paused || (s == panel::RunState::playing && play.position >= 0);
    const auto status = proc.directStatus();
    const auto ret = proc.returnPath().snapshot();
    juce::String key;
    key << (int) s << "|" << (blinks ? (int) std::floor (t / blinkMs) % 2 : -1) << "|" << play.position << "|"
        << panel::barBeat (play.songTime, play.numerator, play.denominator) << "|" << juce::String (play.bpm, 2) << "|"
        << (int) play.hostTempo << (int) play.armed << "|" << (int) proc.resyncPending() << "|"
        << panel::confirmation (tr, t).text << "|" << link (t).reason << "|" << (int) (t - display.at < displayMs) << "|"
        << display.text << "|" << (int) (t - warningAt < warningMs) << "|" << (int) mode << "|" << kbBase << "|"
        << held.size() << "|" << (int) proc.patterns().revision() << "|" << proc.patterns().selected() << "|"
        << (int) status.isOpen << status.deviceName << "|" << ret.inputName << "|" << ret.last << "|"
        << (int) (ret.clockBpm > 0 && t - ret.clockAt < panel::returnFreshMs * 4) << "|" << proc.currentSlot() << "|"
        << pattern().length;
    for (const auto* id : { params::page, params::follow, params::seq, params::clock, params::transpose, params::channel,
                            params::bank, params::pattern, params::autoPc, params::bend, params::tempo })
        key << "|" << proc.paramFloat (id);
    key << "|" << proc.paramFloat (params::mod) << "|" << (int) proc.output() << proc.outputPortName();
    return key;
}

void PanelView::timerCallback()
{
    const double t = juce::Time::getMillisecondCounterHiRes();
    if (--scanCountdown <= 0)
    {
        scanCountdown = scanEveryFrames;
        proc.refreshRouting();
        scanPorts();
    }

    const auto play = proc.playState();
    if (play.sent != lastSent)
    {
        lastSent = play.sent;
        outAt = t;
    }
    const auto messages = proc.returnPath().snapshot().messages;
    if (messages != lastReturnMessages)
    {
        lastReturnMessages = messages;
        inAt = t;
    }

    // a parameter changed from anywhere (click, automation, a controller): show it on the display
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

    const auto key = frameKey (t);
    if (key != lastKey || animating (t))
    {
        lastKey = key;
        repaint();
    }
}

// ================================================================== painting

void PanelView::resized()
{
    scale = std::min ((float) getWidth() / width, (float) getHeight() / height);
    offsetX = ((float) getWidth() - width * scale) / 2;
    offsetY = ((float) getHeight() - height * scale) / 2;
}

void PanelView::buildShell (float density)
{
    shell = juce::Image (juce::Image::ARGB, (int) std::ceil (width * density), (int) std::ceil (height * density), true);
    juce::Graphics g (shell);
    g.addTransform (juce::AffineTransform::scale (density));
    drawSections ({ g, true, nullptr }, juce::Time::getMillisecondCounterHiRes());
    shellDensity = density;
}

void PanelView::paint (juce::Graphics& g)
{
    const double t = juce::Time::getMillisecondCounterHiRes();
    const float density = shellDensityBase * std::max (1.0f, scale);
    if (! shell.isValid() || std::abs (density - shellDensity) > 1.0e-3f)
        buildShell (density);
    g.addTransform (juce::AffineTransform::scale (scale).translated (offsetX, offsetY));
    g.drawImage (shell, juce::Rectangle<float> (0, 0, width, height));
    hits.clear();
    drawSections ({ g, false, &hits }, t);
    drawLink (g, link (t));
}

void PanelView::drawSections (const Canvas& c, double t)
{
    drawShell (c);
    drawIdentity (c, t);
    drawLegends (c, t);
    drawTransportText (c, t);
    drawDisplay (c, t);
    drawEncoders (c);
    drawStepInfo (c);
    drawKeyRow (c, t);
    drawStepKeys (c, t);
    drawRight (c, t);
    drawStrip (c, t);
}

void PanelView::drawShell (const Canvas& c)
{
    if (! c.shell)
        return;
    auto& g = c.g;
    const juce::Rectangle<float> face (0.5f, 0.5f, width - 1, height - 1);
    g.setGradientFill (juce::ColourGradient (colour::shellTop, 0, 0, colour::shellBottom, 0, height, false));
    g.fillRoundedRectangle (face, 6);
    g.setColour (colour::rgba (1, 1, 1, 0.07f));
    g.drawLine (8, 1.2f, width - 8, 1.2f, 1);
    g.setColour (colour::rgba (0.28f, 0.28f, 0.3f));
    g.drawRoundedRectangle (face, 6, 1);
    g.setColour (colour::rgba (1, 1, 1, 0.06f));
    for (const auto x : rules)
        g.drawLine (x, 10, x, height - 10, 1);
}

void PanelView::drawIdentity (const Canvas& c, double t)
{
    draw::roundKey (c, "chdown", 34, 116, "left", "", 0, colour::amber, pressed ("chdown", t));
    draw::roundKey (c, "chup", 66, 116, "right", "", 0, colour::amber, pressed ("chup", t));
    draw::roundKey (c, "route", 92, 116, "", "ROUTE", 0, colour::amber, pressed ("route", t));
    auto& g = c.g;
    if (c.shell)
    {
        draw::wordmark (g, "DB-01", 13, 9, 12, colour::white, 1.45f);
        label (g, juce::String::fromUTF8 ("BASSLINE  \xc2\xb7  ERICA SYNTHS"), 12, 32, 6.5f, colour::dim);
        label (g, "CH", 12, 119, 7, colour::dim, Align::left);
        label (g, juce::String::fromUTF8 ("DRAG \xe2\x86\x95 NOTE \xc2\xb7 CMD-DRAG GATE \xc2\xb7 SHIFT + KEY = LEGEND"), 12, 154,
              6.5f, colour::dim, Align::left, rules[0] - 18);
        return;
    }
    drawStatusRows (g);
    const auto play = proc.playState();
    const bool showWarning = t - warningAt < warningMs;
    if (showWarning || ! play.armed)
        label (g, showWarning ? warning : juce::String::fromUTF8 ("arming \xe2\x80\x94 nothing is sent while loading"), 12, 101,
              6.5f, colour::amber, Align::left, rules[0] - 18);
    label (g, juce::String (proc.paramInt (params::channel)), 50, 119, 9, colour::white, Align::centre);
}

void PanelView::drawStatusRows (juce::Graphics& g)
{
    const auto status = proc.directStatus();
    const auto ret = proc.returnPath().snapshot();
    const auto play = proc.playState();
    const auto iface = proc.returnInputName();
    const int ch = proc.paramInt (params::channel);
    const auto ok = colour::green, bad = colour::red, idle = colour::faint;

    std::array<std::pair<juce::String, juce::Colour>, 4> rows;
    if (proc.output() == PluginProcessor::Output::host)
        rows[0] = { juce::String::fromUTF8 ("OUT  host MIDI \xc2\xb7 route a track From here"), ok };
    else if (status.isOpen)
        rows[0] = { "PORT  \"" + status.deviceName + "\" ready", ok };
    else
        rows[0] = { "PORT  \"" + proc.outputPortName() + "\" missing", bad };

    const juce::String chText = juce::String::fromUTF8 (" \xc2\xb7 Ch ") + juce::String (ch);
    rows[1] = proc.paramBool (params::clock)
                ? std::pair { "CLOCK  sent by the companion" + chText, ok }
                : std::pair { (play.hostTempo ? juce::String ("CLOCK  from the host's MIDI Sync") : juce::String ("CLOCK  off"))
                                  + chText,
                              idle };

    if (iface.isEmpty())
        rows[2] = { "IFACE  not assigned in MIDI Identity", colour::amber };
    else
        rows[2] = { "IFACE  " + iface + (linkFacts.identityOnline ? " online" : " offline"),
                    linkFacts.identityOnline ? ok : bad };

    if (ret.inputName.isEmpty())
        rows[3] = { "RETURN  no input", idle };
    else if (ret.messages == 0)
        rows[3] = { juce::String::fromUTF8 ("RETURN  listening \xe2\x80\x94 nothing heard"), idle };
    else
        rows[3] = { "RETURN  " + (ret.last.isNotEmpty() ? ret.last : ret.state.isNotEmpty() ? ret.state : juce::String ("clock")),
                    ok };

    for (size_t k = 0; k < rows.size(); ++k)
    {
        const float y = 46.0f + (float) k * 13.0f;
        draw::led (g, 16, y - 3, draw::ledRadius, rows[k].second, 0.9f);
        label (g, rows[k].first, 24, y, 7, colour::legend, Align::left, rules[0] - 30);
    }
}

// The jack legends along the top edge. The arrows are the DB-01's own: ▼ into it, ▲ out of it.
void PanelView::drawLegends (const Canvas& c, double t)
{
    auto& g = c.g;
    const auto ret = proc.returnPath().snapshot();
    const bool clockHeard = ret.clockBpm > 0 && t - ret.clockAt < panel::returnFreshMs * 4;
    const std::array<std::tuple<juce::String, juce::Colour, float>, 3> items { {
        { juce::String::fromUTF8 ("\xe2\x96\xbc MIDI IN"), colour::amber, (float) std::max (0.0, 1 - (t - outAt) / flashMs) },
        { juce::String::fromUTF8 ("\xe2\x96\xb2 MIDI OUT"), colour::green, (float) std::max (0.0, 1 - (t - inAt) / flashMs) },
        { "CLK", colour::red, clockHeard ? 0.8f : 0.0f },
    } };
    for (size_t i = 0; i < items.size(); ++i)
    {
        const float x = 282.0f + (float) i * 92.0f;
        if (c.shell)
            label (g, std::get<0> (items[i]), x + 7, 13, 6.5f, colour::legend);
        else
            draw::led (g, x, 9.5f, draw::ledRadius, std::get<1> (items[i]), std::get<2> (items[i]));
    }
    if (c.shell)
        draw::wordmark (g, "BASSLINE", linkX, 7, 10, colour::legend, 1.15f, true);
}

void PanelView::drawTransportText (const Canvas& c, double t)
{
    if (c.shell)
        return;
    auto& g = c.g;
    const auto tr = transport();
    const auto s = panel::transportState (tr);
    const juce::String word = s == panel::RunState::playing ? "PLAYING" : s == panel::RunState::paused ? "PAUSED"
                            : s == panel::RunState::stopped ? "STOPPED" : "WAITING";
    const auto wordColour = s == panel::RunState::playing ? colour::red : s == panel::RunState::paused ? colour::ember
                                                                                                       : colour::legend;
    label (g, word, 276, 42, 11, wordColour, Align::left);
    label (g, tr.source == panel::Source::host ? juce::String::fromUTF8 ("HOST TRANSPORT \xc2\xb7 OBSERVED")
                                              : juce::String::fromUTF8 ("COMPANION TRANSPORT \xc2\xb7 OWN KEYS"),
          276, 53, 6.5f, colour::dim);
    const auto conf = panel::confirmation (tr, t);
    const auto cc = conf.level == panel::Level::confirmed ? colour::green : conf.level == panel::Level::none ? colour::dim
                                                                                                             : colour::amber;
    // a long report goes on two lines at its " · " rather than being cut
    const auto sep = juce::String::fromUTF8 (" \xc2\xb7 ");
    const int at = conf.text.indexOf (sep);
    const bool wrap = at > 0 && draw::measure (conf.text, (float) panel::minTextPx, Face::db) > statusW;
    label (g, wrap ? conf.text.substring (0, at) + juce::String::fromUTF8 (" \xc2\xb7") : conf.text, 276, 63, 6.5f, cc,
          Align::left, statusW);
    if (wrap)
        label (g, conf.text.substring (at + sep.length()), 276, 72, 6.5f, cc, Align::left, statusW);
}

void PanelView::drawDisplay (const Canvas& c, double t)
{
    if (c.shell)
        return;
    const auto play = proc.playState();
    juce::String kind = play.hostTempo ? "hosttempo" : "tempo";
    auto str = panel::tempoDisplay (play.bpm);
    if (mode == panel::Mode::keys && t - display.at < displayMs)
    {
        str = display.text;
        kind = "keys";
    }
    else if (mode != panel::Mode::none && mode != panel::Mode::shift)
    {
        str = panel::modeDisplay (mode, view());
        kind = mode == panel::Mode::bank ? "bank" : mode == panel::Mode::ptn ? "pattern" : mode == panel::Mode::transp
                                                                                             ? "transpose"
                                                                                         : mode == panel::Mode::last ? "len"
                                                                                                                      : "keys";
    }
    else if (t - display.at < displayMs)
    {
        str = display.text;
        kind = display.kind;
    }
    draw::sevenSegment (c.g, 462, 30, 17, 30, str, colour::red);
    if (kind == "tempo")
        c.hit ("tempo", 455, 24, 84, 44);
    label (c.g, panel::displayCaption (kind), 497, 76, 6.5f, colour::dim, Align::centre);
}

void PanelView::drawEncoders (const Canvas& c)
{
    const auto& s = pattern().steps[(size_t) proc.patterns().selected()];
    draw::dome (c, "enc-gate", encX, 46, 14, (float) (s.gate - config::minGate) / (float) (config::tieGate - config::minGate),
                "SELECT/GATE", s.gate >= config::tieGate ? juce::String ("TIE") : juce::String (s.gate) + "%");
    draw::dome (c, "enc-note", encX + encPitch, 46, 14, (float) s.note / 127.0f, "BACK/NOTE", panel::noteName (s.note));
}

void PanelView::drawStepInfo (const Canvas& c)
{
    if (c.shell)
        return;
    auto& g = c.g;
    const float x = infoX;
    const int sel = proc.patterns().selected();
    const auto& s = pattern().steps[(size_t) sel];
    const auto gate = s.gate >= config::tieGate ? juce::String ("TIE") : "GATE " + juce::String (s.gate) + "%";
    label (g, "STEP " + twoDigits (sel + 1) + "  " + (s.on ? "ON" : "off") + "  " + panel::noteName (s.note) + "  " + gate, x,
          30, 7.5f, colour::white, Align::left, infoW);
    const int tp = proc.paramInt (params::transpose);
    const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
    label (g, "SLOT " + juce::String (proc.currentSlot() + 1) + dot + "LEN " + juce::String (pattern().length) + dot + "TRANSP "
                 + (tp > 0 ? "+" : "") + juce::String (tp),
          x, 44, 6.5f, colour::legend, Align::left, infoW);
    // FOLLOW and SEQ are click toggles (their SHIFT keys became the DB-01's own legends)
    const bool follow = proc.paramBool (params::follow), seq = proc.paramBool (params::seq);
    const float fw = label (g, follow ? "FOLLOW ON" : "FOLLOW OFF", x, 57, 6.5f, follow ? colour::white : colour::legend);
    c.hit ("follow", x - 2, 48, fw + 4, 12);
    const float sx = x + fw + 14;
    const bool running = proc.playState().running;
    const float sw = label (g, ! seq ? "SEQUENCER OFF" : running ? "SEQUENCER PLAYING" : "SEQUENCER READY", sx, 57, 6.5f,
                           seq && running ? colour::green : colour::dim, Align::left, x + infoW - sx);
    c.hit ("seq", sx - 2, 48, sw + 4, 12);
}

void PanelView::drawKeyRow (const Canvas& c, double t)
{
    const auto l = panel::lamps (transport());
    const float blink = (int) std::floor (t / blinkMs) % 2 ? 1.0f : 0.25f;
    draw::roundKey (c, "shift", keyCentre (0), keyRowY, "shift", "", mode != panel::Mode::none ? 1.0f : 0.0f, colour::amber,
                    pressed ("shift", t));
    draw::roundKey (c, "play", keyCentre (1), keyRowY, "play", "",
                    l.play == panel::Lamp::red ? 1.0f : l.play == panel::Lamp::blink ? blink * 0.8f : 0.0f, colour::coral,
                    pressed ("play", t));
    draw::roundKey (c, "stop", keyCentre (2), keyRowY, "stop", "",
                    l.stop == panel::Lamp::red ? 1.0f : l.stop == panel::Lamp::dim ? 0.35f : 0.0f, colour::coral,
                    pressed ("stop", t));
    draw::roundKey (c, "cont", keyCentre (3), keyRowY, "cont", "", 0, colour::red, pressed ("cont", t));
    draw::roundKey (c, "barleft", keyCentre (12), keyRowY, "left", "", 0, colour::red, pressed ("barleft", t));
    draw::roundKey (c, "barright", keyCentre (13), keyRowY, "right", "", 0, colour::red, pressed ("barright", t));
    draw::roundKey (c, "octdown", keyCentre (14), keyRowY, "", "-1 OCT", 0, colour::red, pressed ("octdown", t));
    draw::roundKey (c, "octup", keyCentre (15), keyRowY, "", "+1 OCT", 0, colour::red, pressed ("octup", t));
    if (c.shell)
    {
        label (c.g, "BAR", (keyCentre (12) + keyCentre (13)) / 2, 106, 6.5f, colour::legend, Align::centre);
        return;
    }
    // bar LEDs: the page shown (lit) and the bar playing (blinks, like the DB-01's BAR keys)
    const auto play = proc.playState();
    const int playingPage = play.position >= 0 ? play.position / panel::stepKeys : -1;
    const int pages = (pattern().length + panel::stepKeys - 1) / panel::stepKeys;
    for (int p = 0; p < config::pages; ++p)
    {
        const float x = keyCentre (5) + (float) p * 22;
        const float on = p == viewPage() ? 1.0f : p == playingPage && play.running ? blink : p < pages ? 0.15f : 0.0f;
        draw::led (c.g, x, 86, draw::ledRadius, colour::red, on);
        label (c.g, juce::String (p + 1), x, 99, 6.5f, p < pages ? colour::legend : colour::faint, Align::centre);
        c.hit ("bar", x - 9, 80, 18, 20, p);
    }
}

void PanelView::drawStepKeys (const Canvas& c, double t)
{
    auto& g = c.g;
    const bool picking = mode != panel::Mode::none;
    const auto lights = panel::modeLights (mode, view());
    const int first = viewPage() * panel::stepKeys;
    for (int k = 0; k < panel::stepKeys; ++k)
    {
        const float cx = keyCentre (k), bx = cx - bezel / 2, by = keyY + 6;
        const bool beat = k % 4 == 0;
        if (c.shell)
        {
            // beat keys (1, 5, 9, 13) solid white, the rest black with a thin white outline
            g.setColour (beat ? colour::white : colour::black);
            g.fillRoundedRectangle (bx, by, bezel, bezel, 2);
            g.setColour (beat ? colour::rgba (0, 0, 0, 0.35f) : colour::white);
            g.drawRoundedRectangle (bx + 0.4f, by + 0.4f, bezel - 0.8f, bezel - 0.8f, 2, 0.8f);
            continue;
        }
        const auto cl = cell (k);
        const bool inLen = first + k < pattern().length;
        const float press = pressed ("key" + juce::String (k), t) ? 1.0f : 0.0f;
        const float heat = picking ? lights[(size_t) k] : stepHeat (k);
        // The running step must read at a glance across the room: a wider pure-red glow plus a ring on its bezel.
        const bool head = ! picking && k == positionOnPage();
        if (head)
            draw::glow (g, cx, by + bezel / 2, 34, colour::red, 1.0f);
        else if (heat > 0)
            draw::glow (g, cx, by + bezel / 2, 22, colour::coralGlow, heat * 0.8f);
        const float r = capR - press * 0.6f;
        const auto hot = colour::mix (colour::coral, colour::white, 0.55f);
        draw::radial (g, cx - 3, by + bezel / 2 - 4 + press, r * 1.5f,
                      { { 0.0f, heat > 0 ? colour::mix (colour::capOff, hot, heat) : colour::rgba (0.80f, 0.80f, 0.82f) },
                        { 0.6f, heat > 0 ? colour::mix (colour::capOff, colour::coral, heat) : colour::capOff },
                        { 1.0f, heat > 0 ? colour::mix (colour::capOffEdge, colour::rgba (0.62f, 0.12f, 0.08f), heat)
                                         : colour::capOffEdge } });
        draw::fillCircle (g, cx, by + bezel / 2 + press, r);
        if (! inLen && ! picking)
        {
            g.setColour (colour::rgba (0, 0, 0, 0.5f));
            g.fillRoundedRectangle (bx, by, bezel, bezel, 2);
        }
        if (head)
        {
            g.setColour (colour::red);
            g.drawRoundedRectangle (bx - 1.2f, by - 1.2f, bezel + 2.4f, bezel + 2.4f, 3, 2.4f);
        }
        label (g, juce::String (first + k + 1), bx + 1.5f, by + 8.5f, 6.5f, beat ? colour::rgba (0.3f, 0.3f, 0.32f) : colour::legend);
        // gate bar along the bezel's bottom edge; TIE = full width plus a link to the next key
        g.setColour (cl.on ? colour::rgba (0.85f, 0.12f, 0.08f) : colour::rgba (0.35f, 0.35f, 0.37f));
        g.fillRect (bx + 3, by + bezel - 3.5f, (bezel - 6) * (float) std::min (cl.gate, config::tieGate) / (float) config::tieGate,
                    1.6f);
        if (cl.gate >= config::tieGate && cl.on)
        {
            g.setColour (colour::amber);
            g.drawLine (bx + bezel - 2, by + bezel - 2.6f, bx + keyPitch + 2, by + bezel - 2.6f, 1.2f);
        }
        if (k == selectedOnPage() && ! picking)
        {
            g.setColour (colour::amber.withAlpha (0.8f));
            g.drawRoundedRectangle (bx - 1.5f, by - 1.5f, bezel + 3, bezel + 3, 3, 1.0f);
        }
        drawKeyLegend (g, k, cx, by + bezel, cl.on && inLen);
        c.hit ("key", bx, by, bezel, bezel, k);
    }
}

// Under a step key: its note name and, dimmed, the DB-01's SHIFT legend. On the SHIFT layer the note names give way
// to the legends, two-word ones on two lines, so none has to be cut there.
void PanelView::drawKeyLegend (juce::Graphics& g, int k, float cx, float y, bool lit)
{
    const auto& key = panel::shiftKeys()[(size_t) k];
    const juce::String legend (key.label);
    if (mode != panel::Mode::shift)
    {
        label (g, panel::noteName (cell (k).note), cx, y + 9, 7, lit ? colour::white : colour::dim, Align::centre);
        label (g, legend, cx, y + 18.5f, 6.5f, colour::dim, Align::centre, keyPitch - 1);
        return;
    }
    const auto col = key.kind == panel::ShiftKind::none ? colour::faint : colour::amber;
    const int space = legend.indexOfChar (' ');
    if (space > 0)
        label (g, legend.substring (0, space), cx, y + 9, 6.5f, col, Align::centre, keyPitch - 1);
    label (g, space > 0 ? legend.substring (space + 1) : legend, cx, y + 18.5f, 6.5f, col, Align::centre,
          keyPitch - 1);
}

void PanelView::drawRight (const Canvas& c, double t)
{
    const bool autoPc = proc.paramBool (params::autoPc);
    const float mod = proc.paramFloat (params::mod);
    const int bend = proc.paramInt (params::bend);
    draw::roundKey (c, "sendpc", 1002, 37, "", "SEND", 0, colour::red, pressed ("sendpc", t));
    draw::roundKey (c, "autopc", 1036, 37, "", "AUTO", autoPc ? 1.0f : 0.0f, colour::amber, pressed ("autopc", t));
    draw::roundKey (c, "panic", 1070, 37, "", "PANIC", 0, colour::red, pressed ("panic", t));
    const auto modText = std::abs (mod - std::round (mod)) < 1.0e-3f ? juce::String ((int) std::lround (mod)) : juce::String (mod, 1);
    draw::dome (c, "mod", 954, 104, 16, mod / 127.0f, "MOD", juce::String::fromUTF8 ("CC1+33 \xc2\xb7 ") + modText);
    draw::dome (c, "bend", 1014, 104, 16, (float) (bend + 8192) / 16383.0f, "BEND", "PITCH BEND");
    if (c.shell)
    {
        label (c.g, "DB-01 PATTERN", 926, 22, 7.5f, colour::legend, Align::left);
        return;
    }
    draw::sevenSegment (c.g, 934, 36, 10, 18, panel::patternDisplay (proc.paramInt (params::bank), proc.paramInt (params::pattern)),
                        colour::red);
    c.hit ("ptnseg", 926, 26, 66, 34);
    for (int b = 0; b < config::banks; ++b)
        draw::rectKey (c, "bankbtn", bankX + (float) b * bankPitch, bankY, bankW, bankH,
                       juce::String::charToString ((juce::juce_wchar) ('A' + b)), b == proc.paramInt (params::bank),
                       colour::red, pressed ("bankbtn" + juce::String (b), t), b);
}

// The shared SYNC/transport strip (same place, order and colours on every Avocado device).
void PanelView::drawStrip (const Canvas& c, double t)
{
    const float x = stripX, w = stripW;
    auto& g = c.g;
    if (c.shell)
    {
        label (g, "BPM", x + w, 29, 6.5f, colour::dim, Align::right);
        label (g, "BAR.BEAT", x, 102, 6.5f, colour::dim, Align::left);
        return;
    }
    const auto play = proc.playState();
    const auto l = panel::lamps (transport());
    const float lamp = l.play == panel::Lamp::red ? 1.0f
                     : l.play == panel::Lamp::blink ? ((int) std::floor (t / blinkMs) % 2 ? 0.8f : 0.2f)
                                                    : 0.0f;
    draw::led (g, x + 6, 21, 5, l.play == panel::Lamp::blink ? colour::ember : colour::red, lamp);
    label (g, juce::String (play.bpm, 2), x + 16, 29, 18, colour::white, Align::left, w - 36);
    const float half = (w - 4) / 2;
    draw::rectKey (c, "clock", x, 38, half, syncH, "SYNC CLK", proc.paramBool (params::clock), colour::green, pressed ("clock", t));
    draw::rectKey (c, "seq", x + half + 4, 38, half, syncH, "SYNC RUN", proc.paramBool (params::seq), colour::green,
                   pressed ("seq", t));
    const bool pending = proc.resyncPending();
    draw::rectKey (c, "realign", x, 60, w - perfW - 4, syncH, pending ? "NEXT BAR" : "RESYNC", pending, colour::amber,
                   pressed ("realign", t));
    draw::rectKey (c, "perf", x + w - perfW, 60, perfW, syncH, "PERF", false, colour::amber, pressed ("perf", t));
    label (g, panel::barBeat (play.songTime, play.numerator, play.denominator), x + w, 103, 16,
          play.running ? colour::red : colour::legend, Align::right);
    drawUnitState (g, panel::unitState (transport(), t), x, 112, w, 22);
}

void PanelView::drawUnitState (juce::Graphics& g, const panel::UnitState& u, float x, float y, float w, float h)
{
    const auto col = colour::tone (u.tone);
    const juce::Rectangle<float> pill (x + 0.5f, y + 0.5f, w - 1, h - 1);
    g.setColour (col);
    if (u.hollow)
        g.drawRoundedRectangle (pill, 4, 1.5f);
    else
        g.fillRoundedRectangle (pill, 4);
    label (g, u.word, x + w / 2, y + h / 2 + 4.5f, 10, u.hollow ? col : colour::black, Align::centre, w - 8);
    label (g, u.caption, x + w / 2, y + h + 14, 6.5f, colour::dim, Align::centre, w);
}

// Not connected: grey wash over the whole face (controls stay live) and the cause on the wordmark.
void PanelView::drawLink (juce::Graphics& g, const panel::Link& status)
{
    if (status.connected)
        return;
    g.setColour (colour::grey.withAlpha (linkDim));
    g.fillRect (0.0f, 0.0f, width, height);
    g.setColour (colour::black.withAlpha (0.85f));
    g.fillRoundedRectangle (linkX - linkW / 2, linkY, linkW, linkH, linkH / 2);
    label (g, juce::String::fromUTF8 ("NOT CONNECTED  \xc2\xb7  ") + status.reason, linkX, linkY + linkH / 2 + 4, 10,
          colour::amber, Align::centre, linkW - 12);
}

// ================================================================== input

juce::Point<float> PanelView::toPanel (juce::Point<float> p) const
{
    return { (p.x - offsetX) / scale, (p.y - offsetY) / scale };
}

const draw::Hit* PanelView::findHit (juce::Point<float> p) const
{
    const auto v = toPanel (p);
    for (auto it = hits.rbegin(); it != hits.rend(); ++it)
        if (it->area.contains (v))
            return &*it;
    return nullptr;
}

void PanelView::mouseDown (const juce::MouseEvent& e)
{
    drag.reset();
    grabKeyboardFocus();
    if (const auto* h = findHit (e.position))
    {
        const auto hit = *h; // click() may repaint and rebuild the hit list
        click (hit, e);
        repaint();
    }
}

void PanelView::click (const draw::Hit& h, const juce::MouseEvent& e)
{
    const double t = juce::Time::getMillisecondCounterHiRes();
    const auto& id = h.id;
    const auto mods = e.mods;
    if (mods.isShiftDown() && id == "key" && mode == panel::Mode::none)
        mode = panel::Mode::shift;
    pressAt[id == "key" || id == "bankbtn" ? id + juce::String (h.arg) : id] = t;
    const int slot = proc.currentSlot();

    if (id == "key" && mode == panel::Mode::keys)
    {
        if (h.arg <= panel::octave)
        {
            drag = Drag { "piano", h.arg };
            drag->start = kbBase + h.arg;
            playKey (drag->start, true);
        }
    }
    else if (id == "key")
    {
        if (mode != panel::Mode::none)
            pressStepKey (h.arg);
        else if (mods.isAltDown())
            proc.patterns().select (viewPage() * panel::stepKeys + h.arg);
        else
            pressKey (h.arg, e.position.y, mods.isCommandDown());
    }
    else if (id == "play" || id == "stop" || id == "cont")
        transportPress (id);
    else if (id == "shift")
    {
        if (mode == panel::Mode::keys)
            setKeyboardMode (false);
        else
            mode = mode != panel::Mode::none ? panel::Mode::none : panel::Mode::shift;
    }
    else if ((id == "barleft" || id == "barright") && mode == panel::Mode::shift)
        proc.patterns().rotate (slot, id == "barleft" ? -1 : 1); // SHIFT + BAR = rotate the pattern
    else if (id == "barleft" || id == "barright")
        proc.setParam (params::page, (float) juce::jlimit (1, config::pages, proc.paramInt (params::page) + (id == "barleft" ? -1 : 1)));
    else if ((id == "octdown" || id == "octup") && mode == panel::Mode::keys)
        shiftKeyboard (id == "octup" ? panel::octave : -panel::octave);
    else if ((id == "octdown" || id == "octup") && mode == panel::Mode::transp)
        proc.setParam (params::transpose, (float) juce::jlimit (-panel::transposeRange, panel::transposeRange,
                                                                proc.paramInt (params::transpose) + (id == "octup" ? 12 : -12)));
    else if ((id == "octdown" || id == "octup") && mode == panel::Mode::shift)
        proc.setParam (params::slot, (float) juce::jlimit (1, config::slots, slot + 1 + (id == "octup" ? 1 : -1)));
    else if (id == "octdown" || id == "octup")
        proc.patterns().shiftOctave (slot, id == "octup" ? 1 : -1);
    else if (id == "clock" || id == "seq" || id == "follow" || id == "autopc")
    {
        const char* param = id == "clock" ? params::clock : id == "seq" ? params::seq : id == "follow" ? params::follow : params::autoPc;
        proc.setParam (param, proc.paramBool (param) ? 0.0f : 1.0f);
    }
    else if (id == "realign")
        proc.resync();
    else if (id == "perf" && onPerf)
        onPerf();
    else if (id == "bankbtn")
        proc.setParam (params::bank, (float) h.arg);
    else if (id == "bar")
        proc.setParam (params::page, (float) h.arg + 1);
    else if (id == "sendpc")
        proc.send (midibytes::patternSelect (proc.paramInt (params::channel), proc.paramInt (params::bank),
                                             proc.paramInt (params::pattern)));
    else if (id == "panic")
        proc.send (midibytes::panic (proc.paramInt (params::channel)));
    else if (id == "route" && onRoute)
        onRoute (e.getPosition());
    else if (id == "chdown" || id == "chup")
    {
        proc.releaseHeldNote();
        proc.releaseKeyboard();
        proc.setParam (params::channel, (float) juce::jlimit (1, 16, proc.paramInt (params::channel) + (id == "chup" ? 1 : -1)));
    }
    else if (encoders().count (id) > 0)
        drag = Drag { id, 0, e.position.y, 0, 0, encoderValue (id) };
}

void PanelView::pressStepKey (int k)
{
    const auto action = panel::stepKeyAction (mode, k, view());
    using K = panel::KeyAction::Kind;
    switch (action.kind)
    {
        case K::enterMode: mode = action.mode; return;
        case K::setLength: proc.patterns().setLength (proc.currentSlot(), action.value); break;
        case K::setTranspose: proc.setParam (params::transpose, (float) action.value); break;
        case K::setBank: proc.setParam (params::bank, (float) action.value); break;
        case K::setPattern: proc.setParam (params::pattern, (float) action.value); break;
        case K::act: runAction (action.action); break;
        case K::toggle: proc.patterns().toggle (proc.currentSlot(), viewPage() * panel::stepKeys + action.value); break;
        case K::nothing: break;
    }
    mode = panel::Mode::none;
}

void PanelView::runAction (const juce::String& action)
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
void PanelView::pressKey (int k, float y, bool gateMode)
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
    drag = d;
}

void PanelView::transportPress (const juce::String& id)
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

int PanelView::encoderValue (const juce::String& id) const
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

void PanelView::setEncoder (const juce::String& id, int value)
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

void PanelView::editStepNote (int k, int note)
{
    proc.patterns().setNote (proc.currentSlot(), viewPage() * panel::stepKeys + k, note);
}

void PanelView::editStepGate (int k, int gate)
{
    proc.patterns().setGate (proc.currentSlot(), viewPage() * panel::stepKeys + k, gate);
}

void PanelView::mouseDrag (const juce::MouseEvent& e)
{
    if (! drag.has_value() || drag->id == "piano")
        return;
    const float dy = (drag->y - e.position.y) / scale;
    if (drag->id != "key")
    {
        const auto& enc = encoders().at (drag->id);
        setEncoder (drag->id, drag->start + (int) std::lround (dy / encoderDragPx) * enc.step);
        return;
    }
    if (! drag->moved && std::abs (dy) < dragStartPx)
        return;
    drag->moved = true;
    const int value = drag->gateMode ? juce::jlimit (config::minGate, config::tieGate, drag->startGate + (int) std::lround (dy))
                                     : juce::jlimit (0, 127, drag->startNote + (int) std::lround (dy / pxPerSemitone));
    if (value == drag->last)
        return;
    drag->last = value;
    if (drag->gateMode)
    {
        editStepGate (drag->key, value);
        show ("gate", panel::gateDisplay (value));
    }
    else
    {
        editStepNote (drag->key, value);
        proc.holdNote (value);
        show ("note", panel::noteDisplay (value));
    }
}

void PanelView::mouseUp (const juce::MouseEvent&)
{
    if (! drag.has_value())
        return;
    if (drag->id == "piano")
        playKey (drag->start, false);
    else if (drag->id == "bend")
        proc.setParam (params::bend, 0.0f); // bend springs back like a wheel
    else if (drag->id == "key")
    {
        proc.releaseHeldNote();
        if (! drag->moved && ! drag->added && drag->wasSelected)
            proc.patterns().toggle (proc.currentSlot(), viewPage() * panel::stepKeys + drag->key);
    }
    drag.reset();
    repaint();
}

void PanelView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto* h = findHit (e.position);
    if (h == nullptr || std::abs (wheel.deltaY) < 1.0e-6f)
        return;
    const int dir = wheel.deltaY > 0 ? 1 : -1;
    if (h->id == "ptnseg")
        proc.setParam (params::pattern, (float) juce::jlimit (0, config::patternsPerBank - 1, proc.paramInt (params::pattern) + dir));
    else if (encoders().count (h->id) > 0)
        setEncoder (h->id, encoderValue (h->id) + dir * encoders().at (h->id).step * (e.mods.isShiftDown() ? 10 : 1));
    else if (h->id == "key" && mode == panel::Mode::none)
    {
        const auto c = cell (h->arg);
        if (e.mods.isCommandDown())
            editStepGate (h->arg, juce::jlimit (config::minGate, config::tieGate, c.gate + dir * 5));
        else
            editStepNote (h->arg, juce::jlimit (0, 127, c.note + dir));
    }
    repaint();
}

// Keyboard mode, like the DB-01's SHIFT + PLAY: the computer keyboard (Live's layout) and the step keys as a
// one-octave piano play the DB-01 directly. Shift + Enter toggles it, Esc leaves it.
void PanelView::setKeyboardMode (bool on)
{
    if (! on && mode == panel::Mode::keys)
    {
        proc.releaseKeyboard();
        held.clear();
        typed.clear();
    }
    mode = on ? panel::Mode::keys : panel::Mode::none;
}

void PanelView::playKey (int note, bool on)
{
    if (note < 0 || note > 127)
        return;
    proc.keyboardNote (note, on);
    if (on)
    {
        held.addIfNotAlreadyThere (note);
        show ("keys", panel::noteDisplay (note));
    }
    else
        held.removeFirstMatchingValue (note);
}

void PanelView::shiftKeyboard (int by)
{
    kbBase = juce::jlimit (0, 127 - panel::octave, kbBase + by);
    show ("keys", panel::noteDisplay (kbBase));
}

bool PanelView::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (key.getKeyCode() == juce::KeyPress::returnKey && mods.isShiftDown())
        setKeyboardMode (mode != panel::Mode::keys);
    else if (mode == panel::Mode::keys)
    {
        const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
        if (key.getKeyCode() == juce::KeyPress::escapeKey)
            setKeyboardMode (false);
        else if (ch == 'z' || ch == 'x')
            shiftKeyboard (ch == 'x' ? panel::octave : -panel::octave);
        else if (const auto semitone = panel::keyboardSemitone (ch); semitone.has_value() && typed.count (key.getKeyCode()) == 0)
        {
            typed[key.getKeyCode()] = kbBase + *semitone;
            playKey (kbBase + *semitone, true);
        }
        else
            return false;
    }
    else if (mode == panel::Mode::shift
             && (key.getKeyCode() == juce::KeyPress::leftKey || key.getKeyCode() == juce::KeyPress::rightKey))
    {
        const bool left = key.getKeyCode() == juce::KeyPress::leftKey;
        proc.patterns().rotate (proc.currentSlot(), left ? -1 : 1);
        pressAt[left ? "barleft" : "barright"] = juce::Time::getMillisecondCounterHiRes();
    }
    else
        return false;
    repaint();
    return true;
}

bool PanelView::keyStateChanged (bool isKeyDown)
{
    if (isKeyDown || typed.empty())
        return false;
    for (auto it = typed.begin(); it != typed.end();)
        if (! juce::KeyPress::isKeyCurrentlyDown (it->first))
        {
            playKey (it->second, false);
            it = typed.erase (it);
        }
        else
            ++it;
    repaint();
    return true;
}

// The computer's Shift key acts as the DB-01's SHIFT: held = SHIFT layer, released = off.
void PanelView::modifierKeysChanged (const juce::ModifierKeys& mods)
{
    shiftHeld = mods.isShiftDown();
    if (shiftHeld && mode == panel::Mode::none)
        mode = panel::Mode::shift;
    else if (! shiftHeld && mode == panel::Mode::shift)
        mode = panel::Mode::none;
    repaint();
}
} // namespace db01
