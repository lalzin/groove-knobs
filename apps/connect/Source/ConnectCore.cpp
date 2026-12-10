#include "ConnectCore.h"

namespace gkc
{
Os currentOs()
{
#if JUCE_WINDOWS
    return Os::windows;
#else
    return Os::macos;
#endif
}

juce::String osKey (Os os)
{
    return os == Os::macos ? "macos" : "windows";
}

int compareVersions (const juce::String& a, const juce::String& b)
{
    auto clean = [] (juce::String v)
    {
        v = v.trim();
        if (v.startsWithIgnoreCase ("v"))
            v = v.substring (1);
        return juce::StringArray::fromTokens (v, ".", "");
    };
    const auto pa = clean (a), pb = clean (b);
    for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
    {
        const int x = i < pa.size() ? pa[i].getIntValue() : 0;
        const int y = i < pb.size() ? pb[i].getIntValue() : 0;
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}

//==============================================================================
const PluginEntry* Catalog::find (const juce::String& slug) const
{
    for (auto& p : plugins)
        if (p.slug == slug)
            return &p;
    return nullptr;
}

std::optional<Catalog> Catalog::parse (const juce::String& json)
{
    juce::var root;
    if (juce::JSON::parse (json, root).failed() || ! root.isObject())
        return std::nullopt;
    const auto list = root.getProperty ("plugins", {});
    if (! list.isArray())
        return std::nullopt;

    Catalog c;
    c.updated = root.getProperty ("updated", {}).toString();
    const auto connect = root.getProperty ("connect", {});
    c.connectVersion = connect.getProperty ("version", {}).toString();
    c.connectMacUrl = connect.getProperty ("macos", {}).toString();
    c.connectWindowsUrl = connect.getProperty ("windows", {}).toString();
    const auto manifest = root.getProperty ("manifest", {});
    c.manifestText = manifest.getProperty ("text", {}).toString();
    c.manifestSignature = manifest.getProperty ("signature", {}).toString();

    for (const auto& item : *list.getArray())
    {
        PluginEntry p;
        p.slug = item.getProperty ("slug", {}).toString().trim();
        p.name = item.getProperty ("name", {}).toString().trim();
        if (p.slug.isEmpty() || p.name.isEmpty())
            continue;
        p.version = item.getProperty ("version", {}).toString().trim();
        p.tagline = item.getProperty ("tagline", {}).toString();
        p.page = item.getProperty ("page", {}).toString();
        const auto os = item.getProperty ("os", {});
        // "os": { "macos": true, "windows": true } (a missing os object = both)
        p.onMac = os.isObject() ? (bool) os.getProperty ("macos", false) : true;
        p.onWindows = os.isObject() ? (bool) os.getProperty ("windows", false) : true;
        if (const auto* bundles = item.getProperty ("bundles", {}).getArray())
            for (const auto& b : *bundles)
                if (b.toString().trim().isNotEmpty())
                    p.bundles.add (b.toString().trim());
        if (p.bundles.isEmpty())
            p.bundles.add (p.name);
        if (const auto* log = item.getProperty ("changelog", {}).getArray())
        {
            for (const auto& e : *log)
            {
                ChangelogEntry ce;
                ce.version = e.getProperty ("version", {}).toString();
                ce.date = e.getProperty ("date", {}).toString();
                if (const auto* notes = e.getProperty ("notes", {}).getArray())
                    for (const auto& n : *notes)
                        ce.notes.add (n.toString());
                if (ce.version.isNotEmpty() || ! ce.notes.isEmpty())
                    p.changelog.push_back (std::move (ce));
            }
        }
        c.plugins.push_back (std::move (p));
    }
    return c;
}

//==============================================================================
juce::String versionFromInfoPlist (const juce::String& plistXml)
{
    const auto xml = juce::XmlDocument::parse (plistXml);
    if (xml == nullptr)
        return {};
    const auto* dict = xml->hasTagName ("dict") ? xml.get() : xml->getChildByName ("dict");
    if (dict == nullptr)
        return {};
    juce::String shortVersion, bundleVersion;
    for (auto* e = dict->getFirstChildElement(); e != nullptr; e = e->getNextElement())
    {
        if (! e->hasTagName ("key"))
            continue;
        const auto key = e->getAllSubText().trim();
        auto* value = e->getNextElement();
        if (value == nullptr || ! value->hasTagName ("string"))
            continue;
        if (key == "CFBundleShortVersionString")
            shortVersion = value->getAllSubText().trim();
        else if (key == "CFBundleVersion")
            bundleVersion = value->getAllSubText().trim();
    }
    return shortVersion.isNotEmpty() ? shortVersion : bundleVersion;
}

juce::String versionFromModuleInfo (const juce::String& json)
{
    const auto at = json.indexOf ("\"Version\"");
    if (at < 0)
        return {};
    auto rest = json.substring (at + 9).trimStart();
    if (! rest.startsWithChar (':'))
        return {};
    rest = rest.substring (1).trimStart();
    if (! rest.startsWithChar ('"'))
        return {};
    return rest.substring (1).upToFirstOccurrenceOf ("\"", false, false).trim();
}

juce::Array<juce::File> defaultPluginFolders (Os os)
{
    juce::Array<juce::File> folders;
    if (os == Os::macos)
    {
#if JUCE_MAC
        const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
        folders.add (juce::File ("/Library/Audio/Plug-Ins/VST3"));
        folders.add (juce::File ("/Library/Audio/Plug-Ins/Components"));
        folders.add (home.getChildFile ("Library/Audio/Plug-Ins/VST3"));
        folders.add (home.getChildFile ("Library/Audio/Plug-Ins/Components"));
#endif
    }
    else
    {
#if JUCE_WINDOWS
        // the installers write to {commoncf64}\VST3 (installer/windows/*.iss)
        auto common = juce::SystemStats::getEnvironmentVariable ("CommonProgramW6432", {});
        if (common.isEmpty())
            common = juce::SystemStats::getEnvironmentVariable ("CommonProgramFiles", "C:\\Program Files\\Common Files");
        folders.add (juce::File (common).getChildFile ("VST3"));
#endif
    }
    return folders;
}

juce::String readBundleVersion (const juce::File& bundle, Os os, const BinaryVersionReader& binaryReader)
{
    if (os == Os::macos)
    {
        const auto plist = bundle.getChildFile ("Contents").getChildFile ("Info.plist");
        return plist.existsAsFile() ? versionFromInfoPlist (plist.loadFileAsString()) : juce::String();
    }

    // Windows: a VST3 bundle folder (JUCE writes moduleinfo.json), or a
    // legacy single-file .vst3
    if (bundle.existsAsFile())
        return binaryReader ? binaryReader (bundle) : juce::String();
    const auto contents = bundle.getChildFile ("Contents");
    const auto info = contents.getChildFile ("Resources").getChildFile ("moduleinfo.json");
    if (info.existsAsFile())
        if (auto v = versionFromModuleInfo (info.loadFileAsString()); v.isNotEmpty())
            return v;
    if (binaryReader)
        for (auto arch : { "x86_64-win", "arm64ec-win", "arm64x-win", "arm64-win" })
        {
            const auto bin = contents.getChildFile (arch).getChildFile (bundle.getFileName());
            if (bin.existsAsFile())
                if (auto v = binaryReader (bin); v.isNotEmpty())
                    return v;
        }
    return {};
}

InstalledInfo detectInstalled (const PluginEntry& plugin, const juce::Array<juce::File>& folders, Os os,
                               const BinaryVersionReader& binaryReader)
{
    InstalledInfo info;
    const juce::StringArray extensions = os == Os::macos ? juce::StringArray { ".vst3", ".component" } : juce::StringArray { ".vst3" };
    juce::String mainVersion, anyVersion;
    juce::StringArray seenNames;

    for (int i = 0; i < plugin.bundles.size(); ++i)
    {
        for (const auto& ext : extensions)
        {
            const auto fileName = plugin.bundles[i] + ext;
            int copiesOfThis = 0;
            for (const auto& folder : folders)
            {
                const auto f = folder.getChildFile (fileName);
                if (! f.exists())
                    continue;
                FoundBundle fb { f, readBundleVersion (f, os, binaryReader) };
                ++copiesOfThis;
                auto& best = i == 0 ? mainVersion : anyVersion;
                if (fb.version.isNotEmpty() && (best.isEmpty() || compareVersions (fb.version, best) > 0))
                    best = fb.version;
                info.copies.push_back (std::move (fb));
            }
            if (copiesOfThis > 1)
                info.duplicates = true;
        }
    }
    info.version = mainVersion.isNotEmpty() ? mainVersion : anyVersion;
    return info;
}

//==============================================================================
Status computeStatus (const PluginEntry& plugin, const juce::String& installedVersion, bool installed, Os os)
{
    if (! installed)
        return plugin.availableOn (os) ? Status::notInstalled : Status::unavailableOnOs;
    if (! plugin.availableOn (os))
        return Status::upToDate; // nothing to download for this OS anyway
    // installed but unreadable version: offer the update (a reinstall)
    if (installedVersion.isEmpty())
        return Status::updateAvailable;
    if (plugin.version.isNotEmpty() && compareVersions (plugin.version, installedVersion) > 0)
        return Status::updateAvailable;
    return Status::upToDate;
}

juce::String downloadKind (Status s)
{
    return s == Status::updateAvailable ? "update" : "install";
}

//==============================================================================
bool hasInstallerMagic (const void* data, size_t size, Os os)
{
    const auto* b = static_cast<const char*> (data);
    if (os == Os::macos)
        return size >= 4 && b[0] == 'x' && b[1] == 'a' && b[2] == 'r' && b[3] == '!';
    return size >= 2 && b[0] == 'M' && b[1] == 'Z';
}

bool looksLikeInstaller (const juce::File& file, Os os)
{
    if (! file.existsAsFile() || file.getSize() <= 0)
        return false;
    juce::FileInputStream in (file);
    if (! in.openedOk())
        return false;
    char head[4] {};
    const auto n = in.read (head, (int) sizeof (head));
    return n > 0 && hasInstallerMagic (head, (size_t) n, os);
}

juce::String installerExtension (Os os)
{
    return os == Os::macos ? ".pkg" : ".exe";
}

//==============================================================================
bool isPlausibleEmail (const juce::String& email)
{
    const auto e = email.trim();
    const auto at = e.indexOfChar ('@');
    return at > 0 && at == e.lastIndexOfChar ('@') && e.substring (at + 1).containsChar ('.') && ! e.containsAnyOf (" \t\r\n")
           && ! e.endsWithChar ('.') && e.length() <= 254;
}

juce::String normaliseCode (const juce::String& code)
{
    const auto digits = code.removeCharacters (" \t-");
    if (digits.length() != 6 || ! digits.containsOnly ("0123456789"))
        return {};
    return digits;
}

juce::URL downloadUrl (const juce::String& base, const juce::String& slug, Os os, const juce::String& kind,
                       const juce::String& fromVersion, const juce::String& format)
{
    auto url = juce::URL (base.trimCharactersAtEnd ("/") + "/api/connect/download")
                   .withParameter ("p", slug)
                   .withParameter ("os", osKey (os))
                   .withParameter ("kind", kind);
    if (fromVersion.isNotEmpty())
        url = url.withParameter ("from", fromVersion);
    if (format.isNotEmpty())
        url = url.withParameter ("format", format);
    return url;
}

juce::String eventBody (const juce::String& slug, const juce::String& fromVersion, const juce::String& toVersion, Os os,
                        const juce::String& kind)
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("slug", slug);
    o->setProperty ("from", fromVersion);
    o->setProperty ("to", toVersion);
    o->setProperty ("os", osKey (os));
    o->setProperty ("kind", kind);
    return juce::JSON::toString (juce::var (o), true);
}

juce::String pluginFromLaunchArgs (const juce::String& commandLine)
{
    auto sanitise = [] (juce::String s)
    {
        s = s.unquoted().trim().toLowerCase();
        s = s.upToFirstOccurrenceOf ("?", false, false).upToFirstOccurrenceOf ("#", false, false).trimCharactersAtEnd ("/");
        return s.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789-_") ? s : juce::String();
    };

    juce::StringArray args;
    args.addTokens (commandLine, true);
    args.removeEmptyStrings();
    for (int i = 0; i < args.size(); ++i)
    {
        const auto a = args[i].unquoted().trim();
        if (a == "--plugin" && i + 1 < args.size())
            return sanitise (args[i + 1]);
        if (a.startsWith ("--plugin="))
            return sanitise (a.fromFirstOccurrenceOf ("=", false, false));
        if (a.startsWithIgnoreCase ("gkconnect:"))
        {
            // gkconnect://plugin/<slug>  (gkconnect:// alone opens the app)
            const auto path = a.fromFirstOccurrenceOf (":", false, false).trimCharactersAtStart ("/");
            if (path.startsWithIgnoreCase ("plugin/"))
                return sanitise (path.fromFirstOccurrenceOf ("/", false, false));
            return {};
        }
    }
    return {};
}
} // namespace gkc
