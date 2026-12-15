// Tests of the transparent updates (Transparent.h, MacSystem.h): signed
// manifest, SHA-256, install steps and swap / rollback on temp folders,
// quarantine, DAW detection, the /Library move command, and (macOS) the
// code-signature requirement on an ad-hoc-signed bundle.

#include "ConnectCore.h"
#include "MacSystem.h"
#include "Transparent.h"
#include <catch2/catch_test_macros.hpp>

#if JUCE_MAC
 #include <sys/xattr.h>
#endif

using namespace gkc;

namespace
{
juce::File fixture (const char* name)
{
    return juce::File (CONNECT_FIXTURES).getChildFile (name);
}

struct TempDir
{
    juce::File dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("gk_connect_tx_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()), {}, false); // unique: ctest -j runs tests side by side
    TempDir() { dir.createDirectory(); }
    ~TempDir() { dir.deleteRecursively(); }
};

tx::RsaPublicKey fixtureKey()
{
    return tx::RsaPublicKey::fromHex (fixture ("manifest_pub.hex").loadFileAsString());
}

/** A bundle folder with an Info.plist of this version and a marker file. */
juce::File makeBundle (const juce::File& folder, const juce::String& fileName, const juce::String& version)
{
    const auto b = folder.getChildFile (fileName);
    b.getChildFile ("Contents").createDirectory();
    b.getChildFile ("Contents/Info.plist")
        .replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<plist><dict><key>CFBundleShortVersionString</key><string>"
                          + version + "</string></dict></plist>\n");
    b.getChildFile ("Contents/marker.txt").replaceWithText (version);
    return b;
}

juce::String markerOf (const juce::File& bundle)
{
    return bundle.getChildFile ("Contents/marker.txt").loadFileAsString();
}

/** Rename that fails on its n-th call (1-based); 0 = never. */
tx::SwapOps failingOps (int failAt, int& calls)
{
    auto ops = tx::defaultSwapOps();
    auto real = ops.rename;
    ops.rename = [real, failAt, &calls] (const juce::File& a, const juce::File& b)
    {
        ++calls;
        return calls == failAt ? false : real (a, b);
    };
    ops.discard = [] (const juce::File& f) { return f.deleteRecursively(); }; // not the real Trash in tests
    return ops;
}
} // namespace

//==============================================================================
TEST_CASE ("Connect tx: signed manifest, good signature", "[connect][tx]")
{
    const auto key = fixtureKey();
    REQUIRE (key.valid());
    const auto text = fixture ("manifest.txt").loadFileAsString();
    const auto sig = fixture ("manifest.sig").loadFileAsString();

    const auto m = tx::Manifest::verify (text, sig, key);
    REQUIRE (m.has_value());
    REQUIRE (m->items.size() == 2);
    const auto* b = m->find ("kick-lock", Os::macos, tx::formatBundles);
    REQUIRE (b != nullptr);
    CHECK (b->version == "0.1.13");
    CHECK (b->size == 1234);
    CHECK (b->sha256 == juce::String::repeatedString ("a", 64));
    CHECK (m->find ("kick-lock", Os::windows, tx::formatInstaller) != nullptr);
    CHECK (m->find ("kick-lock", Os::windows, tx::formatBundles) == nullptr);
    CHECK (m->find ("crackle", Os::macos, tx::formatBundles) == nullptr);
}

