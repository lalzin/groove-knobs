#pragma once

// The pure logic of Groove Knobs Connect: the catalog, installed-version
// detection, version comparison, statuses, request bodies. No GUI, no
// network, no platform calls (the Windows version-resource fallback is
// injected): everything here is covered by apps/connect/tests.

#include <juce_core/juce_core.h>
#include <functional>
#include <optional>
#include <vector>

namespace gkc
{
enum class Os
{
    macos,
    windows
};

/** The system this binary was built for (Linux pretends to be macOS: the
    app is only shipped for macOS and Windows). */
Os currentOs();
/** "macos" / "windows", as the server spells them. */
juce::String osKey (Os os);

/** < 0 when a is older than b, 0 when equal, > 0 when newer
    ("0.10.1" > "0.9", "1.0" == "1.0.0"). Non-numeric parts count as 0. */
int compareVersions (const juce::String& a, const juce::String& b);

//==============================================================================
struct ChangelogEntry
{
    juce::String version, date;
    juce::StringArray notes;
};

struct PluginEntry
{
    juce::String slug, name, version, tagline, page;
    bool onMac = false, onWindows = false;
    /** The bundle names it installs ("Kick Lock", "Kick Lock Send"). The
        first one is the plug-in itself. */
    juce::StringArray bundles;
    std::vector<ChangelogEntry> changelog;

    bool availableOn (Os os) const { return os == Os::macos ? onMac : onWindows; }
};

struct Catalog
{
    juce::String updated;
    juce::String connectVersion, connectMacUrl, connectWindowsUrl;
    std::vector<PluginEntry> plugins;
    /** The signed manifest ("manifest": { "text", "signature" }): checked
        by tx::Manifest::verify (Transparent.h). Empty when the site has no
        signing key. */
    juce::String manifestText, manifestSignature;

    const PluginEntry* find (const juce::String& slug) const;
    /** Parses GET /api/connect/catalog. Entries without a slug or a name
        are skipped; nullopt when the answer is not a catalog at all. */
    static std::optional<Catalog> parse (const juce::String& json);
};

//==============================================================================
/** CFBundleShortVersionString of an XML Info.plist (empty if absent). */
juce::String versionFromInfoPlist (const juce::String& plistXml);
/** "Version" of a VST3 moduleinfo.json (JSON5-ish: trailing commas, so
    it is scanned rather than parsed). The first, top-level one. */
juce::String versionFromModuleInfo (const juce::String& json);

/** One copy of a bundle found on disk. */
struct FoundBundle
{
    juce::File file;
    juce::String version; // empty when unreadable
};

struct InstalledInfo
{
    /** The highest version found for the plug-in (its first bundle, or any
        of its bundles if the first is missing); empty = not installed. */
    juce::String version;
    std::vector<FoundBundle> copies;
    /** The same bundle in several folders (e.g. /Library and ~/Library):
        the host may load the older one. */
    bool duplicates = false;

    bool isInstalled() const { return ! copies.empty(); }
};

/** Reads the version of a binary from its file properties (Windows version
    resource). Injected so the detection stays testable. */
using BinaryVersionReader = std::function<juce::String (const juce::File&)>;

/** The plug-in folders searched on this OS, in order:
    macOS: /Library/Audio/Plug-Ins/{VST3,Components}, ~/Library/Audio/Plug-Ins/{VST3,Components}
    Windows: %CommonProgramFiles%\VST3 (where the suite's installers put them). */
juce::Array<juce::File> defaultPluginFolders (Os os);

/** The version of one bundle on disk (.vst3 / .component folder). */
juce::String readBundleVersion (const juce::File& bundle, Os os, const BinaryVersionReader& binaryReader);

/** Looks for the plug-in's bundles in the folders. macOS: "<bundle>.vst3"
    and "<bundle>.component"; Windows: "<bundle>.vst3". */
InstalledInfo detectInstalled (const PluginEntry& plugin, const juce::Array<juce::File>& folders, Os os,
                               const BinaryVersionReader& binaryReader = {});

//==============================================================================
enum class Status
{
    upToDate,
    updateAvailable,
    notInstalled,
    unavailableOnOs
};

Status computeStatus (const PluginEntry& plugin, const juce::String& installedVersion, bool installed, Os os);

/** "Installer" / "Mettre a jour": the kind of download, as the server
    spells it ("install" / "update"). */
juce::String downloadKind (Status s);

//==============================================================================
/** A downloaded installer looks right: not empty, and starts with the
    package magic (macOS .pkg = "xar!", Windows .exe = "MZ"). */
bool hasInstallerMagic (const void* data, size_t size, Os os);
bool looksLikeInstaller (const juce::File& file, Os os);
/** File extension of the installer on this OS (".pkg" / ".exe"). */
juce::String installerExtension (Os os);

//==============================================================================
bool isPlausibleEmail (const juce::String& email);
/** Six digits (spaces ignored); returns the digits, or empty. */
juce::String normaliseCode (const juce::String& code);

/** The download URL: <base>/api/connect/download?p=..&os=..&kind=..&from=..
    [&format=bundles] (the zip of signed bundles instead of the installer). */
juce::URL downloadUrl (const juce::String& base, const juce::String& slug, Os os, const juce::String& kind,
                       const juce::String& fromVersion, const juce::String& format = {});

/** Body of POST /api/connect/event: the plug-in, the versions, the OS and
    what happened. Nothing else: no token, no install id, no e-mail (the
    server only keeps daily counters). */
juce::String eventBody (const juce::String& slug, const juce::String& fromVersion, const juce::String& toVersion, Os os,
                        const juce::String& kind);

/** The slug to show from a command line or URL: "--plugin <slug>",
    "--plugin=<slug>", "gkconnect://plugin/<slug>" (quoted or not).
    Empty when there is none (e.g. "gkconnect://" alone). */
juce::String pluginFromLaunchArgs (const juce::String& commandLine);
} // namespace gkc
