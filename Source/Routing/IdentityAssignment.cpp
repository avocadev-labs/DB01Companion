#include "Routing/IdentityAssignment.h"
#include <CoreFoundation/CoreFoundation.h>

namespace db01::identity
{
namespace
{
    constexpr const char* domain = "com.dor.avocadomidihub";
    constexpr const char* key = "identity.assignments.v1";

    bool namesDb01 (const juce::var& choice)
    {
        // {"instrument":{"_0":"db01"}} for the built-in entry, {"custom":{"_0":"DB-01"}} for a typed name
        const auto instrument = choice["instrument"]["_0"].toString();
        const auto custom = choice["custom"]["_0"].toString();
        return instrument.equalsIgnoreCase ("db01") || custom.removeCharacters ("- ").equalsIgnoreCase ("DB01");
    }
} // namespace

juce::String db01InterfaceFromJson (const juce::String& json)
{
    const auto entries = juce::JSON::parse (json);
    if (const auto* list = entries.getArray())
        for (const auto& entry : *list)
            if (namesDb01 (entry["choice"]))
                return entry["interfaceName"].toString();
    return {};
}

juce::String db01Interface()
{
    const auto app = CFStringCreateWithCString (nullptr, domain, kCFStringEncodingUTF8);
    const auto name = CFStringCreateWithCString (nullptr, key, kCFStringEncodingUTF8);
    CFPreferencesAppSynchronize (app);
    const auto value = CFPreferencesCopyAppValue (name, app);
    CFRelease (name);
    CFRelease (app);
    if (value == nullptr)
        return {};

    juce::String json;
    if (CFGetTypeID (value) == CFDataGetTypeID())
    {
        const auto data = (CFDataRef) value;
        json = juce::String::fromUTF8 ((const char*) CFDataGetBytePtr (data), (int) CFDataGetLength (data));
    }
    else if (CFGetTypeID (value) == CFStringGetTypeID())
        json = juce::String::fromCFString ((CFStringRef) value);
    CFRelease (value);
    return db01InterfaceFromJson (json);
}
} // namespace db01::identity
