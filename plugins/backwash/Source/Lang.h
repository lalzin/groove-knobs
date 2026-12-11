#pragma once
// Backwash 2's texts in French or English: the system's language (French
// when the user or display language is French, else English).

#include <juce_core/juce_core.h>

namespace bw
{
inline bool useFrench()
{
    static const bool french = juce::SystemStats::getUserLanguage().startsWithIgnoreCase ("fr")
                               || juce::SystemStats::getDisplayLanguage().startsWithIgnoreCase ("fr")
                               || juce::SystemStats::getEnvironmentVariable ("GK_LANG", {}).startsWithIgnoreCase ("fr");
    return french && ! juce::SystemStats::getEnvironmentVariable ("GK_LANG", {}).startsWithIgnoreCase ("en");
}

/** French or English (both UTF-8). */
inline juce::String tr (const char* frUtf8, const char* enUtf8)
{
    return juce::String::fromUTF8 (useFrench() ? frUtf8 : enUtf8);
}
} // namespace bw