TEST_CASE ("Connect tx: signed manifest, bad signatures are refused", "[connect][tx]")
{
    const auto key = fixtureKey();
    const auto text = fixture ("manifest.txt").loadFileAsString();
    const auto sig = fixture ("manifest.sig").loadFileAsString();

    // one character of the text changed (another SHA-256)
    CHECK_FALSE (tx::Manifest::verify (text.replace ("aaaa", "aaab"), sig, key).has_value());
    // version changed
    CHECK_FALSE (tx::Manifest::verify (text.replace ("0.1.13", "0.1.14"), sig, key).has_value());
    // signature changed
    juce::MemoryOutputStream raw;
    REQUIRE (juce::Base64::convertFromBase64 (raw, sig));
    auto block = raw.getMemoryBlock();
    static_cast<juce::uint8*> (block.getData())[10] ^= 0x01;
    CHECK_FALSE (tx::Manifest::verify (text, juce::Base64::toBase64 (block.getData(), block.getSize()), key).has_value());
    // truncated signature, empty signature, garbage
    CHECK_FALSE (tx::Manifest::verify (text, sig.substring (0, 100), key).has_value());
    CHECK_FALSE (tx::Manifest::verify (text, {}, key).has_value());
    CHECK_FALSE (tx::Manifest::verify (text, "not base64 !!!", key).has_value());
    // another key
    auto hex = fixture ("manifest_pub.hex").loadFileAsString().trim();
    hex = hex.substring (0, hex.length() - 2) + (hex.endsWith ("01") ? "03" : "01");
    CHECK_FALSE (tx::Manifest::verify (text, sig, tx::RsaPublicKey::fromHex (hex)).has_value());
    // no key / weak key
    CHECK_FALSE (tx::RsaPublicKey::fromHex ("").valid());
    CHECK_FALSE (tx::RsaPublicKey::fromHex (juce::String::repeatedString ("f", 256) + "1").valid()); // 1028 bits
    CHECK_FALSE (tx::Manifest::verify (text, sig, tx::RsaPublicKey {}).has_value());
}

TEST_CASE ("Connect tx: manifest text parsing is strict", "[connect][tx]")
{
    const juce::String h = juce::String (tx::manifestHeader) + "\n";
    const auto sha = juce::String::repeatedString ("0f", 32);
    CHECK (tx::Manifest::parse (h).has_value());
    CHECK (tx::Manifest::parse (h + "a-b 1.2.3 macos bundles " + sha + " 10\n").has_value());
    CHECK_FALSE (tx::Manifest::parse ("gk-connect-manifest 2\n").has_value());
    CHECK_FALSE (tx::Manifest::parse (h + "a-b 1.2.3 macos bundles " + sha.toUpperCase() + " 10\n").has_value());
    CHECK_FALSE (tx::Manifest::parse (h + "a-b 1.2.3 linux bundles " + sha + " 10\n").has_value());
    CHECK_FALSE (tx::Manifest::parse (h + "a-b 1.2.3 macos zip " + sha + " 10\n").has_value());
    CHECK_FALSE (tx::Manifest::parse (h + "A_B 1.2.3 macos bundles " + sha + " 10\n").has_value());
    CHECK_FALSE (tx::Manifest::parse (h + "a-b 1.2.3 macos bundles " + sha + " -1\n").has_value());
    CHECK_FALSE (tx::Manifest::parse (h + "a-b 1.2.3 macos bundles " + sha + "\n").has_value());
    CHECK_FALSE (tx::Manifest::parse ("gk-connect-manifest 1\r\na-b 1.2.3 macos bundles " + sha + " 10\r\n").has_value());
}

TEST_CASE ("Connect tx: the catalog carries the manifest", "[connect][tx]")
{
    const auto c = Catalog::parse (R"({"plugins":[],"manifest":{"text":"gk-connect-manifest 1\n","signature":"QUJD"}})");
    REQUIRE (c.has_value());
    CHECK (c->manifestText == "gk-connect-manifest 1\n");
    CHECK (c->manifestSignature == "QUJD");
    CHECK (downloadUrl ("https://x.test", "kick-lock", Os::macos, "update", "0.1.12", "bundles").toString (true).endsWith ("&format=bundles"));
}

