#pragma once

// Where Groove Knobs Connect lives and how to open it, for the plug-ins
// (their update / guide button) and for Connect itself.
// Header-only, needs juce_core only (no GUI): groove_core can include it.
//
//   macOS:   /Applications/Groove Knobs Connect.app (or ~/Applications/...)
//   Windows: %ProgramFiles%\Groove Knobs\Groove Knobs Connect\Groove Knobs Connect.exe
//   URL scheme: gkconnect://plugin/<slug>  (gkconnect:// alone just opens the app)
//
// Plug-ins may run sandboxed (Logic's AU host): they open the URL scheme,
// never launch a process. If Connect is not installed, they open the web page.

#include <juce_core/juce_core.h>

namespace gkconnect
{
inline constexpr const char* appName = "Groove Knobs Connect";
inline constexpr const char* bundleId = "com.lalzin.grooveknobs.connect"; // = CONNECT_BUNDLE_ID (cmake/GrooveIds.cmake)
inline constexpr const char* urlScheme = "gkconnect";                     // = CONNECT_URL_SCHEME
inline constexpr const char* webFallbackUrl = "https://www.lalzin.com/plugins/connect";

/** The installed app (the .app bundle on macOS, the .exe on Windows); an
    empty File on other systems. It may not exist: check with isInstalled(). */
inline juce::File installedApp()
{
#if JUCE_MAC
    // /Applications, or ~/Applications when the suite's .pkg was installed
    // for this user only (its default since Connect's transparent updates)
    const juce::File system ("/Applications/Groove Knobs Connect.app");
    const auto user = juce::File::getSpecialLocation (juce::File::userHomeDirectory)
                          .getChildFile ("Applications/Groove Knobs Connect.app");
    return ! system.exists() && user.exists() ? user : system;
#elif JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
        .getChildFile ("Groove Knobs")
        .getChildFile ("Groove Knobs Connect")
        .getChildFile ("Groove Knobs Connect.exe");
#else
    return {};
#endif
}

inline bool isInstalled()
{
    const auto f = installedApp();
    return f != juce::File() && f.exists();
}

/** "gkconnect://plugin/<slug>", or "gkconnect://" without a slug. */
inline juce::String urlFor (const juce::String& slug)
{
    const juce::String base = juce::String (urlScheme) + "://";
    return slug.isEmpty() ? base : base + "plugin/" + slug;
}

/** Opens Connect on a plug-in's row through the URL scheme when Connect is
    installed, else the Connect web page. Returns false if nothing opened. */
inline bool openConnect (const juce::String& slug)
{
    if (isInstalled())
        return juce::URL (urlFor (slug)).launchInDefaultBrowser();
    return juce::URL (webFallbackUrl).launchInDefaultBrowser();
}
} // namespace gkconnect
