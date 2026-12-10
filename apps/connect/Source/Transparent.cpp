#include "Transparent.h"

#include <cstdio>

#if JUCE_MAC
 #include <cerrno>
 #include <sys/xattr.h>
#endif

namespace gkc::tx
{
//==============================================================================
RsaPublicKey RsaPublicKey::fromHex (const juce::String& modulusHex, const juce::String& exponentHex)
{
    RsaPublicKey k;
    auto clean = [] (juce::String s)
    {
        s = s.trim();
        if (s.startsWithIgnoreCase ("Modulus="))
            s = s.fromFirstOccurrenceOf ("=", false, false);
        if (s.startsWithIgnoreCase ("0x"))
            s = s.substring (2);
        return s.removeCharacters (" :\r\n\t");
    };
    const auto n = clean (modulusHex), e = clean (exponentHex);
    if (n.isEmpty() || e.isEmpty() || ! n.containsOnly ("0123456789abcdefABCDEF") || ! e.containsOnly ("0123456789abcdefABCDEF"))
        return k;
    k.n.parseString (n, 16);
    k.e.parseString (e, 16);
    return k;
}

bool RsaPublicKey::valid() const
{
    return n.getHighestBit() + 1 >= 2048 && n[0] && e[0] && e.compare (juce::BigInteger (1)) > 0;
}

namespace
{
    /** Big-endian bytes -> BigInteger. */
    juce::BigInteger fromBigEndian (const juce::uint8* bytes, size_t size)
    {
        juce::BigInteger v;
        for (size_t i = 0; i < size; ++i)
            v.setBitRangeAsInt ((int) ((size - 1 - i) * 8), 8, bytes[i]);
        return v;
    }

