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
    constexpr double blinkMs = 400, flashMs = 160;
    constexpr float encX = 576, encPitch = 66, infoX = 686, infoW = 226, statusW = 178;
    constexpr float keyX = 270, keyPitch = 40, keyY = 104, keyRowY = 88, bezel = 32, capR = 10.5f;
    constexpr float rules[] = { 264, 916, 1128 };
    constexpr float stripX = 1136, stripW = 116, syncH = 18, perfW = 40;
    constexpr float noteLinkH = 15;   // NOTE LINK key under the SYNC rows
    constexpr float bankX = 926, bankY = 62, bankW = 20, bankH = 16, bankPitch = 23;
    constexpr float pcKeyX = 1046, pcKeyW = 62;
    constexpr float linkDim = 0.45f, linkX = 760, linkY = 3, linkW = 290, linkH = 19;
    constexpr float statusRight = 252, activityX = 198, activityPitch = 23;   // left column: its right edge, the NOTE/CLK/RUN lamps
    constexpr float statusY0 = 76, statusPitch = 10;                           // IFACE / PORT / OUT / IN rows
    constexpr std::array<float, 3> modeKeyW { 60, 60, 60 };                    // INTERNAL / EXTERNAL / CLOCK keys
    constexpr double activityMs = 1000;   // the lamps fade for this long, so frames keep coming
    constexpr float shellDensityBase = 2.0f;

    // The main bar is lettered only in the DB-01's own face; characters it has no glyph for fall back to sans.
    float label (juce::Graphics& g, const juce::String& str, float x, float y, float size, juce::Colour c,
                Align align = Align::left, float maxW = 0.0f)
    {
        return draw::text (g, str, x, y, size, c, align, Face::db, maxW);
    }

    float keyCentre (int k) { return keyX + (float) k * keyPitch + keyPitch / 2; }

} // namespace

PanelView::PanelView (PluginProcessor& processor) : proc (processor), control (processor)
{
    setWantsKeyboardFocus (true);
    setOpaque (false);
    control.onPerf = [this] {
        if (onPerf)
            onPerf();
    };
    control.onMonitor = [this] {
        if (onMonitor)
            onMonitor();
    };
    lastSent = proc.playState().sent;
    scanPorts();
    startTimer (frameMs);
}

PanelView::~PanelView() = default;

// ================================================================== state the face shows

panel::Link PanelView::link (double t) const
{
    return PanelControl::link (proc, linkFacts, t);
}

PanelView::PerfFields PanelView::perfFields() const
{
    const double t = juce::Time::getMillisecondCounterHiRes();
    const auto play = proc.playState();
    const auto tr = control.transport();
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
    f.page = control.viewPage() + 1;
    f.pages = control.pages();
    for (int k = 0; k < panel::stepKeys; ++k)
        f.heat[(size_t) k] = control.stepHeat (k);
    return f;
}

// ================================================================== timing

void PanelView::scanPorts()
{
    linkFacts = PanelControl::scanLinkFacts (proc);
}

bool PanelView::animating (double t) const
{
    return t - outAt < activityMs || t - inAt < activityMs || control.animating (t);
}

