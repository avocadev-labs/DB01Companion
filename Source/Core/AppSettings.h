#pragma once

#include <juce_core/juce_core.h>
#include <optional>

namespace db01
{
/** The two presentations of one companion: the DB-01 face as it has always been (1260 x 169 panel units), or the
    full-size tabbed interface. Only the view changes; pattern, transport, parameters and routing stay the
    processor's, so switching never restarts or re-routes anything. */
enum class UiMode { compact = 0, full = 1 };

juce::String uiModeName (UiMode mode);             // "COMPACT" / "FULL SIZE"
UiMode uiModeFromName (const juce::String& name);  // anything unknown = compact

/** What the user last chose on this Mac, shared by the standalone app and every plug-in instance and kept apart
    from the plug-in state (a Live Set restores its own instance's choice; a fresh instance starts from here).
    XML in ~/Library/Application Support/DB-01 Companion/Settings.xml. Missing fields take their defaults and
    unknown ones are ignored, so later phases (audio input, preset folder) extend it without a migration. */
struct AppSettings
{
    UiMode uiMode = UiMode::compact;

    bool operator== (const AppSettings&) const = default;

    juce::String toXmlString() const;
    /** @returns nothing when the text is not this file */
    static std::optional<AppSettings> fromXmlString (const juce::String& xml);

    static juce::File defaultFile();
    /** Defaults when the file is missing or unreadable. */
    static AppSettings load (const juce::File& file);
    bool save (const juce::File& file) const;
};
} // namespace db01
