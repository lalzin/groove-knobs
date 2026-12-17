#pragma once

#include <groove_core/groove_core.h>

namespace sp
{
// Provisional guide (step 1). The final texts will come from
// scripts/guides/texts/spotlight.py like the rest of the suite.
inline juce::String spotlightGuideFr()
{
    return juce::String::fromUTF8 (
        "# SPOTLIGHT\n"
        "Tourne le knob pour mettre la voix sous le projecteur. \xc3\x80 0 % elle est intacte, "
        "\xc3\xa0 50 % c'est un traitement de mix pro, \xc3\xa0 100 % elle est en pleine lumi\xc3\xa8re.\n"
        "# EN COURS\n"
        "Version de d\xc3\xa9veloppement : leveler, de-esser et compresseur seulement.\n");
}

inline juce::String spotlightGuideEn()
{
    return juce::String::fromUTF8 (
        "# SPOTLIGHT\n"
        "Turn the knob to put the voice in the spotlight. At 0 % it is untouched, "
        "at 50 % it gets a pro mix treatment, at 100 % it is fully in the light.\n"
        "# WORK IN PROGRESS\n"
        "Development build: leveler, de-esser and compressor only.\n");
}
} // namespace sp
