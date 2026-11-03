#include "Gui/MenuBarItem.h"
#include "Gui/DbFont.h"

namespace db01
{
namespace
{
    // macOS shows status-item images at 20 pt; 40 px keeps the letters crisp on Retina.
    constexpr int badgePx = 40;
    constexpr float knobDiameter = 0.9f;                  // of the image, leaving the system's breathing room
    constexpr float capHeight = 0.3f;                     // of the knob
    constexpr float dotX = 0.698f, dotY = 0.181f, dotD = 0.09f;  // of the knob, as on the AR/OT badges
    // Heavier and tighter than the panel lettering, so "DB" still reads at menu-bar size.
    constexpr dbfont::Style badgeStyle { 1.0f, 0.24f, 0.3f };
} // namespace

MenuBarItem::MenuBarItem (juce::Component& w) : window (w)
{
    const auto image = badge (badgePx);
    setIconImage (image, image);
    setIconTooltip ("DB-01 Companion");
}

juce::Image MenuBarItem::badge (int px)
{
    const float size = (float) px, knob = size * knobDiameter, left = (size - knob) / 2;
    juce::Image image (juce::Image::ARGB, px, px, true);
    juce::Image cutout (juce::Image::ARGB, px, px, true);
    {
        juce::Graphics g (image);
        g.setColour (juce::Colours::black);
        g.fillEllipse (left, left, knob, knob);
    }
    {
        juce::Graphics g (cutout);
        g.setColour (juce::Colours::white);
        const float h = knob * capHeight, w = dbfont::width ("DB", h, badgeStyle);
        dbfont::draw (g, "DB", (size - w) / 2, (size - h) / 2, h, badgeStyle);
        const float d = knob * dotD;
        g.fillEllipse (left + knob * dotX - d / 2, left + knob * dotY - d / 2, d, d);
    }
    // Template images draw only their alpha, so the letters are cut through the knob rather than painted on it.
    const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readWrite);
    const juce::Image::BitmapData holes (cutout, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < px; ++y)
        for (int x = 0; x < px; ++x)
        {
            const float keep = pixels.getPixelColour (x, y).getFloatAlpha() * (1.0f - holes.getPixelColour (x, y).getFloatAlpha());
            pixels.setPixelColour (x, y, juce::Colours::black.withAlpha (keep));
        }
    return image;
}

void MenuBarItem::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
    {
        toggleWindow();
        return;
    }
    juce::PopupMenu menu;
    menu.addItem (window.isVisible() ? "Hide DB-01 Companion" : "Show DB-01 Companion", [this] { toggleWindow(); });
    menu.addSeparator();
    menu.addItem ("Quit", [] { juce::JUCEApplicationBase::quit(); });
    showDropdownMenu (menu);
}

void MenuBarItem::toggleWindow()
{
    const bool show = ! window.isVisible() || ! window.isShowing();
    window.setVisible (show);
    if (show)
    {
        juce::Process::makeForegroundProcess();
        window.toFront (true);
    }
}
} // namespace db01