//==============================================================================
TEST_CASE ("Connect tx: SHA-256 and size check", "[connect][tx]")
{
    TempDir t;
    const auto f = t.dir.getChildFile ("abc.bin");
    REQUIRE (f.replaceWithText ("abc"));
    const juce::String abc = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    CHECK (tx::sha256Hex (f) == abc);
    CHECK (tx::isSha256Hex (abc));
    CHECK_FALSE (tx::isSha256Hex (abc.toUpperCase()));
    CHECK (tx::checkFile (f, 3, abc) == tx::FileCheck::ok);
    CHECK (tx::checkFile (f, 0, abc) == tx::FileCheck::ok); // size unknown
    CHECK (tx::checkFile (f, 4, abc) == tx::FileCheck::badSize);
    CHECK (tx::checkFile (f, 3, juce::String::repeatedString ("0", 64)) == tx::FileCheck::badHash);
    CHECK (tx::checkFile (t.dir.getChildFile ("none"), 3, abc) == tx::FileCheck::missing);
    CHECK_FALSE (tx::looksLikeZip (f));
    REQUIRE (f.replaceWithData ("PK\x03\x04rest", 8));
    CHECK (tx::looksLikeZip (f));
}

//==============================================================================
TEST_CASE ("Connect tx: swap puts the new bundles in place", "[connect][tx]")
{
    TempDir t;
    const auto staging = t.dir.getChildFile ("staging"), dest = t.dir.getChildFile ("VST3");
    staging.createDirectory();
    dest.createDirectory();
    makeBundle (dest, "Kick Lock.vst3", "0.1.12");
    const std::vector<tx::Move> moves { { makeBundle (staging, "Kick Lock.vst3", "0.1.13"), dest.getChildFile ("Kick Lock.vst3") },
                                        { makeBundle (staging, "Kick Lock Send.vst3", "0.1.13"), dest.getChildFile ("Kick Lock Send.vst3") } };
    int calls = 0;
    const auto r = tx::swapIntoPlace (moves, failingOps (0, calls));
    REQUIRE (r.ok);
    CHECK (markerOf (dest.getChildFile ("Kick Lock.vst3")) == "0.1.13");
    CHECK (markerOf (dest.getChildFile ("Kick Lock Send.vst3")) == "0.1.13");
    CHECK_FALSE (tx::backupFor (dest.getChildFile ("Kick Lock.vst3")).exists());
    CHECK (r.leftovers.isEmpty());
}

TEST_CASE ("Connect tx: a failing step rolls the swap back", "[connect][tx]")
{
    // renames: 1 old KL aside, 2 new KL in, 3 (no old Send) new Send in
    for (int failAt = 1; failAt <= 3; ++failAt)
    {
        CAPTURE (failAt);
        TempDir t;
        const auto staging = t.dir.getChildFile ("staging"), dest = t.dir.getChildFile ("VST3");
        staging.createDirectory();
        dest.createDirectory();
        makeBundle (dest, "Kick Lock.vst3", "0.1.12");
        const auto kl = makeBundle (staging, "Kick Lock.vst3", "0.1.13");
        const auto send = makeBundle (staging, "Kick Lock Send.vst3", "0.1.13");
        const std::vector<tx::Move> moves { { kl, dest.getChildFile ("Kick Lock.vst3") }, { send, dest.getChildFile ("Kick Lock Send.vst3") } };

        int calls = 0;
        const auto r = tx::swapIntoPlace (moves, failingOps (failAt, calls));
        CHECK_FALSE (r.ok);
        CHECK (r.error.isNotEmpty());
        // the old version is back, nothing new left in the plug-in folder
        CHECK (markerOf (dest.getChildFile ("Kick Lock.vst3")) == "0.1.12");
        CHECK_FALSE (dest.getChildFile ("Kick Lock Send.vst3").exists());
        CHECK_FALSE (tx::backupFor (dest.getChildFile ("Kick Lock.vst3")).exists());
        // the new bundles went back to staging
        CHECK (markerOf (kl) == "0.1.13");
        CHECK (markerOf (send) == "0.1.13");
    }
}

