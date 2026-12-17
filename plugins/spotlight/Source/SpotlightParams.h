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
                deessTrim, deessFreq, bodyHz, presenceHz, airHz,
                reso,       // RESO: depth of the resonance suppressor (step 5), % of the curve
                delayDiv, echoTrim, decay, duck,
                numKnobs };
    constexpr int firstPanelKnob = levelTrim;
    constexpr float knobDefaults[numKnobs] { 0.5f, 0.5f, 0.25f, 0.2f, 0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f,
                                             1.0f, 0.0f, 200.0f, 3200.0f, 12000.0f, 1.0f,
                                             2.0f, 1.0f, 1.2f, 0.5f };
    constexpr float outputMinDb = -24.0f, outputMaxDb = 12.0f;
    constexpr float trimMax = 2.0f;          // LEVEL, COMP, DRIVE: 0 (off) .. 200 % of the curve
    constexpr float lowCutMaxHz = 300.0f;    // LOW CUT: under 20 Hz = AUTO (follows the voice's lowest note)
    constexpr float eqTrimDb = 6.0f;         // BODY, PRESENCE, AIR: +- 6 dB on top of the curve
    constexpr float deessFreqMinHz = 3000.0f, deessFreqMaxHz = 12000.0f; // S FREQ: under 3 kHz = AUTO (follows the "s")
    constexpr float bodyHzMin = 80.0f, bodyHzMax = 400.0f;
    constexpr float presenceHzMin = 1000.0f, presenceHzMax = 8000.0f;
    constexpr float airHzMin = 6000.0f, airHzMax = 18000.0f;
    /** DELAY: the echo's division (a stepped knob), in quarter notes. */
    enum DelayDivision { eighth, dottedEighth, quarter, dottedQuarter, numDelayDivisions };
    constexpr float delayBeats[numDelayDivisions] { 0.5f, 0.75f, 1.0f, 1.5f };
    inline float beatsForDivision (float knob) noexcept
    {
        const int i = knob < 0.5f ? 0 : (knob < 1.5f ? 1 : (knob < 2.5f ? 2 : 3));
        return delayBeats[i];
    }
    constexpr float decayMinSeconds = 0.4f, decayMaxSeconds = 3.0f; // DECAY: the plate's RT60

    enum Choice { character, numChoices };
    enum Character { tube, tape, console, numCharacters };

    enum Switch { hq,      // HQ: 4x oversampling of the saturation (2x otherwise)
                  listen,  // LISTEN: hear only what the de-esser takes away
                  numSwitches };
} // namespace params
} // namespace sp
