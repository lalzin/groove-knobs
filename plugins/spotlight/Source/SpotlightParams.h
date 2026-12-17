#pragma once

namespace sp
{
/** Spotlight's parameters besides the frame's (amount = SPOTLIGHT, preset,
    bypass). Indices into OneKnobConfig::knobs / choices / switches. */
namespace params
{
    enum Knob { tone, sibilance, doubler, space, output, numKnobs };
    constexpr float knobDefaults[numKnobs] { 0.5f, 0.5f, 0.25f, 0.2f, 0.0f };
    constexpr float outputMinDb = -24.0f, outputMaxDb = 12.0f;

    enum Choice { character, numChoices };
    enum Character { tube, tape, console, numCharacters };

    enum Switch { hq, numSwitches }; // HQ: 4x oversampling of the saturation (2x otherwise)
} // namespace params
} // namespace sp