juce::String PanelView::frameKey (double t) const
{
    const auto play = proc.playState();
    const auto tr = control.transport();
    const auto s = panel::transportState (tr);
    const bool blinks = s == panel::RunState::paused || (s == panel::RunState::playing && play.position >= 0);
    const auto status = proc.directStatus();
    const auto ret = proc.returnPath().snapshot();
    juce::String key;
    key << (int) s << "|" << (blinks ? (int) std::floor (t / blinkMs) % 2 : -1) << "|" << play.position << "|"
        << panel::barBeat (play.songTime, play.numerator, play.denominator) << "|" << juce::String (play.bpm, 2) << "|"
        << (int) play.hostTempo << (int) play.armed << "|" << (int) proc.resyncPending() << (int) proc.patternSendQueued() << "|"
        << panel::confirmation (tr, t).text << "|" << link (t).reason << "|" << control.display (t).first << "|"
        << (int) proc.controlMode() << "|" << (int) proc.paramBool (params::smart) << "|"
        << (control.suggestion (t).has_value() ? (int) *control.suggestion (t) : -1) << "|"
        << proc.midiLog().activity (MidiLog::Dir::out).last << "|" << proc.midiLog().activity (MidiLog::Dir::in).last << "|"
        << control.warningText (t) << "|" << control.stateKey() << "|" << (int) status.isOpen << status.deviceName << "|" << ret.inputName << "|" << ret.last << "|"
        << (int) (ret.clockBpm > 0 && t - ret.clockAt < panel::returnFreshMs * 4) << "|" << control.pattern().length;
    for (const auto* id : { params::page, params::follow, params::seq, params::clock, params::transpose, params::channel,
                            params::bank, params::pattern, params::autoPc, params::pcBar, params::bend, params::tempo })
        key << "|" << proc.paramFloat (id);
    key << "|" << proc.paramFloat (params::mod) << "|" << (int) proc.output() << proc.outputPortName();
    return key;
}

void PanelView::timerCallback()
{
    const double t = juce::Time::getMillisecondCounterHiRes();
    proc.midiLog().drain(); // keeps the rings empty, so the MON window opens on recent traffic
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

    // a parameter changed from anywhere (click, automation, a controller, AVO ROUTE): show it on the display
    control.watchParams();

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
    draw::roundKey (c, "chdown", 34, 116, "left", "", 0, colour::amber, control.pressed ("chdown", t));
    draw::roundKey (c, "chup", 66, 116, "right", "", 0, colour::amber, control.pressed ("chup", t));
    draw::roundKey (c, "route", 92, 116, "", "ROUTE", 0, colour::amber, control.pressed ("route", t));
    auto& g = c.g;
    if (c.shell)
    {
        draw::wordmark (g, "DB-01", 13, 9, 12, colour::white, 1.45f);
        label (g, juce::String::fromUTF8 ("BASSLINE  \xc2\xb7  ERICA SYNTHS"), 12, 32, 6.5f, colour::dim);
        label (g, "CONTROL MODE", statusRight, 32, 6.5f, colour::dim, Align::right);
        float x = 12;
        for (int i = 0; i < 3; ++i) // the direction of each mode, printed under its key
        {
            label (g, panel::controlModeArrow ((panel::ControlMode) i), x + modeKeyW[(size_t) i] / 2, 58, 6.5f, colour::dim,
                  Align::centre, modeKeyW[(size_t) i] + 2);
            x += modeKeyW[(size_t) i] + 3;
        }
        for (size_t i = 0; i < 3; ++i)
            label (g, std::array<const char*, 3> { "NOTE", "CLK", "RUN" }[i], activityX + (float) i * activityPitch, 92, 6.5f,
                  colour::dim, Align::centre);
        label (g, "CH", 12, 119, 7, colour::dim, Align::left);
        label (g, juce::String::fromUTF8 ("\xe2\x86\x95 NOTE \xc2\xb7 \xe2\x8c\x98\xe2\x86\x95 GATE \xc2\xb7 \xe2\x8c\x98 WHEEL OCT \xc2\xb7 \xe2\x87\xa7 KEY LEGEND"), 12, 154,
              6.5f, colour::dim, Align::left, rules[0] - 18);
        return;
    }
    drawControlMode (c, t);
    drawStatusRows (g, t);
    label (g, juce::String (proc.paramInt (params::channel)), 50, 119, 9, colour::white, Align::centre);
}

