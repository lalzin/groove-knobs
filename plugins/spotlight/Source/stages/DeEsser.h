#pragma once

#include "../dsp/SvfEq.h"

namespace sp
{
/** Adaptive split-band de-esser.

    Detection (mono): eight constant-Q band-passes log-spaced over 4..10 kHz
    and a 3 kHz low-pass "voice" reference. A sibilant is an instant where
    the high bands dominate the voice band (ratio above a threshold set by
    SIBILANCE). The frequency of the "s" is the strongest band, refined by a
    parabolic fit between its neighbours (log frequency), and glides.

    Reduction: a dynamic bell (Q 1.8) centred on that frequency, cut by the
    gain reduction. Only the sibilant band moves: the rest of the spectrum,
    and the whole signal between the "s", are untouched (never full band). */
class DeEsser
{
public:
    static constexpr int maxChannels = 2;
    static constexpr int numBands = 8;
    static constexpr float lowestHz = 4000.0f, highestHz = 10000.0f;
    static constexpr float bellQ = 1.8f;
    static constexpr int coeffInterval = 16; // samples between bell updates

    struct Targets
    {
        float depthDb = 0.0f;      // largest cut on a strong "s"
        float sensitivity = 0.5f;  // 0..1: threshold of the HF / voice ratio
        float fixedHz = 0.0f;      // > 0: cut there instead of following the "s"
    };

    void prepare (double sampleRate);
    void reset() noexcept;
    void setTargets (const Targets& t) noexcept;
    void process (float* const* ch, int numChannels, int numSamples) noexcept;

    float getReductionDb() const noexcept { return grDb; }
    float getFrequencyHz() const noexcept { return freqHz; }
    static float bandFrequency (int band) noexcept
    {
        return lowestHz * std::pow (highestHz / lowestHz, (float) band / (float) (numBands - 1));
    }

private:
    void updateBell() noexcept;

    double sr = 48000.0;
    std::array<SvfCoeffs, numBands> bandCoeffs;
    std::array<SvfState, numBands> bandState;
    std::array<float, numBands> bandEnv {};
    SvfCoeffs voiceCoeffs;
    SvfState voiceState;
    float voiceEnv = 0;
    float envAtt = 0, envRel = 0, voiceRel = 0, grAtt = 0, grRel = 0, freqCoeff = 0;
    float grDb = 0, freqHz = 6500.0f;
    float fixedHz = 0.0f;
    float depth = 0, thresholdDb = 0;
    int usableBands = numBands, countdown = 0;
    SvfCoeffs bellCoeffs;
    std::array<SvfState, maxChannels> bellState;
};
} // namespace sp
