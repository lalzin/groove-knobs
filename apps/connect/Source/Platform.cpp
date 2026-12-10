#if defined(_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #pragma comment(lib, "version.lib")
#endif

#include "Platform.h"
#include "ConnectLocation.h"

namespace gkc::platform
{
juce::String binaryVersion ([[maybe_unused]] const juce::File& binary)
{
#if JUCE_WINDOWS
    const auto fullPath = binary.getFullPathName();
    const auto path = fullPath.toWideCharPointer();
    DWORD ignored = 0;
    const DWORD size = GetFileVersionInfoSizeW (path, &ignored);
    if (size == 0)
        return {};
    juce::HeapBlock<char> data (size);
    if (! GetFileVersionInfoW (path, 0, size, data.get()))
        return {};
    VS_FIXEDFILEINFO* info = nullptr;
    UINT len = 0;
    if (! VerQueryValueW (data.get(), L"\\", reinterpret_cast<void**> (&info), &len) || info == nullptr)
        return {};
    return juce::String ((int) HIWORD (info->dwFileVersionMS)) + "." + juce::String ((int) LOWORD (info->dwFileVersionMS)) + "."
           + juce::String ((int) HIWORD (info->dwFileVersionLS));
#else
    return {};
#endif
}

bool openInstaller (const juce::File& installer)
{
    // macOS: Launch Services opens the .pkg in Installer.app;
    // Windows: ShellExecute runs the .exe silently (UAC prompt from its manifest)
#if JUCE_WINDOWS
    return installer.startAsProcess (silentInstallerArgs);
#else
    return installer.startAsProcess();
#endif
}

juce::File windowsUninstaller ([[maybe_unused]] const PluginEntry& plugin)
{
#if JUCE_WINDOWS
    if (plugin.bundles.isEmpty())
        return {};
    const auto f = juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory)
                       .getChildFile ("LALZIN")
                       .getChildFile (plugin.bundles[0])
                       .getChildFile ("unins000.exe");
    return f.existsAsFile() ? f : juce::File();
#else
    return {};
#endif
}

UninstallResult uninstall (const PluginEntry& plugin, const InstalledInfo& installed)
{
    UninstallResult r;
#if JUCE_WINDOWS
    if (const auto unins = windowsUninstaller (plugin); unins != juce::File())
    {
        r.uninstallerStarted = unins.startAsProcess();
        if (r.uninstallerStarted)
            return r;
    }
    for (const auto& c : installed.copies)
        if (! c.file.deleteRecursively() || c.file.exists())
            r.failed.add (c.file);
#else
    juce::Array<juce::File> files;
    for (const auto& c : installed.copies)
        files.add (c.file);
    // the standalone app installed next to the plug-in: /Applications/<name>.app,
    // or ~/Applications/<name>.app when the .pkg was installed for this user only
    const auto userApps = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Applications");
    for (const auto& b : plugin.bundles)
        for (const auto& dir : { juce::File ("/Applications"), userApps })
            if (const auto app = dir.getChildFile (b + ".app"); app.isDirectory())
                files.add (app);
    for (const auto& f : files)
        if (! f.moveToTrash() || f.exists())
            r.failed.add (f);
#endif
    r.removedAll = r.failed.isEmpty();
    return r;
}

void registerUrlScheme()
{
#if JUCE_WINDOWS
    const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
    if (exe != gkconnect::installedApp())
        return; // a dev build must not take the scheme over
    const juce::String key = "HKEY_CURRENT_USER\\Software\\Classes\\" + juce::String (gkconnect::urlScheme) + "\\";
    const auto command = "\"" + exe.getFullPathName() + "\" \"%1\"";
    if (juce::WindowsRegistry::getValue (key + "shell\\open\\command\\") == command)
        return;
    juce::WindowsRegistry::setValue (key, "URL:Groove Knobs Connect");
    juce::WindowsRegistry::setValue (key + "URL Protocol", "");
    juce::WindowsRegistry::setValue (key + "shell\\open\\command\\", command);
#endif
}
} // namespace gkc::platform
