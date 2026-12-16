#pragma once

#include <groove_core/groove_core.h>
#include "CrackleChain.h"
#include "GrainMap.h"

namespace crackle
{
/** UI telemetry (lock-free). */
struct Telemetry
{
    std::atomic<int> crackles { 0 }, dropouts { 0 }; // counters since prepare
    std::atomic<float> noiseLevel { 0.0f };          // the added noises' envelope (the GRAIN ring)
    std::atomic<float> crush { 0.0f }, wow { 0.0f }; // the amounts in use
};

/** CRACKLE's engine: the chain (CrackleChain.h), each effect's amount from
    its knob or, while that knob is on AUTO, from GRAIN (GrainMap.h); MIX
    against the dry signal delayed like the chain; VOL.

        in ─┬─> band ─> wow / flutter ─> saturation (2x) ─> crush ─> radio
            │     ─> + hiss, vinyl, radio static (NOISE) ─> dropouts ──┐
            └─> delayed like the chain ──────────────────── MIX ───────┘
    VOL is the frame's output gain (OneKnobConfig::outputGainKnob): it acts at
    GRAIN 0 too, and its 0 dB is exactly transparent. */
class CrackleDsp final : public gk::OneKnobEngine
{
public:
    // the small knobs, in OneKnobConfig order
    enum Knob { mixKnob, bandKnob, wowKnob, flutterKnob, hissKnob, saturationKnob, vinylKnob, dropoutKnob, crushKnob, radioKnob,
                noiseKnob, focusLowKnob, focusHighKnob, levelKnob, numKnobs };
    /** The effects that follow GRAIN while on AUTO (switch i = knob bandKnob + i). */
    static constexpr int firstEffect = bandKnob, numEffects = radioKnob - bandKnob + 1;
    static constexpr int typeChoice = 0, ageChoice = 1;

    void setPresets (const gk::PresetManager&) override {}
    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    int getLatencySamples() const override { return Chain::latencySamples; }
    void setPreset (int) override {}
    void setKnobs (const float* values, int n) override;
    void setChoices (const int* indices, int n) override { satType = n > typeChoice ? (SatType) juce::jlimit (0, (int) SatType::count - 1, indices[typeChoice]) : SatType::tape; }
    void setSwitches (const bool* on, int n) override;
    void processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing) override;

    std::uint32_t getSeed() const noexcept { return seed.load(); }
    /** This instance's random sequence (kept in the state; "New dust" picks a
        new one). It restarts from the seed at prepare and when the host's
        transport starts (a bounce from the same place plays the same
        crackles), not when the engine is reset (GRAIN leaving 0, bypass). */
    void setSeed (std::uint32_t newSeed) noexcept
    {
        seed.store (newSeed == 0u ? 1u : newSeed);
        reseedPending.store (true);
    }
    /** "Noise only": the output is the noises the chain adds (hiss, vinyl,
        static), without the music; 20 ms crossfades. Not saved. */
    void setNoiseOnly (bool shouldSolo) noexcept { noiseOnly.store (shouldSolo); }
    bool isNoiseOnly() const noexcept { return noiseOnly.load(); }

    /** AGE (CrackleProcessor::amountTargetFor): how far the song has aged,
        0..1, for the next block (1 = AGE off or done). The effects on AUTO
        already follow the aged GRAIN; the ones set by hand are scaled by it,
        so they age too instead of jumping in with the first bit of GRAIN.
        Audio thread. */
    void setAgeRamp (float ramp) noexcept { ageRamp = juce::jlimit (0.0f, 1.0f, ramp); }

    /** The amount an effect plays at: its knob, or GRAIN's curve on AUTO. */
    static float effectAmount (int knob, float grain, float knobValue, bool automatic) noexcept;
    Telemetry& getTelemetry() noexcept { return telemetry; }

private:
    Chain chain;
    std::array<float, numKnobs> knobs {};
    std::array<bool, numEffects> autos {};
    SatType satType = SatType::tape;
    // the dry path, delayed like the chain (MIX)
    std::array<std::vector<float>, 2> dry;
    int dryPos = 0;
    std::vector<float> mono, scratchL, scratchR; // (a mono input's second channel; the input kept for MIX)
    std::vector<float> noiseL, noiseR;            // the added noises (Chain::noiseOut)
    gk::LinearSmoother mix, solo;
    std::atomic<std::uint32_t> seed { Chain::legacySeed };
    std::atomic<bool> reseedPending { false }, noiseOnly { false };
    bool wasPlaying = false;
    float ageRamp = 1.0f;
    double sr = 48000.0;
    float noiseEnv = 0.0f;
    Telemetry telemetry;
};
} // namespace crackle