TEST_CASE ("Connect tx: install of a bundles zip, every check", "[connect][tx]")
{
    TempDir t;
    const auto zip = t.dir.getChildFile ("KickLock-0.1.13-macOS-bundles.zip");
    REQUIRE (zip.replaceWithText ("pretend zip"));
    tx::ManifestItem item;
    item.slug = "kick-lock";
    item.version = "0.1.13";
    item.os = "macos";
    item.format = tx::formatBundles;
    item.sha256 = tx::sha256Hex (zip);
    item.size = zip.getSize();

    const auto vst3 = t.dir.getChildFile ("Plug-Ins/VST3"), comps = t.dir.getChildFile ("Plug-Ins/Components");
    const auto stagingRoot = t.dir.getChildFile ("Plug-Ins/.gkconnect-staging");
    makeBundle (vst3, "Kick Lock.vst3", "0.1.12");
    const juce::StringArray names { "Kick Lock", "Kick Lock Send" };

    juce::String zipVersion = "0.1.13";
    bool withSend = true;
    tx::InstallHooks hooks;
    hooks.unzip = [&] (const juce::File&, const juce::File& dest)
    {
        for (const auto& n : names)
        {
            if (n == "Kick Lock Send" && ! withSend)
                continue;
            makeBundle (dest, n + ".vst3", zipVersion);
            makeBundle (dest, n + ".component", zipVersion);
        }
        dest.getChildFile ("__MACOSX").createDirectory(); // ignored
        return true;
    };
    juce::StringArray checked;
    juce::String signatureError;
    hooks.checkSignature = [&] (const juce::File& b)
    {
        checked.add (b.getFileName());
        return signatureError;
    };
    hooks.swap.discard = [] (const juce::File& f) { return f.deleteRecursively(); };

    auto install = [&] { return tx::installBundleZip (zip, item, names, vst3, comps, stagingRoot, hooks); };
    auto unchanged = [&]
    {
        CHECK (markerOf (vst3.getChildFile ("Kick Lock.vst3")) == "0.1.12");
        CHECK_FALSE (comps.getChildFile ("Kick Lock.component").exists());
        // staging always cleaned
        CHECK (stagingRoot.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty());
    };

    SECTION ("ok")
    {
        const auto r = install();
        REQUIRE (r.ok());
        CHECK (r.installed.size() == 4);
        CHECK (checked.size() == 4);
        CHECK (markerOf (vst3.getChildFile ("Kick Lock.vst3")) == "0.1.13");
        CHECK (markerOf (comps.getChildFile ("Kick Lock Send.component")) == "0.1.13");
        CHECK (stagingRoot.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty());
    }
    SECTION ("SHA-256 differs")
    {
        item.sha256 = juce::String::repeatedString ("0", 64);
        CHECK (install().error == tx::InstallError::badDownload);
        CHECK (checked.isEmpty());
        CHECK (markerOf (vst3.getChildFile ("Kick Lock.vst3")) == "0.1.12");
    }
    SECTION ("size differs")
    {
        item.size += 1;
        CHECK (install().error == tx::InstallError::badDownload);
    }
    SECTION ("signature refused")
    {
        signatureError = "not ours";
        CHECK (install().error == tx::InstallError::badSignature);
        unchanged();
    }
    SECTION ("version differs from the manifest")
    {
        zipVersion = "0.1.11";
        CHECK (install().error == tx::InstallError::wrongVersion);
        unchanged();
    }
    SECTION ("main bundle missing")
    {
        hooks.unzip = [] (const juce::File&, const juce::File&) { return true; };
        CHECK (install().error == tx::InstallError::missingBundle);
        unchanged();
    }
    SECTION ("unzip fails")
    {
        hooks.unzip = [] (const juce::File&, const juce::File&) { return false; };
        CHECK (install().error == tx::InstallError::unzipFailed);
        unchanged();
    }
    SECTION ("the swap fails half-way")
    {
        int calls = 0;
        auto ops = failingOps (3, calls);
        hooks.swap = ops;
        CHECK (install().error == tx::InstallError::swapFailed);
        unchanged();
    }
    SECTION ("a bundle name with a path is refused")
    {
        CHECK (tx::installBundleZip (zip, item, { "../Evil" }, vst3, comps, stagingRoot, hooks).error == tx::InstallError::badName);
        CHECK_FALSE (tx::isSafeBundleName ("a/b"));
        CHECK_FALSE (tx::isSafeBundleName (".hidden"));
        CHECK (tx::isSafeBundleName ("Kick Lock Send"));
    }
    SECTION ("only the main bundle in the zip is fine")
    {
        withSend = false;
        CHECK (install().ok());
    }
}

