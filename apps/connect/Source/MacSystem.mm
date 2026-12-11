// macOS implementation of MacSystem.h (Objective-C++).
#include "MacSystem.h"

#import <AppKit/AppKit.h>
#import <Security/Security.h>
#include <unistd.h>

namespace gkc::macsys
{
juce::String codeRequirement()
{
    return "anchor apple generic and certificate leaf[subject.OU] = \"" + juce::String (teamId) + "\"";
}

namespace
{
    juce::String describe (OSStatus status)
    {
        juce::String text = "OSStatus " + juce::String ((int) status);
        if (CFStringRef msg = SecCopyErrorMessageString (status, nullptr))
        {
            text << " (" << juce::String::fromCFString (msg) << ")";
            CFRelease (msg);
        }
        return text;
    }
} // namespace

juce::String checkCodeSignature (const juce::File& bundle, const juce::String& requirement)
{
    if (! bundle.exists())
        return "missing bundle";
    const auto path = bundle.getFullPathName();
    CFURLRef url = CFURLCreateFromFileSystemRepresentation (kCFAllocatorDefault, (const UInt8*) path.toRawUTF8(),
                                                            (CFIndex) std::strlen (path.toRawUTF8()), bundle.isDirectory());
    if (url == nullptr)
        return "bad path";

    SecStaticCodeRef code = nullptr;
    OSStatus status = SecStaticCodeCreateWithPath (url, kSecCSDefaultFlags, &code);
    CFRelease (url);
    if (status != errSecSuccess || code == nullptr)
        return "not signed: " + describe (status);

    SecRequirementRef req = nullptr;
    CFStringRef reqText = requirement.toCFString();
    status = SecRequirementCreateWithString (reqText, kSecCSDefaultFlags, &req);
    CFRelease (reqText);
    if (status != errSecSuccess || req == nullptr)
    {
        CFRelease (code);
        return "bad requirement: " + describe (status);
    }

    const SecCSFlags flags = kSecCSCheckAllArchitectures | kSecCSStrictValidate | kSecCSCheckNestedCode;
    status = SecStaticCodeCheckValidity (code, flags, req);
    CFRelease (req);
    CFRelease (code);
    return status == errSecSuccess ? juce::String() : describe (status);
}

juce::StringArray runningApplications()
{
    juce::StringArray out;
    @autoreleasepool
    {
        for (NSRunningApplication* app in [[NSWorkspace sharedWorkspace] runningApplications])
        {
            const auto bid = app.bundleIdentifier != nil ? juce::String::fromUTF8 (app.bundleIdentifier.UTF8String) : juce::String();
            const auto name = app.localizedName != nil ? juce::String::fromUTF8 (app.localizedName.UTF8String) : juce::String();
            if (bid.isNotEmpty() || name.isNotEmpty())
                out.add (bid + "\t" + name);
        }
    }
    return out;
}

bool runAppleScript (const juce::String& script, juce::String& error)
{
    juce::ChildProcess p;
    if (! p.start (juce::StringArray { "/usr/bin/osascript", "-e", script }, juce::ChildProcess::wantStdOut | juce::ChildProcess::wantStdErr))
    {
        error = "osascript did not start";
        return false;
    }
    const auto output = p.readAllProcessOutput();
    // the password dialog waits for the user: no short timeout
    if (! p.waitForProcessToFinish (10 * 60 * 1000))
    {
        p.kill();
        error = "timeout";
        return false;
    }
    if (p.getExitCode() != 0)
    {
        error = output.trim();
        return false;
    }
    return true;
}

void refreshAudioUnitCache()
{
    juce::ChildProcess p;
    if (p.start (juce::StringArray { "/usr/bin/killall", "-9", "AudioComponentRegistrar" }, 0))
        p.waitForProcessToFinish (5000);
}

int userId() { return (int) getuid(); }
int groupId() { return (int) getgid(); }
} // namespace gkc::macsys
