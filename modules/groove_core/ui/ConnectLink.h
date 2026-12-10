#pragma once

namespace gk
{
/** Groove Knobs Connect: the suite's app that installs, updates and removes
    the plug-ins. A plug-in never downloads anything itself: its update badge
    and its guide hand over to Connect when it is installed (through the
    "gkconnect://" URL scheme the app registers, which also works from a
    sandboxed host such as Logic), else to Connect's download page.

    Must match apps/connect/ConnectLocation.h (install paths, scheme). */
namespace connect
{
    inline constexpr const char* scheme = "gkconnect";
    inline constexpr const char* webPage = "https://www.lalzin.com/plugins/connect";

    /** Where the installers put the app (empty File when unknown). */
    juce::File installedApp();
    bool isInstalled();
    /** Opens Connect on `slug`'s row when installed, else the download page. */
    void open (const juce::String& slug);
} // namespace connect
} // namespace gk
