#include "Gui/FullSizeView.h"
#include "Core/AppSettings.h"

namespace db01
{
namespace
{
    namespace colour = draw::colour;
    constexpr float margin = 24, keyW = 84, keyH = 22;
} // namespace

FullSizeView::FullSizeView (PluginProcessor& processor) : proc (processor)
{
    setWantsKeyboardFocus (true);
    setOpaque (true);
}

void FullSizeView::paint (juce::Graphics& g)
{
    g.fillAll (colour::black);
    const auto w = (float) getWidth();
    draw::wordmark (g, "DB-01", margin, margin + 6, 22, colour::white, 1.45f);
    draw::text (g, juce::String::fromUTF8 ("COMPANION  \xc2\xb7  ") + uiModeName (proc.uiMode()), margin, margin + 52, 9,
                colour::dim, draw::Align::left, draw::Face::db);

    compactKey = { w - margin - keyW, margin, keyW, keyH };
    const draw::Canvas c { g };
    draw::rectKey (c, "compact", compactKey.getX(), compactKey.getY(), keyW, keyH, uiModeName (UiMode::compact), false,
                   colour::amber, false);

    draw::text (g, "The tabs arrive with phase 03. The pattern, transport and routing are the compact face's: switching "
                   "views changes nothing the companion sends.",
                margin, (float) getHeight() / 2, 9, colour::dim, draw::Align::left, draw::Face::sans, w - 2 * margin);
}

void FullSizeView::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (compactKey.contains (e.position) && onCompact)
        onCompact();
}
} // namespace db01
