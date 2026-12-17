#pragma once

#include <groove_core/groove_core.h>

namespace sp
{
/** Sound design of one preset: how much of each stage the knob brings
    (1 = the reference curve of MacroMapper). Read from the preset JSON:
        "chain": { "leveler": 1, "deess": 1, "comp": 1, ..., "double": 1, "plate": 1, "echo": 1 } */
struct SpotlightPreset
{
    float leveler = 1.0f, deess = 1.0f, comp = 1.0f;
    float hpfHz = 90.0f; // AUTO low cut: before a voice is detected; then a bias (x hpfHz / 90) on the voice's cut-off
    float body = 1.0f, presence = 1.0f, air = 1.0f;                  // EQ gains (weights)
    float sat = 1.0f;                                                 // saturation (weight)
    float res = 1.0f;                                                 // resonance suppressor (weight)
    float dbl = 1.0f, plate = 1.0f, echo = 1.0f;                      // doubler, plate, echo (weights)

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
        p.sat = get ("sat", p.sat);
        p.res = get ("res", p.res);
        p.dbl = get ("double", p.dbl);
        p.plate = get ("plate", p.plate);
        p.echo = get ("echo", p.echo);
        return p;
    }
};
} // namespace sp
