#include "Core/AppSettings.h"

namespace db01
{
class AppSettingsTests : public juce::UnitTest
{
public:
    AppSettingsTests() : juce::UnitTest ("App settings", "DB-01") {}

    void runTest() override
    {
        beginTest ("UI mode names round trip; unknown = compact");
        expect (uiModeFromName (uiModeName (UiMode::full)) == UiMode::full);
        expect (uiModeFromName (uiModeName (UiMode::compact)) == UiMode::compact);
        expect (uiModeFromName ("HUGE") == UiMode::compact);

        beginTest ("XML round trip, defaults for missing fields, other files rejected");
        AppSettings s;
        s.uiMode = UiMode::full;
        expect (AppSettings::fromXmlString (s.toXmlString()) == s);
        expect (AppSettings::fromXmlString ("<DB01Companion/>") == AppSettings {});
        expect (! AppSettings::fromXmlString ("<Other ui=\"FULL SIZE\"/>").has_value());
        expect (! AppSettings::fromXmlString ("not xml").has_value());

        beginTest ("file: missing = defaults, saved = read back");
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("db01-appsettings-test");
        dir.deleteRecursively();
        const auto file = dir.getChildFile ("Settings.xml");
        expect (AppSettings::load (file) == AppSettings {});
        expect (s.save (file));
        expect (AppSettings::load (file) == s);
        dir.deleteRecursively();
    }
};

static AppSettingsTests appSettingsTests;
} // namespace db01
