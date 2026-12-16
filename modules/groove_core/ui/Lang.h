#pragma once
// The suite's texts in French or English, by the system's language (French when
// the user or display language is French, else English). GK_LANG=fr / en forces
// one (screenshots, tests).
//
// Write gk::tr ("French", "English"). The French is UTF-8 written with \x escapes
// for anything that is not ASCII (the Windows build reads sources as ASCII), e.g.
// "r\xc3\xa9glage" for "réglage"; split the literal after an escape followed by
// a hex-looking letter: "mesur\xc3\xa9" "e".
//
// Translated: tooltips, messages, help, menus. Never: parameter names and IDs
// (hosts and sessions), preset names, the short labels on the knobs (MIX, VOL...).

#include "GuideOverlay.h"

namespace gk
{
inline bool useFrench() { return GuideOverlay::useFrench(); }

/** French or English (both UTF-8). */
inline juce::String tr (const char* frUtf8, const char* enUtf8)
{
    return juce::String::fromUTF8 (useFrench() ? frUtf8 : enUtf8);
}
} // namespace gk