// CONTROL MODE: what the companion is set to do, never what the unit is in. The line under the keys is the
// reminder for that mode; SMART only proposes a mode from the MIDI seen and waits for a click.
void PanelView::drawControlMode (const Canvas& c, double t)
{
    auto& g = c.g;
    const auto mode = proc.controlMode();
    float x = 12;
    for (int i = 0; i < 3; ++i)
    {
        const auto m = (panel::ControlMode) i;
        draw::rectKey (c, "ctl", x, 37, modeKeyW[(size_t) i], 13, panel::controlModeName (m), m == mode, colour::amber,
                       control.pressed ("ctl", t) && m == mode, i);
        x += modeKeyW[(size_t) i] + 3;
    }
    draw::rectKey (c, "smart", x, 37, statusRight - x, 13, "SMART", proc.paramBool (params::smart), colour::green,
                   control.pressed ("smart", t));
    // the mode's reminder; a fresh warning takes its line for a moment
    if (const auto warning = control.warningText (t); warning.isNotEmpty())
        label (g, warning, 12, 67, 6.5f, colour::amber, Align::left, statusRight - 12);
    else
        label (g, panel::controlModeLine (mode), 12, 67, 6.5f, mode == panel::ControlMode::external ? colour::amber : colour::legend,
              Align::left, statusRight - 12);

    if (const auto suggested = control.suggestion (t); suggested.has_value())
    {
        const juce::String text = juce::String::fromUTF8 ("SMART \xe2\x86\x92 ") + panel::controlModeName (*suggested)
                                  + juce::String::fromUTF8 ("  \xc2\xb7  ") + panel::smartReason (*suggested)
                                  + juce::String::fromUTF8 ("  \xc2\xb7  CLICK TO SWITCH");
        c.hit ("suggest", 12, 131, statusRight - 12, 12, (int) *suggested);
        label (g, text, 12, 140, 6.5f, colour::amber, Align::left, statusRight - 12);
    }
    else if (proc.paramBool (params::smart))
        label (g, "SMART  \xc2\xb7  this mode fits the MIDI seen", 12, 140, 6.5f, colour::dim, Align::left, statusRight - 12);
}

