#pragma once

// macOS-only system calls of the transparent install (MacSystem.mm):
// code-signature check (Security.framework), running applications
// (NSWorkspace), the one-time move of /Library bundles with the
// administrator password (osascript), the Audio Unit cache refresh.
// On other systems the functions refuse / do nothing (MacSystem.cpp).

#include <juce_core/juce_core.h>

namespace gkc::macsys
{
/** Apple Developer Team ID of LALZIN (Developer ID Application: Alan Marzin). */
inline constexpr const char* teamId = "J7424X5CN3";

/** anchor apple generic and certificate leaf[subject.OU] = "<teamId>":
    signed with a Developer ID certificate of this team. */
juce::String codeRequirement();

/** Empty when the bundle's signature is valid (every architecture, strict,
    nested code) and satisfies `requirement`; else the reason. */
juce::String checkCodeSignature (const juce::File& bundle, const juce::String& requirement);

/** Running GUI applications, "<bundle id>\t<name>" each. */
juce::StringArray runningApplications();

/** Runs /usr/bin/osascript -e <script> (the system asks the administrator
    password). False with the error text when it fails or is cancelled. */
bool runAppleScript (const juce::String& script, juce::String& error);

/** Makes hosts see new Audio Units (killall AudioComponentRegistrar, as the
    installers' postinstall does). */
void refreshAudioUnitCache();

/** The user's uid / gid (for chown after the move). */
int userId();
int groupId();
} // namespace gkc::macsys