    /** BigInteger -> exactly `size` big-endian bytes. */
    juce::MemoryBlock toBigEndian (const juce::BigInteger& v, size_t size)
    {
        juce::MemoryBlock out (size, true);
        auto* b = static_cast<juce::uint8*> (out.getData());
        for (size_t i = 0; i < size; ++i)
            b[i] = (juce::uint8) v.getBitRangeAsInt ((int) ((size - 1 - i) * 8), 8);
        return out;
    }
} // namespace

bool verifyRsaSha256 (const void* data, size_t size, const juce::MemoryBlock& signature, const RsaPublicKey& key)
{
    if (! key.valid())
        return false;
    const auto k = (size_t) ((key.n.getHighestBit() + 8) / 8); // modulus length in bytes
    // DigestInfo of SHA-256 (RFC 8017, 9.2 note 1)
    static const juce::uint8 digestInfo[] = { 0x30, 0x31, 0x30, 0x0d, 0x06, 0x09, 0x60, 0x86, 0x48, 0x01,
                                              0x65, 0x03, 0x04, 0x02, 0x01, 0x05, 0x00, 0x04, 0x20 };
    const size_t tLen = sizeof (digestInfo) + 32;
    if (signature.getSize() != k || k < tLen + 11)
        return false;

    auto s = fromBigEndian (static_cast<const juce::uint8*> (signature.getData()), signature.getSize());
    if (s.compare (key.n) >= 0)
        return false;
    s.exponentModulo (key.e, key.n);
    const auto em = toBigEndian (s, k);

    // EM = 0x00 0x01 FF..FF 0x00 DigestInfo H
    juce::MemoryBlock expected (k, false);
    auto* x = static_cast<juce::uint8*> (expected.getData());
    x[0] = 0x00;
    x[1] = 0x01;
    const size_t psLen = k - tLen - 3;
    std::fill (x + 2, x + 2 + psLen, (juce::uint8) 0xff);
    x[2 + psLen] = 0x00;
    std::copy (std::begin (digestInfo), std::end (digestInfo), x + 3 + psLen);
    const auto hash = juce::SHA256 (data, size).getRawData();
    if (hash.getSize() != 32)
        return false;
    std::memcpy (x + 3 + psLen + sizeof (digestInfo), hash.getData(), 32);
    return em == expected;
}

//==============================================================================
const ManifestItem* Manifest::find (const juce::String& slug, Os os, const juce::String& format) const
{
    for (auto& i : items)
        if (i.slug == slug && i.os == osKey (os) && i.format == format)
            return &i;
    return nullptr;
}

std::optional<Manifest> Manifest::parse (const juce::String& text)
{
    if (text.containsChar ('\r'))
        return std::nullopt;
    auto lines = juce::StringArray::fromLines (text);
    while (! lines.isEmpty() && lines[lines.size() - 1].isEmpty())
        lines.remove (lines.size() - 1);
    if (lines.isEmpty() || lines[0] != manifestHeader)
        return std::nullopt;

    Manifest m;
    for (int i = 1; i < lines.size(); ++i)
    {
        const auto parts = juce::StringArray::fromTokens (lines[i], " ", "");
        if (parts.size() != 6)
            return std::nullopt;
        ManifestItem it;
        it.slug = parts[0];
        it.version = parts[1];
        it.os = parts[2];
        it.format = parts[3];
        it.sha256 = parts[4];
        const auto size = parts[5];
        if (it.slug.isEmpty() || it.slug.length() > 60 || ! it.slug.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-"))
            return std::nullopt;
        if (it.version.isEmpty() || it.version.length() > 30 || ! it.version.containsOnly ("0123456789."))
            return std::nullopt;
        if (it.os != "macos" && it.os != "windows")
            return std::nullopt;
        if (it.format != formatInstaller && it.format != formatBundles)
            return std::nullopt;
        if (! isSha256Hex (it.sha256))
            return std::nullopt;
        if (size.isEmpty() || size.length() > 15 || ! size.containsOnly ("0123456789"))
            return std::nullopt;
        it.size = size.getLargeIntValue();
        m.items.push_back (std::move (it));
    }
    return m;
}

std::optional<Manifest> Manifest::verify (const juce::String& text, const juce::String& signatureBase64, const RsaPublicKey& key)
{
    juce::MemoryOutputStream sig;
    if (text.isEmpty() || signatureBase64.isEmpty() || ! juce::Base64::convertFromBase64 (sig, signatureBase64.trim()))
        return std::nullopt;
    const auto bytes = text.toRawUTF8();
    if (! verifyRsaSha256 (bytes, std::strlen (bytes), sig.getMemoryBlock(), key))
        return std::nullopt;
    return parse (text);
}

//==============================================================================
juce::String sha256Hex (const juce::File& file)
{
    if (! file.existsAsFile())
        return {};
    juce::FileInputStream in (file);
    if (! in.openedOk())
        return {};
    return juce::SHA256 (in).toHexString().toLowerCase();
}

bool isSha256Hex (const juce::String& s)
{
    return s.length() == 64 && s.containsOnly ("0123456789abcdef");
}

FileCheck checkFile (const juce::File& file, juce::int64 size, const juce::String& sha256)
{
    if (! file.existsAsFile())
        return FileCheck::missing;
    if (size > 0 && file.getSize() != size)
        return FileCheck::badSize;
    const auto h = sha256Hex (file);
    return h.isNotEmpty() && h == sha256.toLowerCase() ? FileCheck::ok : FileCheck::badHash;
}

bool looksLikeZip (const juce::File& file)
{
    juce::FileInputStream in (file);
    if (! in.openedOk())
        return false;
    char head[4] {};
    return in.read (head, 4) == 4 && head[0] == 'P' && head[1] == 'K' && head[2] == 3 && head[3] == 4;
}

bool clearQuarantine ([[maybe_unused]] const juce::File& root)
{
#if JUCE_MAC
    bool ok = true;
    auto clear = [&ok] (const juce::File& f)
    {
        if (removexattr (f.getFullPathName().toRawUTF8(), "com.apple.quarantine", XATTR_NOFOLLOW) != 0 && errno != ENOATTR)
            ok = false;
    };
    if (! root.exists())
        return true;
    clear (root);
    if (root.isDirectory())
        for (const auto& entry : juce::RangedDirectoryIterator (root, true, "*", juce::File::findFilesAndDirectories, juce::File::FollowSymlinks::no))
            clear (entry.getFile());
    return ok;
#else
    return true;
#endif
}

//==============================================================================
SwapOps defaultSwapOps()
{
    SwapOps ops;
    ops.rename = [] (const juce::File& from, const juce::File& to)
    {
        if (! from.exists() || to.exists())
            return false;
        return std::rename (from.getFullPathName().toRawUTF8(), to.getFullPathName().toRawUTF8()) == 0;
    };
    ops.discard = [] (const juce::File& f) { return (f.moveToTrash() && ! f.exists()) || f.deleteRecursively(); };
    return ops;
}

juce::File backupFor (const juce::File& dest)
{
    return dest.getSiblingFile (dest.getFileName() + ".gkc-old");
}

SwapResult swapIntoPlace (const std::vector<Move>& moves, const SwapOps& ops)
{
    struct Done
    {
        Move m;
        juce::File backup;
        bool hadOld = false, placed = false;
    };
    std::vector<Done> done;
    SwapResult r;

    auto rollback = [&]
    {
        for (auto it = done.rbegin(); it != done.rend(); ++it)
        {
            if (it->placed && ! ops.rename (it->m.dest, it->m.staged))
                r.error << "; rollback: " << it->m.dest.getFullPathName() << " not removed";
            if (it->hadOld && ! ops.rename (it->backup, it->m.dest))
                r.error << "; rollback: " << it->backup.getFullPathName() << " not restored";
        }
    };

    for (const auto& m : moves)
    {
        Done d { m, backupFor (m.dest), m.dest.exists(), false };
        if (d.hadOld)
        {
            // a backup left by an interrupted run: out of the way first
            if (d.backup.exists() && ! ops.discard (d.backup))
            {
                r.error = "old backup in the way: " + d.backup.getFullPathName();
                rollback();
                return r;
            }
            if (! ops.rename (m.dest, d.backup))
            {
                r.error = "cannot move aside " + m.dest.getFullPathName();
                rollback();
                return r;
            }
        }
        done.push_back (d);
        if (! ops.rename (m.staged, m.dest))
        {
            r.error = "cannot put in place " + m.dest.getFullPathName();
            rollback();
            return r;
        }
        done.back().placed = true;
    }

    for (const auto& d : done)
        if (d.hadOld && ! ops.discard (d.backup))
            r.leftovers.add (d.backup);
    r.ok = true;
    return r;
}

//==============================================================================
bool unzipWithDitto ([[maybe_unused]] const juce::File& zip, [[maybe_unused]] const juce::File& destFolder)
{
#if JUCE_MAC
    juce::ChildProcess p;
    if (! p.start (juce::StringArray { "/usr/bin/ditto", "-x", "-k", zip.getFullPathName(), destFolder.getFullPathName() },
                   juce::ChildProcess::wantStdErr))
        return false;
    p.readAllProcessOutput();
    return p.waitForProcessToFinish (120000) && p.getExitCode() == 0;
#else
    return false;
#endif
}

bool isSafeBundleName (const juce::String& name)
{
    return name.isNotEmpty() && name.length() <= 80 && name.trim() == name && ! name.startsWithChar ('.')
           && name.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ._-") && ! name.contains ("..");
}

InstallResult installBundleZip (const juce::File& zip, const ManifestItem& expected, const juce::StringArray& bundleNames,
                                const juce::File& vst3Folder, const juce::File& componentFolder, const juce::File& stagingBase,
                                const InstallHooks& hooks)
{
    InstallResult r;
    auto fail = [&r] (InstallError e, const juce::String& detail)
    {
        r.error = e;
        r.detail = detail;
        return r;
    };

    // 1. the downloaded file is exactly the one of the signed manifest
    switch (checkFile (zip, expected.size, expected.sha256))
    {
        case FileCheck::ok: break;
        case FileCheck::missing: return fail (InstallError::badDownload, "missing file");
        case FileCheck::badSize: return fail (InstallError::badDownload, "size differs from the manifest");
        case FileCheck::badHash: return fail (InstallError::badDownload, "SHA-256 differs from the manifest");
    }
    if (bundleNames.isEmpty())
        return fail (InstallError::badName, "no bundle");
    for (const auto& n : bundleNames)
        if (! isSafeBundleName (n))
            return fail (InstallError::badName, n);

    // 2. unzip next to the destination (same volume: the swap is a rename)
    if (! stagingBase.createDirectory())
        return fail (InstallError::folderFailed, stagingBase.getFullPathName());
    const auto staging = stagingBase.getNonexistentChildFile ("stage", {}, false);
    if (! staging.createDirectory())
        return fail (InstallError::folderFailed, staging.getFullPathName());
    struct Cleanup
    {
        juce::File dir;
        ~Cleanup() { dir.deleteRecursively(); }
    } cleanup { staging };

    if (! hooks.unzip || ! hooks.unzip (zip, staging))
        return fail (InstallError::unzipFailed, zip.getFileName());

    // 3. the plug-in's bundles, both formats
    std::vector<Move> moves;
    for (const auto& name : bundleNames)
        for (const auto& [ext, folder] : { std::pair<const char*, juce::File> { ".vst3", vst3Folder }, { ".component", componentFolder } })
            if (const auto f = staging.getChildFile (name + ext); f.isDirectory())
                moves.push_back ({ f, folder.getChildFile (name + ext) });
    const bool mainThere = std::any_of (moves.begin(), moves.end(),
                                        [&] (const Move& m) { return m.staged.getFileNameWithoutExtension() == bundleNames[0]; });
    if (moves.empty() || ! mainThere)
        return fail (InstallError::missingBundle, bundleNames[0]);

    // 4. signed by us (Team ID), and the version the manifest announces
    for (const auto& m : moves)
    {
        const auto why = hooks.checkSignature ? hooks.checkSignature (m.staged) : juce::String ("no signature check");
        if (why.isNotEmpty())
            return fail (InstallError::badSignature, m.staged.getFileName() + ": " + why);
        const auto v = readBundleVersion (m.staged, Os::macos, {});
        if (v != expected.version)
            return fail (InstallError::wrongVersion, m.staged.getFileName() + " " + v);
    }

    // 5. no Gatekeeper prompt for a bundle we checked ourselves
    clearQuarantine (staging);

    // 6. swap
    for (const auto& folder : { vst3Folder, componentFolder })
        if (! folder.createDirectory())
            return fail (InstallError::folderFailed, folder.getFullPathName());
    const auto swap = swapIntoPlace (moves, hooks.swap);
    if (! swap.ok)
        return fail (InstallError::swapFailed, swap.error);
    for (const auto& m : moves)
        r.installed.add (m.dest);
    r.leftovers = swap.leftovers;
    return r;
}

//==============================================================================
juce::StringArray runningDaws (const juce::StringArray& runningApps)
{
    struct Known
    {
        const char* idPrefix;
        const char* namePrefix;
        const char* display;
    };
    static const Known known[] = {
        { "com.ableton.live", "Ableton Live", "Ableton Live" },
        { "com.apple.logic", "Logic Pro", "Logic Pro" },
        { "com.bitwig.", "Bitwig Studio", "Bitwig Studio" },
        { "com.cockos.reaper", "REAPER", "REAPER" },
        { "com.image-line.flstudio", "FL Studio", "FL Studio" },
        { "com.steinberg.cubase", "Cubase", "Cubase" },
        { "com.presonus.studioone", "Studio One", "Studio One" },
    };
    juce::StringArray found;
    for (const auto& app : runningApps)
    {
        const auto id = app.containsChar ('\t') ? app.upToFirstOccurrenceOf ("\t", false, false).trim() : juce::String();
        const auto name = app.containsChar ('\t') ? app.fromFirstOccurrenceOf ("\t", false, false).trim() : app.trim();
        for (const auto& k : known)
            if ((id.isNotEmpty() && id.startsWithIgnoreCase (k.idPrefix)) || (name.isNotEmpty() && name.startsWithIgnoreCase (k.namePrefix)))
                found.addIfNotAlreadyThere (k.display);
    }
    return found;
}

namespace
{
    juce::File userPlugIns()
    {
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Plug-Ins");
    }
} // namespace

juce::File userVst3Folder() { return userPlugIns().getChildFile ("VST3"); }
juce::File userComponentsFolder() { return userPlugIns().getChildFile ("Components"); }
juce::File systemVst3Folder() { return juce::File ("/Library/Audio/Plug-Ins/VST3"); }
juce::File systemComponentsFolder() { return juce::File ("/Library/Audio/Plug-Ins/Components"); }
juce::File stagingRoot() { return userPlugIns().getChildFile (".gkconnect-staging"); }

juce::Array<juce::File> systemCopies (const InstalledInfo& info)
{
    juce::Array<juce::File> out;
    for (const auto& c : info.copies)
        if (c.file.getParentDirectory() == systemVst3Folder() || c.file.getParentDirectory() == systemComponentsFolder())
            out.add (c.file);
    return out;
}

//==============================================================================
juce::String shellQuote (const juce::String& s)
{
    return "'" + s.replace ("'", "'\\''") + "'";
}

juce::String appleScriptString (const juce::String& s)
{
    return "\"" + s.replace ("\\", "\\\\").replace ("\"", "\\\"") + "\"";
}

juce::String migrationCommand (const std::vector<MigrationMove>& moves, const juce::Array<juce::File>& allowedFrom,
                               const juce::Array<juce::File>& allowedTo, int uid, int gid, juce::String& error)
{
    error.clear();
    if (moves.empty() || uid <= 0 || gid < 0)
    {
        error = "nothing to move";
        return {};
    }
    juce::StringArray parts;
    for (const auto& m : moves)
    {
        const auto name = m.from.getFileName();
        const auto ext = m.from.getFileExtension();
        if ((ext != ".vst3" && ext != ".component") || ! isSafeBundleName (m.from.getFileNameWithoutExtension()))
        {
            error = "unexpected bundle: " + name;
            return {};
        }
        if (! allowedFrom.contains (m.from.getParentDirectory()) || ! allowedTo.contains (m.to.getParentDirectory())
            || m.to.getFileExtension() != ext || ! isSafeBundleName (m.to.getFileNameWithoutExtension()))
        {
            error = "unexpected folder for " + name;
            return {};
        }
        const auto to = shellQuote (m.to.getFullPathName());
        parts.add ("/bin/mv -n " + shellQuote (m.from.getFullPathName()) + " " + to + " && /usr/sbin/chown -R "
                   + juce::String (uid) + ":" + juce::String (gid) + " " + to);
    }
    return parts.joinIntoString (" && ");
}

juce::String migrationAppleScript (const juce::String& command, const juce::String& prompt)
{
    return "do shell script " + appleScriptString (command) + " with prompt " + appleScriptString (prompt)
           + " with administrator privileges";
}
} // namespace gkc::tx