//==============================================================================
TEST_CASE ("Connect tx: quarantine removal", "[connect][tx]")
{
    TempDir t;
    const auto b = makeBundle (t.dir, "X.vst3", "1.0.0");
    // nothing to remove: a no-op that succeeds
    CHECK (tx::clearQuarantine (b));
    CHECK (tx::clearQuarantine (t.dir.getChildFile ("missing")));
#if JUCE_MAC
    const auto inner = b.getChildFile ("Contents/marker.txt").getFullPathName();
    const char value[] = "0081;00000000;Test;";
    REQUIRE (setxattr (inner.toRawUTF8(), "com.apple.quarantine", value, sizeof (value) - 1, 0, 0) == 0);
    CHECK (tx::clearQuarantine (b));
    CHECK (getxattr (inner.toRawUTF8(), "com.apple.quarantine", nullptr, 0, 0, 0) < 0);
#endif
}

TEST_CASE ("Connect tx: running DAWs", "[connect][tx]")
{
    const auto daws = tx::runningDaws ({ "com.apple.finder\tFinder", "com.ableton.live\tLive", "com.apple.logic10\tLogic Pro",
                                         "com.steinberg.cubase13\tCubase 13", "com.presonus.studioone6\tStudio One 6",
                                         "\tREAPER", "com.image-line.flstudio\tFL Studio 2024", "com.bitwig.BitwigStudio\tBitwig Studio",
                                         "com.ableton.live\tLive" });
    CHECK (daws == juce::StringArray { "Ableton Live", "Logic Pro", "Cubase", "Studio One", "REAPER", "FL Studio", "Bitwig Studio" });
    CHECK (tx::runningDaws ({ "com.apple.Safari\tSafari", "", "com.lalzin.grooveknobs.connect\tGroove Knobs Connect" }).isEmpty());
    CHECK (tx::runningDaws ({ "Ableton Live 12 Suite" }) == juce::StringArray { "Ableton Live" });
}

#if JUCE_MAC // /Library and the administrator move: macOS only
TEST_CASE ("Connect tx: the /Library move command", "[connect][tx]")
{
    const juce::File sysV ("/Library/Audio/Plug-Ins/VST3"), sysC ("/Library/Audio/Plug-Ins/Components");
    const juce::File userV ("/Users/o'brien \"x\"/Library/Audio/Plug-Ins/VST3"), trash ("/Users/o'brien \"x\"/.Trash");
    juce::String error;

    const auto cmd = tx::migrationCommand ({ { sysV.getChildFile ("Kick Lock.vst3"), userV.getChildFile ("Kick Lock.vst3") } },
                                           { sysV, sysC }, { userV, trash }, 501, 20, error);
    CHECK (error.isEmpty());
    CHECK (cmd == "/bin/mv -n '/Library/Audio/Plug-Ins/VST3/Kick Lock.vst3' '/Users/o'\\''brien \"x\"/Library/Audio/Plug-Ins/VST3/Kick Lock.vst3'"
                  " && /usr/sbin/chown -R 501:20 '/Users/o'\\''brien \"x\"/Library/Audio/Plug-Ins/VST3/Kick Lock.vst3'");

    const auto script = tx::migrationAppleScript (cmd, "Move \"them\"");
    CHECK (script.startsWith ("do shell script \"/bin/mv -n '/Library"));
    CHECK (script.contains ("o'\\\\''brien \\\"x\\\""));
    CHECK (script.endsWith ("with prompt \"Move \\\"them\\\"\" with administrator privileges"));

    // anything else is refused
    CHECK (tx::migrationCommand ({ { juce::File ("/etc/passwd"), userV.getChildFile ("passwd") } }, { sysV, sysC }, { userV }, 501, 20, error).isEmpty());
    CHECK (error.isNotEmpty());
    CHECK (tx::migrationCommand ({ { sysV.getChildFile ("A;rm -rf ~.vst3"), userV.getChildFile ("A.vst3") } }, { sysV }, { userV }, 501, 20, error).isEmpty());
    CHECK (tx::migrationCommand ({ { sysV.getChildFile ("A.vst3"), juce::File ("/tmp/A.vst3") } }, { sysV }, { userV }, 501, 20, error).isEmpty());
    CHECK (tx::migrationCommand ({ { sysV.getChildFile ("A.vst3"), userV.getChildFile ("A.component") } }, { sysV }, { userV }, 501, 20, error).isEmpty());
    CHECK (tx::migrationCommand ({}, { sysV }, { userV }, 501, 20, error).isEmpty());
    CHECK (tx::migrationCommand ({ { sysV.getChildFile ("A.vst3"), userV.getChildFile ("A.vst3") } }, { sysV }, { userV }, 0, 0, error).isEmpty());
}
#endif

