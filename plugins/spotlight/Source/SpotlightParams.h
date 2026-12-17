#pragma once

namespace sp
{
/** Spotlight's parameters besides the frame's (amount = SPOTLIGHT, preset,
    bypass). Indices into OneKnobConfig::knobs / choices / switches. */
namespace params
{
    /** The front panel's five, then the "..." panel's fine settings (each one
        acts on top of the big knob's curve; its default leaves that curve as is). */
    enum Knob { tone, sibilance, doubler, space, output,
                levelTrim, compTrim, lowCut, bodyDb, presenceDb, airDb, driveTrim,
                numKnobs };
    constexpr int firstPanelKnob = levelTrim;
    constexpr float knobDefaults[numKnobs] { 0.5f, 0.5f, 0.25f, 0.2f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f };
    constexpr float outputMinDb = -24.0f, outputMaxDb = 12.0f;
    constexpr float trimMax = 2.0f;          // LEVEL, COMP, DRIVE: 0 (off) .. 200 % of the curve
    constexpr float lowCutMaxHz = 300.0f;    // LOW CUT: under 20 Hz = AUTO (the preset's, later the voice's)
    constexpr float eqTrimDb = 6.0f;         // BODY, PRESENCE, AIR: +- 6 dB on top of the curve

    enum Choice { character, numChoices };
    enum Character { tube, tape, console, numCharacters };

    enum Switch { hq, numSwitches }; // HQ: 4x oversampling of the saturation (2x otherwise)
} // namespace params
} // namespace sp
