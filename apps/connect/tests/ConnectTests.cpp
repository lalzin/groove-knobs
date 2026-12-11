// Tests of Groove Knobs Connect's pure logic (ConnectCore). No network, no
// real plug-in folders: fake bundles are written to a temp folder.

#include "ConnectCore.h"
#include <catch2/catch_test_macros.hpp>

using namespace gkc;

namespace
{
juce::File fixture (const char* name)
{
    return juce::File (CONNECT_FIXTURES).getChildFile (name);
}

/** A temp folder deleted at the end of the test. */
struct TempDir
{
    juce::File dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("gk_connect_test", {}, false);
    TempDir() { dir.createDirectory(); }
    ~TempDir() { dir.deleteRecursively(); }
};

juce::String plistWithVersion (const juce::String& v)
{
    return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<plist><dict><key>CFBundleShortVersionString</key><string>" + v
           + "</string></dict></plist>\n";
}

/** A macOS bundle folder with its Info.plist. */
void makeMacBundle (const juce::File& folder, const juce::String& fileName, const juce::String& version)
{
    const auto contents = folder.getChildFile (fileName).getChildFile ("Contents");
    contents.createDirectory();
    contents.getChildFile ("Info.plist").replaceWithText (plistWithVersion (version));
}

PluginEntry kickLock (const juce::String& latest = "0.1.13")
{
    PluginEntry p;
    p.slug = "kick-lock";
    p.name = "Kick Lock";
    p.version = latest;
    p.onMac = p.onWindows = true;
    p.bundles = { "Kick Lock", "Kick Lock Send" };
    return p;
}
} // namespace

TEST_CASE ("Connect: version comparison", "[connect]")
{
    CHECK (compareVersions ("0.1.12", "0.1.9") > 0);
    CHECK (compareVersions ("0.1.9", "0.1.12") < 0);
    CHECK (compareVersions ("0.10.1", "0.9") > 0);
    CHECK (compareVersions ("1.0", "1.0.0") == 0);
    CHECK (compareVersions ("v0.2.0", "0.2.0") == 0);
    CHECK (compareVersions (" 0.1.12 ", "0.1.12") == 0);
    CHECK (compareVersions ("0.1.12-beta", "0.1.12") == 0);
    CHECK (compareVersions ("", "0.0.1") < 0);
}

TEST_CASE ("Connect: catalog parsing", "[connect]")
{
    const auto c = Catalog::parse (fixture ("catalog.json").loadFileAsString());
    REQUIRE (c.has_value());
    CHECK (c->updated == "2026-12-10");
    CHECK (c->connectVersion == "0.2.0");
    CHECK (c->connectWindowsUrl.endsWith ("connect.exe"));
    REQUIRE (c->plugins.size() == 3); // the entry without a slug is skipped

    const auto* kl = c->find ("kick-lock");
    REQUIRE (kl != nullptr);
    CHECK (kl->version == "0.1.13");
    CHECK (kl->bundles == juce::StringArray { "Kick Lock", "Kick Lock Send" });
    REQUIRE (kl->changelog.size() == 2);
    CHECK (kl->changelog[0].notes.size() == 2);
    CHECK (kl->availableOn (Os::macos));
    CHECK (kl->availableOn (Os::windows));

    const auto* dc = c->find ("daft-chunk");
    REQUIRE (dc != nullptr);
    CHECK (dc->availableOn (Os::macos));
    CHECK_FALSE (dc->availableOn (Os::windows));

    const auto* nb = c->find ("no-bundles");
    REQUIRE (nb != nullptr);
    CHECK (nb->bundles == juce::StringArray { "No Bundles" }); // defaults to the name
    CHECK (nb->availableOn (Os::windows));

    CHECK_FALSE (Catalog::parse ("not json").has_value());
    CHECK_FALSE (Catalog::parse ("{\"plugins\": 3}").has_value());
    CHECK_FALSE (Catalog::parse ("[]").has_value());
}

