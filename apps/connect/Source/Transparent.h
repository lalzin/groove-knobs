#pragma once

// Transparent plug-in updates (macOS first; see README.md "Mises a jour
// transparentes" and DECISIONS.md):
//   - the signed manifest of the catalog (RSASSA-PKCS1-v1_5 / SHA-256 over
//     its exact text) and its lines {slug, version, os, format, sha256, size};
//   - the SHA-256 / size check of a downloaded file;
//   - the install of a "<Name>-<version>-macOS-bundles.zip" into
//     ~/Library/Audio/Plug-Ins/{VST3,Components}: unzip into a staging
//     folder, code-signature check of every bundle (injected), version
//     check, quarantine removal, atomic swap with rollback;
//   - running-DAW detection, and the one-time /Library -> ~/Library move
//     command (built here, run by MacSystem).
// juce_core + juce_cryptography only; the OS calls are injected so that
// apps/connect/tests can cover every step on temp folders.

#include "ConnectCore.h"
#include <juce_cryptography/juce_cryptography.h>

namespace gkc::tx
{
//==============================================================================
// Signed manifest

/** An RSA public key (modulus n, public exponent e). */
struct RsaPublicKey
{
    juce::BigInteger n, e;

    /** Modulus as hexadecimal (openssl rsa -noout -modulus, without "Modulus="),
        exponent in hexadecimal too (65537 = "10001"). */
    static RsaPublicKey fromHex (const juce::String& modulusHex, const juce::String& exponentHex = "10001");
    /** At least 2048 bits, odd exponent > 1. */
    bool valid() const;
};

/** RSASSA-PKCS1-v1_5 with SHA-256 (what Node's crypto.sign("sha256", data,
    rsaKey) and `openssl dgst -sha256 -sign` produce). */
bool verifyRsaSha256 (const void* data, size_t size, const juce::MemoryBlock& signature, const RsaPublicKey& key);

/** The first line of the signed text. */
inline constexpr const char* manifestHeader = "gk-connect-manifest 1";

struct ManifestItem
{
    juce::String slug, version, os, format, sha256;
    /** 0 = unknown (then only the SHA-256 is checked). */
    juce::int64 size = 0;
};

/** The format of a file in the manifest: the installer (.pkg / .exe) or the
    zip of bundles (macOS transparent updates). */
inline constexpr const char* formatInstaller = "installer";
inline constexpr const char* formatBundles = "bundles";

struct Manifest
{
    std::vector<ManifestItem> items;

    const ManifestItem* find (const juce::String& slug, Os os, const juce::String& format) const;

    /** Parses the signed text (LF lines):
          gk-connect-manifest 1
          <slug> <version> <macos|windows> <installer|bundles> <sha256 hex> <size>
        Any malformed line makes the whole manifest invalid. */
    static std::optional<Manifest> parse (const juce::String& text);

