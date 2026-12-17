#pragma once

#include <groove_core/groove_core.h>

namespace sp
{
/** Sound design of one preset: how much of each stage the knob brings
    (1 = the reference curve of MacroMapper). Read from the preset JSON:
        "chain": { "leveler": 1, "deess": 1, "comp": 1, ... } */
struct SpotlightPreset
{
    float leveler = 1.0f, deess = 1.0f, comp = 1.0f;
    float hpfHz = 90.0f; // until the adaptive HPF (step 5): the preset's cut-off
    float body = 1.0f, presence = 1.0f, air = 1.0f;                  // EQ gains (weights)
    float bodyHz = 200.0f, presenceHz = 3200.0f, airHz = 12000.0f;    // EQ frequencies
    float sat = 1.0f;                                                 // saturation (weight)

    static SpotlightPreset fromJson (const juce::var& root)
    {
        SpotlightPreset p;
        const auto chain = root.getProperty ("chain", {});
        auto get = [&chain] (const char* key, float def) {
            const auto v = chain.getProperty (key, {});
            return v.isVoid() ? def : (float) (double) v;
        };
        p.leveler = get ("leveler", p.leveler);
        p.deess = get ("deess", p.deess);
        p.comp = get ("comp", p.comp);
        p.hpfHz = get ("hpfHz", p.hpfHz);
        p.body = get ("body", p.body);
        p.presence = get ("presence", p.presence);
        p.air = get ("air", p.air);
        p.bodyHz = get ("bodyHz", p.bodyHz);
        p.presenceHz = get ("presenceHz", p.presenceHz);
        p.airHz = get ("airHz", p.airHz);
        p.sat = get ("sat", p.sat);
        return p;
    }
};
} // namespace sp