// Four separate facts, never merged: the interface exists, the port is open, MIDI left us, MIDI reached us. None of
// them says what the DB-01 is doing; that is the return pill in the strip, and only when something was heard.
void PanelView::drawStatusRows (juce::Graphics& g, double t)
{
    const auto ret = proc.returnPath().snapshot();
    const auto iface = proc.returnInputName();
    const auto outAct = proc.midiLog().activity (MidiLog::Dir::out);
    const auto inAct = proc.midiLog().activity (MidiLog::Dir::in);
    const auto ok = colour::green, bad = colour::red, idle = colour::faint;
    const juce::String chText = juce::String::fromUTF8 (" \xc2\xb7 Ch ") + juce::String (proc.paramInt (params::channel));

    std::array<std::pair<juce::String, juce::Colour>, 4> rows;
    if (iface.isEmpty())
        rows[0] = { "IFACE  none assigned in MIDI Identity", colour::amber };
    else
        rows[0] = { "IFACE  " + iface + (linkFacts.identityOnline ? " present" : " missing"), linkFacts.identityOnline ? ok : bad };

    const auto port = PanelControl::portRow (proc);
    rows[1] = { port.text + chText, port.ok ? ok : bad };

    const double outLast = std::max ({ outAct.noteAt, outAct.clockAt, outAct.transportAt });
    if (outLast < 0)
        rows[2] = { "OUT  nothing sent", idle };
    else
        rows[2] = { "OUT  " + (outAct.last.isNotEmpty() ? outAct.last : juce::String ("clock")),
                    t - outLast < panel::heardMs ? ok : colour::legend };

    if (ret.inputName.isEmpty())
        rows[3] = { "IN  no input", idle };
    else if (ret.messages == 0)
        rows[3] = { juce::String::fromUTF8 ("IN  listening \xe2\x80\x94 nothing heard"), idle };
    else
        rows[3] = { "IN  " + (inAct.last.isNotEmpty() ? inAct.last
                              : ret.clockBpm > 0 ? "clock " + juce::String (ret.clockBpm, 0) + " BPM" : juce::String ("clock")),
                    t - ret.heardAt < panel::heardMs ? ok : colour::legend };

    for (size_t k = 0; k < rows.size(); ++k)
    {
        const float y = statusY0 + (float) k * statusPitch;
        draw::led (g, 16, y - 3, draw::ledRadius, rows[k].second, 0.9f);
        label (g, rows[k].first, 24, y, 6.5f, colour::legend, Align::left, activityX - 36);
    }

    // per direction: note / clock / transport, lit while fresh
    const auto lit = [t] (double at, double holdMs) { return (float) juce::jlimit (0.0, 1.0, 1.0 - (t - at) / holdMs); };
    for (const auto& [act, y] : { std::pair { outAct, statusY0 + 2 * statusPitch - 3 }, std::pair { inAct, statusY0 + 3 * statusPitch - 3 } })
    {
        draw::led (g, activityX, y, 2.6f, colour::green, lit (act.noteAt, 600));
        draw::led (g, activityX + activityPitch, y, 2.6f, colour::red, lit (act.clockAt, 250));
        draw::led (g, activityX + 2 * activityPitch, y, 2.6f, colour::amber, lit (act.transportAt, 900));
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
    const auto text = control.transportText (t);
    const auto s = text.state;
    const auto wordColour = s == panel::RunState::playing ? colour::red : s == panel::RunState::paused ? colour::ember
                                                                                                       : colour::legend;
    label (g, text.word, 276, 42, 11, wordColour, Align::left);
    label (g, text.source, 276, 53, 6.5f, colour::dim);
    const auto& conf = text.confirmation;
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
    const auto [str, kind] = control.display (t);
    draw::sevenSegment (c.g, 462, 30, 17, 30, str, colour::red);
    if (kind == "tempo")
        c.hit ("tempo", 455, 24, 84, 44);
    label (c.g, panel::displayCaption (kind), 497, 76, 6.5f, colour::dim, Align::centre);
}

void PanelView::drawEncoders (const Canvas& c)
{
    const auto& s = control.pattern().steps[(size_t) proc.patterns().selected()];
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
    const auto info = control.stepInfo();
    label (g, info.step, x, 30, 7.5f, colour::white, Align::left, infoW);
    label (g, info.slot, x, 44, 6.5f, colour::legend, Align::left, infoW);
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
    const auto l = panel::lamps (control.transport());
    const float blink = (int) std::floor (t / blinkMs) % 2 ? 1.0f : 0.25f;
    draw::roundKey (c, "shift", keyCentre (0), keyRowY, "shift", "", control.mode() != panel::Mode::none ? 1.0f : 0.0f, colour::amber,
                    control.pressed ("shift", t));
    draw::roundKey (c, "play", keyCentre (1), keyRowY, "play", "",
                    l.play == panel::Lamp::red ? 1.0f : l.play == panel::Lamp::blink ? blink * 0.8f : 0.0f, colour::coral,
                    control.pressed ("play", t));
    draw::roundKey (c, "stop", keyCentre (2), keyRowY, "stop", "",
                    l.stop == panel::Lamp::red ? 1.0f : l.stop == panel::Lamp::dim ? 0.35f : 0.0f, colour::coral,
                    control.pressed ("stop", t));
    draw::roundKey (c, "cont", keyCentre (3), keyRowY, "cont", "", 0, colour::red, control.pressed ("cont", t));
    draw::roundKey (c, "barleft", keyCentre (12), keyRowY, "left", "", 0, colour::red, control.pressed ("barleft", t));
    draw::roundKey (c, "barright", keyCentre (13), keyRowY, "right", "", 0, colour::red, control.pressed ("barright", t));
    draw::roundKey (c, "octdown", keyCentre (14), keyRowY, "", "-1 OCT", 0, colour::red, control.pressed ("octdown", t));
    draw::roundKey (c, "octup", keyCentre (15), keyRowY, "", "+1 OCT", 0, colour::red, control.pressed ("octup", t));
    if (c.shell)
    {
        label (c.g, "BAR", (keyCentre (12) + keyCentre (13)) / 2, 106, 6.5f, colour::legend, Align::centre);
        return;
    }
    // bar LEDs: the page shown (lit) and the bar playing (blinks, like the DB-01's BAR keys)
    const auto play = proc.playState();
    const int playingPage = play.position >= 0 ? play.position / panel::stepKeys : -1;
    const int pages = control.pages();
    for (int p = 0; p < config::pages; ++p)
    {
        const float x = keyCentre (5) + (float) p * 22;
        const float on = p == control.viewPage() ? 1.0f : p == playingPage && play.running ? blink : p < pages ? 0.15f : 0.0f;
        draw::led (c.g, x, 86, draw::ledRadius, colour::red, on);
        label (c.g, juce::String (p + 1), x, 99, 6.5f, p < pages ? colour::legend : colour::faint, Align::centre);
        c.hit ("bar", x - 9, 80, 18, 20, p);
    }
}

void PanelView::drawStepKeys (const Canvas& c, double t)
{
    auto& g = c.g;
    const bool picking = control.mode() != panel::Mode::none;
    const auto lights = control.keyLights();
    const int first = control.viewPage() * panel::stepKeys;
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
        const auto cl = control.cell (k);
        const bool inLen = first + k < control.pattern().length;
        const float press = control.pressed ("key" + juce::String (k), t) ? 1.0f : 0.0f;
        const float heat = lights[(size_t) k];
        // The running step must read at a glance across the room: a wider pure-red glow plus a ring on its bezel.
        const bool head = ! picking && k == control.positionOnPage();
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
        if (k == control.selectedOnPage() && ! picking)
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
    if (control.mode() != panel::Mode::shift)
    {
        label (g, panel::noteName (control.cell (k).note), cx, y + 9, 7, lit ? colour::white : colour::dim, Align::centre);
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
    draw::roundKey (c, "sendpc", 1002, 37, "", "SEND", proc.patternSendQueued() ? 1.0f : 0.0f, colour::amber,
                    control.pressed ("sendpc", t));
    draw::roundKey (c, "autopc", 1036, 37, "", "AUTO", autoPc ? 1.0f : 0.0f, colour::amber, control.pressed ("autopc", t));
    draw::roundKey (c, "panic", 1070, 37, "", "PANIC", 0, colour::red, control.pressed ("panic", t));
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
                       colour::red, control.pressed ("bankbtn" + juce::String (b), t), b);
    // Pattern Control timing (SEND glows amber while a BAR-timed change waits) and the MIDI monitor
    const bool atBar = proc.paramBool (params::pcBar);
    draw::rectKey (c, "pcbar", pcKeyX, 88, pcKeyW, syncH, atBar ? "PC AT BAR" : "PC NOW", atBar, colour::amber,
                   control.pressed ("pcbar", t));
    draw::rectKey (c, "mon", pcKeyX, 110, pcKeyW, syncH, "MON", false, colour::amber, control.pressed ("mon", t));
}

// The shared SYNC/transport strip (same place, order and colours on every Avocado device).
void PanelView::drawStrip (const Canvas& c, double t)
{
    const float x = stripX, w = stripW;
    auto& g = c.g;
    if (c.shell)
    {
        label (g, "BPM", x + w, 29, 6.5f, colour::dim, Align::right);
        label (g, "BAR.BEAT", x, 114, 6.5f, colour::dim, Align::left);
        return;
    }
    const auto play = proc.playState();
    const auto l = panel::lamps (control.transport());
    const float lamp = l.play == panel::Lamp::red ? 1.0f
                     : l.play == panel::Lamp::blink ? ((int) std::floor (t / blinkMs) % 2 ? 0.8f : 0.2f)
                                                    : 0.0f;
    draw::led (g, x + 6, 21, 5, l.play == panel::Lamp::blink ? colour::ember : colour::red, lamp);
    label (g, juce::String (play.bpm, 2), x + 16, 29, 18, colour::white, Align::left, w - 36);
    const float half = (w - 4) / 2;
    draw::rectKey (c, "clock", x, 38, half, syncH, "SYNC CLK", proc.paramBool (params::clock), colour::green, control.pressed ("clock", t));
    draw::rectKey (c, "seq", x + half + 4, 38, half, syncH, "SYNC RUN", proc.paramBool (params::seq), colour::green,
                   control.pressed ("seq", t));
    const bool pending = proc.resyncPending();
    draw::rectKey (c, "realign", x, 60, w - perfW - 4, syncH, pending ? "NEXT BAR" : "RESYNC", pending, colour::amber,
                   control.pressed ("realign", t));
    draw::rectKey (c, "perf", x + w - perfW, 60, perfW, syncH, "PERF", false, colour::amber, control.pressed ("perf", t));
    draw::rectKey (c, "link", x, 82, w, noteLinkH, "NOTE LINK", proc.paramBool (params::link), colour::green, control.pressed ("link", t));
    label (g, panel::barBeat (play.songTime, play.numerator, play.denominator), x + w, 115, 16,
          play.running ? colour::red : colour::legend, Align::right);
    drawUnitState (g, panel::unitState (control.transport(), t), x, 124, w, 22);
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

PanelControl::Mods PanelView::mods (const juce::ModifierKeys& m)
{
    return { m.isShiftDown(), m.isAltDown(), m.isCommandDown() };
}

void PanelView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    const auto* h = findHit (e.position);
    if (h == nullptr)
        return;
    const auto hit = *h; // a press may repaint and rebuild the hit list
    if (hit.id == "route" && onRoute)
        onRoute (e.getPosition());
    else
        control.down (hit.id, hit.arg, toPanel (e.position).y, mods (e.mods));
    repaint();
}

void PanelView::mouseDrag (const juce::MouseEvent& e) { control.drag (toPanel (e.position).y); }

void PanelView::mouseUp (const juce::MouseEvent&)
{
    control.up();
    repaint();
}

void PanelView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto* h = findHit (e.position);
    if (h == nullptr || std::abs (wheel.deltaY) < 1.0e-6f)
        return;
    control.wheel (h->id, h->arg, wheel.deltaY > 0 ? 1 : -1, mods (e.mods));
    repaint();
}