//==============================================================================
#if JUCE_MAC
TEST_CASE ("Connect tx: an ad-hoc-signed bundle fails the Team ID requirement", "[connect][tx][mac]")
{
    TempDir t;
    const auto bundle = t.dir.getChildFile ("Adhoc.vst3");
    const auto contents = bundle.getChildFile ("Contents");
    contents.getChildFile ("MacOS").createDirectory();
    REQUIRE (juce::File ("/usr/bin/true").copyFileTo (contents.getChildFile ("MacOS/Adhoc")));
    contents.getChildFile ("MacOS/Adhoc").setExecutePermission (true);
    contents.getChildFile ("Info.plist")
        .replaceWithText ("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" "
                          "\"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\"><dict>"
                          "<key>CFBundleExecutable</key><string>Adhoc</string>"
                          "<key>CFBundleIdentifier</key><string>com.lalzin.test.adhoc</string>"
                          "<key>CFBundlePackageType</key><string>BNDL</string>"
                          "<key>CFBundleShortVersionString</key><string>1.0.0</string></dict></plist>\n");

    // unsigned first: refused
    CHECK (macsys::checkCodeSignature (bundle, macsys::codeRequirement()).isNotEmpty());

    juce::ChildProcess cs;
    REQUIRE (cs.start (juce::StringArray { "/usr/bin/codesign", "--force", "--sign", "-", bundle.getFullPathName() }));
    const auto out = cs.readAllProcessOutput();
    cs.waitForProcessToFinish (30000);
    INFO (out);
    REQUIRE (cs.getExitCode() == 0);

    // the signature itself is valid (its own identifier is satisfied)...
    CHECK (macsys::checkCodeSignature (bundle, "identifier \"com.lalzin.test.adhoc\"").isEmpty());
    // ...but it is not a Developer ID signature of our team
    CHECK (macsys::checkCodeSignature (bundle, macsys::codeRequirement()).isNotEmpty());
    CHECK (macsys::codeRequirement() == "anchor apple generic and certificate leaf[subject.OU] = \"J7424X5CN3\"");

    // the zip of the release scripts (ditto -c -k --keepParent) and the app's
    // unzip (ditto -x -k) keep the signature intact
    const auto zip = t.dir.getChildFile ("bundles.zip");
    juce::ChildProcess dz;
    REQUIRE (dz.start (juce::StringArray { "/usr/bin/ditto", "-c", "-k", "--keepParent", bundle.getFullPathName(), zip.getFullPathName() }));
    dz.waitForProcessToFinish (30000);
    REQUIRE (tx::looksLikeZip (zip));
    const auto out2 = t.dir.getChildFile ("unzipped");
    REQUIRE (out2.createDirectory());
    REQUIRE (tx::unzipWithDitto (zip, out2));
    CHECK (macsys::checkCodeSignature (out2.getChildFile ("Adhoc.vst3"), "identifier \"com.lalzin.test.adhoc\"").isEmpty());

    // a modified bundle fails even its own requirement
    contents.getChildFile ("Info.plist").appendText ("\n");
    CHECK (macsys::checkCodeSignature (bundle, "identifier \"com.lalzin.test.adhoc\"").isNotEmpty());
}
#endif
