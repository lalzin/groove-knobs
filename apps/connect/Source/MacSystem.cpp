// Non-macOS stubs of MacSystem.h (MacSystem.mm is the real thing).
#include "MacSystem.h"

namespace gkc::macsys
{
juce::String codeRequirement()
{
    return "anchor apple generic and certificate leaf[subject.OU] = \"" + juce::String (teamId) + "\"";
}

juce::String checkCodeSignature (const juce::File&, const juce::String&)
{
    return "code signatures are only checked on macOS";
}

juce::StringArray runningApplications() { return {}; }

bool runAppleScript (const juce::String&, juce::String& error)
{
    error = "macOS only";
    return false;
}

void refreshAudioUnitCache() {}
int userId() { return -1; }
int groupId() { return -1; }
} // namespace gkc::macsys
