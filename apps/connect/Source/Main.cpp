// Groove Knobs Connect: see apps/connect/README.md.
//
//   Groove Knobs Connect [--plugin <slug> | gkconnect://plugin/<slug>]
//   Groove Knobs Connect --demo                 fake catalog, no network
//   Groove Knobs Connect --screenshot <folder> [--lang fr|en]
//                                               renders demo states at 2x (main, updates,
//                                               detail, installing, welcome, welcome-code)
//                                               and quits

#include "ConnectLocation.h"
#include "MainComponent.h"

#ifndef CONNECT_VERSION_STRING
 #define CONNECT_VERSION_STRING "0.0.0"
#endif

namespace gkc
{
namespace
{
    juce::String argAfter (const juce::String& commandLine, const juce::String& flag)
    {
        juce::StringArray args;
        args.addTokens (commandLine, true);
        args.removeEmptyStrings();
        for (int i = 0; i + 1 < args.size(); ++i)
            if (args[i] == flag)
                return args[i + 1].unquoted();
        for (const auto& a : args)
            if (a.startsWith (flag + "="))
                return a.fromFirstOccurrenceOf ("=", false, false).unquoted();
        return {};
    }
} // namespace

class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow (MainComponent::Options options)
        : juce::DocumentWindow (gkconnect::appName, Theme::window(), juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar (true);
        content = new MainComponent (options);
        setContentOwned (content, true);
        setResizable (true, true);
        setResizeLimits (780, 480, 4000, 3000);
        centreWithSize (MainComponent::defaultWidth, MainComponent::defaultHeight);
        setVisible (true);
    }

    void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

    void activeWindowStatusChanged() override
    {
        if (isActiveWindow() && content != nullptr)
            content->windowActivated();
    }

    MainComponent* content = nullptr;
};

class ConnectApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return gkconnect::appName; }
    const juce::String getApplicationVersion() override { return CONNECT_VERSION_STRING; }

    bool moreThanOneInstanceAllowed() override
    {
        // one Connect at a time: a second launch (--plugin, gkconnect://)
        // goes to the running one (anotherInstanceStarted)
        const auto cmd = getCommandLineParameters();
        return cmd.contains ("--screenshot") || cmd.contains ("--demo");
    }

    void initialise (const juce::String& commandLine) override
    {
        juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel);

        if (const auto png = argAfter (commandLine, "--screenshot"); png.isNotEmpty())
        {
            setApplicationReturnValue (writeScreenshot (png, argAfter (commandLine, "--lang")) ? 0 : 1);
            quit();
            return;
        }

        MainComponent::Options options;
        options.demo = commandLine.contains ("--demo");
        window = std::make_unique<MainWindow> (options);
        focus (commandLine);
    }

    void shutdown() override
    {
        window.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted (const juce::String& commandLine) override
    {
        // a second launch, a gkconnect:// URL (macOS Apple event), a file
        if (window == nullptr)
            return;
        if (window->isMinimised())
            window->setMinimised (false);
        window->toFront (true);
        focus (commandLine);
    }

private:
    void focus (const juce::String& commandLine)
    {
        if (const auto slug = pluginFromLaunchArgs (commandLine); slug.isNotEmpty() && window != nullptr)
            window->content->focusPlugin (slug);
    }

    bool writeScreenshot (const juce::String& path, const juce::String& lang)
    {
        const juce::File folder (juce::File::isAbsolutePath (path) ? juce::File (path)
                                                                    : juce::File::getCurrentWorkingDirectory().getChildFile (path));
        folder.createDirectory();
        using Shot = MainComponent::Shot;
        const std::pair<Shot, const char*> shots[] = { { Shot::grid, "main" },
                                                       { Shot::updates, "updates" },
                                                       { Shot::detail, "detail" },
                                                       { Shot::installing, "installing" },
                                                       { Shot::welcome, "welcome" },
                                                       { Shot::welcomeCode, "welcome-code" } };
        bool ok = true;
        for (const auto& [shot, name] : shots)
        {
            MainComponent::Options options;
            options.demo = true;
            options.shot = shot;
            options.language = lang.isNotEmpty() ? lang : "fr";
            MainComponent comp (options);
            comp.setSize (MainComponent::defaultWidth, MainComponent::defaultHeight);
            const auto image = comp.createComponentSnapshot (comp.getLocalBounds(), true, 2.0f);
            const auto file = folder.getChildFile (juce::String (name) + (options.language == "fr" ? "" : "-" + options.language) + "@2x.png");
            file.deleteFile();
            juce::FileOutputStream out (file);
            ok = out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out) && ok;
        }
        return ok;
    }

    ConnectLookAndFeel lookAndFeel;
    std::unique_ptr<MainWindow> window;
};
} // namespace gkc

START_JUCE_APPLICATION (gkc::ConnectApplication)
