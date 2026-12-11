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

    /** The token given once the e-mail is verified (it only holds a hash
        of the address); sent with downloads only. */
    juce::String token() const { return file->getValue ("token"); }
    /** The verified e-mail, only shown in the settings (never sent again). */
    juce::String email() const { return file->getValue ("email"); }
    void setVerified (const juce::String& email, const juce::String& token);
    /** The token was refused (expired): the e-mail is asked again. */
    void clearToken();
    bool isVerified() const { return token().isNotEmpty(); }

    /** "auto", "fr" or "en". */
    juce::String language() const { return file->getValue ("language", "auto"); }
    void setLanguage (const juce::String& l);

    /** Versions seen before an install / update started, by slug, so the
        event is still sent if the app is restarted during the installer. */
    juce::String pendingFrom (const juce::String& slug) const;
    bool hasPending (const juce::String& slug) const;
    void setPending (const juce::String& slug, const juce::String& fromVersion);
    void clearPending (const juce::String& slug);

    /** The last catalog downloaded (offline: the list and versions). */
    juce::String cachedCatalog() const { return file->getValue ("catalogCache"); }
    void setCachedCatalog (const juce::String& json);

    /** The welcome screen is shown by itself once (first run). */
    bool welcomeShown() const { return file->getBoolValue ("welcomeShown", false); }
    void setWelcomeShown();

private:
    std::unique_ptr<juce::PropertiesFile> file;
};
} // namespace gkc