TEST_CASE ("Connect: Info.plist and moduleinfo.json versions", "[connect]")
{
    CHECK (versionFromInfoPlist (fixture ("Info.plist").loadFileAsString()) == "0.1.9");
    CHECK (versionFromInfoPlist ("<plist><dict><key>CFBundleVersion</key><string>1.2</string></dict></plist>") == "1.2");
    CHECK (versionFromInfoPlist ("<plist><dict><key>Other</key><string>1.2</string></dict></plist>").isEmpty());
    CHECK (versionFromInfoPlist ("garbage").isEmpty());

    // JSON5-ish (trailing commas): scanned, the top-level "Version"
    CHECK (versionFromModuleInfo (fixture ("moduleinfo.json").loadFileAsString()) == "0.1.12");
    CHECK (versionFromModuleInfo ("{ \"Name\": \"x\" }").isEmpty());
}

TEST_CASE ("Connect: detection of macOS bundles", "[connect]")
{
    TempDir system, user;
    const juce::Array<juce::File> folders { system.dir.getChildFile ("VST3"), system.dir.getChildFile ("Components"),
                                            user.dir.getChildFile ("VST3"), user.dir.getChildFile ("Components") };
    for (auto& f : folders)
        f.createDirectory();

    auto info = detectInstalled (kickLock(), folders, Os::macos);
    CHECK_FALSE (info.isInstalled());
    CHECK (info.version.isEmpty());

    makeMacBundle (folders[0], "Kick Lock.vst3", "0.1.12");
    makeMacBundle (folders[1], "Kick Lock.component", "0.1.12");
    makeMacBundle (folders[0], "Kick Lock Send.vst3", "0.1.12");
    info = detectInstalled (kickLock(), folders, Os::macos);
    CHECK (info.isInstalled());
    CHECK (info.version == "0.1.12");
    CHECK (info.copies.size() == 3);
    CHECK_FALSE (info.duplicates);

    // an older copy in ~/Library: noted, the highest version wins
    makeMacBundle (folders[2], "Kick Lock.vst3", "0.1.8");
    info = detectInstalled (kickLock(), folders, Os::macos);
    CHECK (info.duplicates);
    CHECK (info.version == "0.1.12");
    CHECK (info.copies.size() == 4);

    // only the Send left: still installed, its version
    TempDir other;
    const juce::Array<juce::File> sendOnly { other.dir };
    makeMacBundle (other.dir, "Kick Lock Send.vst3", "0.1.11");
    info = detectInstalled (kickLock(), sendOnly, Os::macos);
    CHECK (info.isInstalled());
    CHECK (info.version == "0.1.11");
}

TEST_CASE ("Connect: detection of Windows VST3 bundles", "[connect]")
{
    TempDir common;
    const juce::Array<juce::File> folders { common.dir };

    // JUCE 8 bundle with moduleinfo.json
    const auto res = common.dir.getChildFile ("Kick Lock.vst3/Contents/Resources");
    res.createDirectory();
    fixture ("moduleinfo.json").copyFileTo (res.getChildFile ("moduleinfo.json"));
    auto info = detectInstalled (kickLock(), folders, Os::windows);
    CHECK (info.version == "0.1.12");
    CHECK (info.copies.size() == 1); // no .component on Windows

    // without moduleinfo.json: the binary's version resource (injected)
    const auto bin = common.dir.getChildFile ("Kick Lock Send.vst3/Contents/x86_64-win/Kick Lock Send.vst3");
    bin.getParentDirectory().createDirectory();
    bin.replaceWithText ("MZ");
    juce::File asked;
    const BinaryVersionReader reader = [&asked] (const juce::File& f)
    {
        asked = f;
        return juce::String ("0.1.10");
    };
    CHECK (readBundleVersion (common.dir.getChildFile ("Kick Lock Send.vst3"), Os::windows, reader) == "0.1.10");
    CHECK (asked == bin);
}

TEST_CASE ("Connect: status computation", "[connect]")
{
    const auto kl = kickLock ("0.1.13");
    CHECK (computeStatus (kl, {}, false, Os::macos) == Status::notInstalled);
    CHECK (computeStatus (kl, "0.1.12", true, Os::macos) == Status::updateAvailable);
    CHECK (computeStatus (kl, "0.1.13", true, Os::macos) == Status::upToDate);
    CHECK (computeStatus (kl, "0.2.0", true, Os::macos) == Status::upToDate); // ahead (a test build)
    CHECK (computeStatus (kl, {}, true, Os::macos) == Status::updateAvailable); // unreadable: offer a reinstall

    auto macOnly = kl;
    macOnly.onWindows = false;
    CHECK (computeStatus (macOnly, {}, false, Os::windows) == Status::unavailableOnOs);
    CHECK (computeStatus (macOnly, "0.1.0", true, Os::windows) == Status::upToDate);

    CHECK (downloadKind (Status::updateAvailable) == "update");
    CHECK (downloadKind (Status::notInstalled) == "install");
}

