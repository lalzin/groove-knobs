#pragma once

// OS-specific actions of Connect (opening an installer, uninstalling,
// reading a Windows version resource, registering the URL scheme).

#include "ConnectCore.h"

namespace gkc::platform
{
/** Windows: the file version of a binary (version resource); empty elsewhere. */
juce::String binaryVersion (const juce::File& binary);

/** Opens a downloaded installer: the .pkg in macOS's Installer (never run
    with sudo: the user sees and confirms it); on Windows the Inno Setup .exe
    runs without its wizard (silentInstallerArgs), only the UAC prompt
    remains (no code-signing certificate yet: see DECISIONS.md). */
bool openInstaller (const juce::File& installer);

/** Inno Setup: no window, no message box, no restart, no "this will
    install" prompt. */
inline constexpr const char* silentInstallerArgs = "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-";

/** Windows: the plug-in's own uninstaller written by its Inno Setup
    installer ({autopf}\LALZIN\<name>\unins000.exe), if any. */
juce::File windowsUninstaller (const PluginEntry& plugin);

struct UninstallResult
{
    /** Every file found was removed (or moved to the Trash). */
    bool removedAll = false;
    /** An external uninstaller was started: watch the disk for the result. */
    bool uninstallerStarted = false;
    /** Files that could not be removed (e.g. /Library without admin rights). */
    juce::Array<juce::File> failed;
};

/** macOS: moves the bundles (and the standalone .app) to the Trash.
    Windows: runs the plug-in's uninstaller if there is one, else deletes
    the VST3 bundles (fails without admin rights: reported in `failed`). */
UninstallResult uninstall (const PluginEntry& plugin, const InstalledInfo& installed);

/** Windows: points gkconnect:// at this executable (HKCU) when it runs from
    its installed location. Does nothing elsewhere (macOS: the Info.plist). */
void registerUrlScheme();
} // namespace gkc::platform
