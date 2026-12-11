namespace gk::connect
{
juce::File installedApp()
{
   #if JUCE_MAC
    for (auto dir : { juce::File ("/Applications"), juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Applications") })
    {
        const auto app = dir.getChildFile ("Groove Knobs Connect.app");
        if (app.isDirectory())
            return app;
    }
   #elif JUCE_WINDOWS
    const auto app = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
                         .getChildFile ("Groove Knobs")
                         .getChildFile ("Groove Knobs Connect")
                         .getChildFile ("Groove Knobs Connect.exe");
    if (app.existsAsFile())
        return app;
   #endif
    return {};
}

bool isInstalled()
{
    return installedApp() != juce::File();
}

void open (const juce::String& slug)
{
    if (isInstalled())
    {
        // (the OS hands the URL to the app: no process launched by the plug-in)
        const auto url = juce::String (scheme) + "://plugin/" + juce::URL::addEscapeChars (slug, true);
        if (juce::URL (url).launchInDefaultBrowser())
            return;
    }
    juce::URL (juce::String (webPage)).launchInDefaultBrowser();
}
} // namespace gk::connect
