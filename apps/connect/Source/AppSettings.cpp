#include "AppSettings.h"
#include "ConnectCore.h"

namespace gkc
{
namespace
{
    juce::PropertiesFile::Options options()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Connect";
        o.folderName = "Groove Knobs";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        o.millisecondsBeforeSaving = 0;
        return o;
    }
} // namespace

AppSettings::AppSettings()
{
    const auto override = juce::SystemStats::getEnvironmentVariable ("GK_CONNECT_SETTINGS", {});
    if (override.isNotEmpty() && juce::File::isAbsolutePath (override))
        file = std::make_unique<juce::PropertiesFile> (juce::File (override), options());
    else
        file = std::make_unique<juce::PropertiesFile> (options());
}

void AppSettings::signIn (const juce::String& email, const juce::String& token)
{
    file->setValue ("email", email);
    file->setValue ("token", token);
    file->saveIfNeeded();
}

void AppSettings::signOut()
{
    file->removeValue ("email");
    file->removeValue ("token");
    file->saveIfNeeded();
}

juce::String AppSettings::installId()
{
    auto id = file->getValue ("installId");
    if (id.isEmpty())
    {
        id = juce::Uuid().toDashedString();
        file->setValue ("installId", id);
        file->saveIfNeeded();
    }
    return id;
}

void AppSettings::setLanguage (const juce::String& l)
{
    file->setValue ("language", l);
    file->saveIfNeeded();
}

bool AppSettings::takeDailyAppOpened()
{
    const auto today = dayKey (juce::Time::getCurrentTime());
    if (file->getValue ("appOpenedDay") == today)
        return false;
    file->setValue ("appOpenedDay", today);
    file->saveIfNeeded();
    return true;
}

void AppSettings::setCachedCatalog (const juce::String& json)
{
    file->setValue ("catalogCache", json);
    file->saveIfNeeded();
}

void AppSettings::setSignInOffered()
{
    file->setValue ("signInOffered", true);
    file->saveIfNeeded();
}

static juce::String pendingKey (const juce::String& slug)
{
    return "pending." + slug;
}

juce::String AppSettings::pendingFrom (const juce::String& slug) const
{
    return file->getValue (pendingKey (slug));
}

bool AppSettings::hasPending (const juce::String& slug) const
{
    return file->containsKey (pendingKey (slug));
}

void AppSettings::setPending (const juce::String& slug, const juce::String& fromVersion)
{
    file->setValue (pendingKey (slug), fromVersion);
    file->saveIfNeeded();
}

void AppSettings::clearPending (const juce::String& slug)
{
    file->removeValue (pendingKey (slug));
    file->saveIfNeeded();
}
} // namespace gkc
