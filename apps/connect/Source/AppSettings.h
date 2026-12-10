#pragma once

#include <juce_data_structures/juce_data_structures.h>

namespace gkc
{
/** Connect's settings: "Groove Knobs/Connect.settings" in the user's
    app-data folder (~/Library/Application Support on macOS, %APPDATA% on
    Windows). Message thread only. GK_CONNECT_SETTINGS=<file> overrides the
    location (tests, demo). */
class AppSettings
{
public:
    AppSettings();

    juce::String token() const { return file->getValue ("token"); }
    /** The signed-in e-mail, only shown in the settings (never sent in events). */
    juce::String email() const { return file->getValue ("email"); }
    void signIn (const juce::String& email, const juce::String& token);
    void signOut();
    bool isSignedIn() const { return token().isNotEmpty(); }

    /** A random UUID made on first use: the anonymous id of this install. */
    juce::String installId();

    /** "auto", "fr" or "en". */
    juce::String language() const { return file->getValue ("language", "auto"); }
    void setLanguage (const juce::String& l);

    /** True once a day (local date), and marks the day as done. */
    bool takeDailyAppOpened();

    /** Versions seen before an install / update started, by slug, so the
        event is still sent if the app is restarted during the installer. */
    juce::String pendingFrom (const juce::String& slug) const;
    bool hasPending (const juce::String& slug) const;
    void setPending (const juce::String& slug, const juce::String& fromVersion);
    void clearPending (const juce::String& slug);

    /** The last catalog downloaded (offline: the list and versions). */
    juce::String cachedCatalog() const { return file->getValue ("catalogCache"); }
    void setCachedCatalog (const juce::String& json);

    /** The sign-in screen is shown by itself once (first run). */
    bool signInOffered() const { return file->getBoolValue ("signInOffered", false); }
    void setSignInOffered();

private:
    std::unique_ptr<juce::PropertiesFile> file;
};
} // namespace gkc