    /** Checks the base64 signature over the exact UTF-8 bytes of `text`
        with `key`, then parses it. nullopt on any failure. */
    static std::optional<Manifest> verify (const juce::String& text, const juce::String& signatureBase64, const RsaPublicKey& key);
};

//==============================================================================
// Files

/** Lower-case hex SHA-256 of a file (empty if it cannot be read). */
juce::String sha256Hex (const juce::File& file);
bool isSha256Hex (const juce::String& s);

enum class FileCheck
{
    ok,
    missing,
    badSize,
    badHash
};

/** The file exists, has `size` bytes (unless size <= 0) and this SHA-256. */
FileCheck checkFile (const juce::File& file, juce::int64 size, const juce::String& sha256);

/** A downloaded zip starts with "PK\x03\x04". */
bool looksLikeZip (const juce::File& file);

/** Removes the com.apple.quarantine attribute from `root` and everything
    under it. True when nothing is left (no attribute at all is fine); does
    nothing and returns true on other systems. */
bool clearQuarantine (const juce::File& root);

//==============================================================================
// Swap

struct SwapOps
{
    /** Renames `from` to `to` (same volume); must fail if `to` exists. */
    std::function<bool (const juce::File& from, const juce::File& to)> rename;
    /** Gets rid of an old bundle once the new one is in place (Trash). */
    std::function<bool (const juce::File&)> discard;
};

/** rename(2), refusing an existing target; the Trash (else deletion). */
SwapOps defaultSwapOps();

struct Move
{
    juce::File staged, dest;
};

struct SwapResult
{
    bool ok = false;
    juce::String error;
    /** Old bundles that could not be moved to the Trash (still on disk, renamed). */
    juce::Array<juce::File> leftovers;
};

/** "<dest>.gkc-old": where the old bundle waits during the swap. */
juce::File backupFor (const juce::File& dest);

/** For each move: old bundle -> backup, staged -> dest. Any failure rolls
    every step back (new bundles back to staging, backups back in place).
    On success the backups are discarded. */
SwapResult swapIntoPlace (const std::vector<Move>& moves, const SwapOps& ops);

//==============================================================================
// Install of a bundles zip

enum class InstallError
{
    none,
    badDownload,  // size / SHA-256 differ from the signed manifest
    badName,      // a bundle name that cannot be a file name
    unzipFailed,
    missingBundle,
    badSignature, // code signature / Team ID
    wrongVersion, // Info.plist version differs from the signed manifest
    folderFailed,
    swapFailed
};

struct InstallHooks
{
    /** Empty when the bundle's code signature satisfies the requirement,
        else the reason (MacSystem::checkCodeSignature in the app). */
    std::function<juce::String (const juce::File& bundle)> checkSignature;
    /** Extracts the zip into an empty folder (/usr/bin/ditto -x -k). */
    std::function<bool (const juce::File& zip, const juce::File& destFolder)> unzip;
    SwapOps swap = defaultSwapOps();
};

/** /usr/bin/ditto -x -k <zip> <dest> (false elsewhere than macOS). */
bool unzipWithDitto (const juce::File& zip, const juce::File& destFolder);

struct InstallResult
{
    InstallError error = InstallError::none;
    juce::String detail;
    /** The bundles now in place. */
    juce::Array<juce::File> installed;
    juce::Array<juce::File> leftovers;

    bool ok() const { return error == InstallError::none; }
};

/** Bundle names are file names ("Kick Lock"): no separators, no "..". */
bool isSafeBundleName (const juce::String& name);

/** The whole transparent install of one plug-in (blocking, background thread):
    check -> unzip into stagingRoot/<new folder> -> find "<name>.vst3" and
    "<name>.component" for every name of `bundleNames` -> check signature and
    version -> clear quarantine -> swap into vst3Folder / componentFolder.
    The staging folder is always deleted. stagingRoot must be on the same
    volume as the destination folders. */
InstallResult installBundleZip (const juce::File& zip, const ManifestItem& expected, const juce::StringArray& bundleNames,
                                const juce::File& vst3Folder, const juce::File& componentFolder,
                                const juce::File& stagingRoot, const InstallHooks& hooks);

//==============================================================================
// DAWs and folders

/** The DAWs among running applications, each given as "<bundle id>\t<name>"
    (or just a name): "Ableton Live", "Logic Pro"... once each. */
juce::StringArray runningDaws (const juce::StringArray& runningApps);

/** macOS folders of the transparent install. */
juce::File userVst3Folder();
juce::File userComponentsFolder();
juce::File systemVst3Folder();
juce::File systemComponentsFolder();
/** ~/Library/Audio/Plug-Ins/.gkconnect-staging (same volume, not scanned by hosts). */
juce::File stagingRoot();

/** Copies of the plug-in in the system folders (/Library/...). */
juce::Array<juce::File> systemCopies (const InstalledInfo& info);

//==============================================================================
// One-time move of /Library bundles to ~/Library (administrator password once)

struct MigrationMove
{
    juce::File from, to;
};

/** Quotes for /bin/sh: 'it'\''s'. */
juce::String shellQuote (const juce::String& s);
/** Escapes for an AppleScript string literal ("..." with \\ and \"). */
juce::String appleScriptString (const juce::String& s);

/** The shell command run with administrator privileges: for each move,
    /bin/mv -n '<from>' '<to>' && /usr/sbin/chown -R <uid>:<gid> '<to>'.
    Every `from` must be a safe bundle file name (.vst3 / .component) directly
    in one of `allowedFrom`, every `to` directly in one of `allowedTo`; else
    empty (and `error` set). Nothing else ever goes into the command. */
juce::String migrationCommand (const std::vector<MigrationMove>& moves, const juce::Array<juce::File>& allowedFrom,
                               const juce::Array<juce::File>& allowedTo, int uid, int gid, juce::String& error);

/** The osascript source: do shell script "<command>" with prompt "<prompt>"
    with administrator privileges. */
juce::String migrationAppleScript (const juce::String& command, const juce::String& prompt);
} // namespace gkc::tx
