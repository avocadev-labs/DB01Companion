#include "Core/AppSettings.h"

namespace db01
{
namespace
{
    constexpr const char* rootTag = "DB01Companion";
    constexpr const char* compactName = "COMPACT";
    constexpr const char* fullName = "FULL SIZE";
} // namespace

juce::String uiModeName (UiMode mode)
{
    return mode == UiMode::full ? fullName : compactName;
}

UiMode uiModeFromName (const juce::String& name)
{
    return name == fullName ? UiMode::full : UiMode::compact;
}

juce::String AppSettings::toXmlString() const
{
    juce::XmlElement root (rootTag);
    root.setAttribute ("ui", uiModeName (uiMode));
    return root.toString();
}

std::optional<AppSettings> AppSettings::fromXmlString (const juce::String& xml)
{
    const auto root = juce::parseXML (xml);
    if (root == nullptr || ! root->hasTagName (rootTag))
        return std::nullopt;
    AppSettings settings;
    settings.uiMode = uiModeFromName (root->getStringAttribute ("ui", uiModeName (settings.uiMode)));
    return settings;
}

juce::File AppSettings::defaultFile()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
        .getChildFile ("Application Support")
        .getChildFile ("DB-01 Companion")
        .getChildFile ("Settings.xml");
}

AppSettings AppSettings::load (const juce::File& file)
{
    if (! file.existsAsFile())
        return {};
    return fromXmlString (file.loadFileAsString()).value_or (AppSettings {});
}

bool AppSettings::save (const juce::File& file) const
{
    return file.getParentDirectory().createDirectory() && file.replaceWithText (toXmlString());
}
} // namespace db01