TEST_CASE ("Connect: installer magic", "[connect]")
{
    CHECK (hasInstallerMagic ("xar!\x00\x1c", 6, Os::macos));
    CHECK_FALSE (hasInstallerMagic ("<html>", 6, Os::macos));
    CHECK_FALSE (hasInstallerMagic ("xa", 2, Os::macos));
    CHECK (hasInstallerMagic ("MZ\x90", 3, Os::windows));
    CHECK_FALSE (hasInstallerMagic ("{\"error\"", 8, Os::windows));

    TempDir t;
    const auto empty = t.dir.getChildFile ("a.pkg");
    empty.create();
    CHECK_FALSE (looksLikeInstaller (empty, Os::macos));
    const auto pkg = t.dir.getChildFile ("b.pkg");
    pkg.replaceWithText ("xar!rest");
    CHECK (looksLikeInstaller (pkg, Os::macos));
    CHECK_FALSE (looksLikeInstaller (pkg, Os::windows));
}

TEST_CASE ("Connect: requests and launch arguments", "[connect]")
{
    CHECK (isPlausibleEmail ("dj@lalzin.com"));
    CHECK_FALSE (isPlausibleEmail ("dj@lalzin"));
    CHECK_FALSE (isPlausibleEmail ("no at.com"));
    CHECK_FALSE (isPlausibleEmail ("a@b@c.com"));
    CHECK (normaliseCode ("123 456") == "123456");
    CHECK (normaliseCode ("12345").isEmpty());
    CHECK (normaliseCode ("12345a").isEmpty());

    const auto url = downloadUrl ("https://www.lalzin.com/", "kick-lock", Os::macos, "update", "0.1.12").toString (true);
    CHECK (url == "https://www.lalzin.com/api/connect/download?p=kick-lock&os=macos&kind=update&from=0.1.12");
    CHECK (downloadUrl ("https://x.test", "crackle", Os::windows, "install", {}).toString (true)
           == "https://x.test/api/connect/download?p=crackle&os=windows&kind=install");

    const auto body = juce::JSON::parse (eventBody ("crackle", "0.1.11", "0.1.12", Os::windows, "update_installed"));
    CHECK (body.getProperty ("slug", {}).toString() == "crackle");
    CHECK (body.getProperty ("from", {}).toString() == "0.1.11");
    CHECK (body.getProperty ("to", {}).toString() == "0.1.12");
    CHECK (body.getProperty ("os", {}).toString() == "windows");
    CHECK (body.getProperty ("kind", {}).toString() == "update_installed");
    // anonymous: exactly these five fields, no token, install id or e-mail
    REQUIRE (body.getDynamicObject() != nullptr);
    CHECK (body.getDynamicObject()->getProperties().size() == 5);
    CHECK_FALSE (body.hasProperty ("installId"));
    CHECK_FALSE (body.hasProperty ("token"));
    CHECK_FALSE (body.hasProperty ("email"));
    const auto removed = juce::JSON::parse (eventBody ("ballroom", "0.1.12", {}, Os::macos, "uninstalled"));
    CHECK (removed.getProperty ("from", {}).toString() == "0.1.12");
    CHECK (removed.getProperty ("to", {}).toString().isEmpty());

    CHECK (pluginFromLaunchArgs ("--plugin kick-lock") == "kick-lock");
    CHECK (pluginFromLaunchArgs ("-psn_0_12345 --plugin=crackle") == "crackle");
    CHECK (pluginFromLaunchArgs ("gkconnect://plugin/head-spin") == "head-spin");
    CHECK (pluginFromLaunchArgs ("\"gkconnect://plugin/Ballroom/\"") == "ballroom");
    CHECK (pluginFromLaunchArgs ("gkconnect://plugin/daft-chunk?from=0.1.12") == "daft-chunk");
    CHECK (pluginFromLaunchArgs ("gkconnect://").isEmpty());
    CHECK (pluginFromLaunchArgs ("gkconnect://plugin/../../etc").isEmpty());
    CHECK (pluginFromLaunchArgs ("").isEmpty());
    CHECK (pluginFromLaunchArgs ("--demo").isEmpty());
}