// Space = the PLAY key, as in Live. Keyboard mode: Shift + Enter toggles it, Esc leaves it; Live's computer-keyboard
// layout plays the DB-01.
bool PanelView::keyPressed (const juce::KeyPress& key)
{
    const auto m = key.getModifiers();
    const auto mode = control.mode();
    if (key.getKeyCode() == juce::KeyPress::spaceKey && ! m.isAnyModifierKeyDown())
    {
        control.down ("play", 0, 0.0f, {});
        control.up();
    }
    else if (key.getKeyCode() == juce::KeyPress::returnKey && m.isShiftDown())
    {
        typed.clear();
        control.setKeyboardMode (mode != panel::Mode::keys);
    }
    else if (mode == panel::Mode::keys)
    {
        const auto ch = juce::CharacterFunctions::toLowerCase (key.getTextCharacter());
        const int base = control.keyboardBase();
        if (key.getKeyCode() == juce::KeyPress::escapeKey)
        {
            typed.clear();
            control.setKeyboardMode (false);
        }
        else if (ch == 'z' || ch == 'x')
            control.shiftKeyboard (ch == 'x' ? panel::octave : -panel::octave);
        else if (const auto semitone = panel::keyboardSemitone (ch); semitone.has_value() && typed.count (key.getKeyCode()) == 0)
        {
            typed[key.getKeyCode()] = base + *semitone;
            control.playKey (base + *semitone, true);
        }
        else
            return false;
    }
    else if (mode == panel::Mode::shift
             && (key.getKeyCode() == juce::KeyPress::leftKey || key.getKeyCode() == juce::KeyPress::rightKey))
        control.rotate (key.getKeyCode() == juce::KeyPress::leftKey ? -1 : 1);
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
            control.playKey (it->second, false);
            it = typed.erase (it);
        }
        else
            ++it;
    repaint();
    return true;
}

// The computer's Shift key acts as the DB-01's SHIFT: held = SHIFT layer, released = off.
void PanelView::modifierKeysChanged (const juce::ModifierKeys& m)
{
    control.setShiftHeld (m.isShiftDown());
    repaint();
}
} // namespace db01
