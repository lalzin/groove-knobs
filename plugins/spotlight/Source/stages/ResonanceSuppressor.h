#pragma once

#include "../dsp/SvfEq.h"
#include <juce_dsp/juce_dsp.h>

namespace sp
{
/** Dynamic resonance suppressor: up to four narrow bells that find and dip
    the peaks sticking out of the voice's spectrum (a boomy room mode, a
    harsh mic resonance, a nasal ring).

    Detection (feedforward, on the stage's input, mono): a Hann-windowed FFT
    of ~21 ms (1024 points at 48 kHz, ~47 Hz per bin), every half frame.
    Per frame, in dB:
      1. peak envelope: the max over +-0.6 f0 around each bin (f0 = the
         analyser's pitch), then the mean over the same width: the harmonic
         comb becomes a smooth line, a resonance stays a bump;
      2. broad envelope: the mean of that over +-25 % of the frequency;
      3. excess = (1) - (2), averaged over ~250 ms (only what persists).
    The four strongest local maxima of the excess between 200 Hz and 8 kHz
    (at least 1/4 octave apart, the fundamental excluded) above
    `thresholdDb` become the targets of the bands.

    Reduction: per band, a bell (Q `bellQ`) cut by
    depth * (excess - threshold) / rangeDb, at most `depth`. A band follows
    its peak (glide ~80 ms); sent to a far peak, it fades out before moving.
    Gains: attack ~40 ms, release ~250 ms. Coefficients at control rate.
    Everything is allocated in prepare(). No latency. */
class ResonanceSuppressor
{
public:
    static constexpr int maxChannels = 2;
    static constexpr int numBands = 4;
    static constexpr float lowestHz = 200.0f, highestHz = 8000.0f;
    static constexpr float bellQ = 6.0f;
    static constexpr float thresholdDb = 3.0f;   // excess over the envelope before any cut
    static constexpr float rangeDb = 4.0f;       // excess over the threshold that gets the full depth
    static constexpr float gateDb = -60.0f;      // frames under this (RMS) do not update the detection

    struct Targets
    {
        float depthDb = 0.0f;   // largest cut of one band
        float pitchHz = 0.0f;   // fundamental of the voice (0 = unknown): the width of the comb smoothing
    };

    struct Band
    {
        float hz = 1000.0f, db = 0.0f;       // as now (db <= 0)
        float targetHz = 1000.0f, targetDb = 0.0f;
        float pendingHz = 0.0f;              // > 0: move there once faded out
    };

    void prepare (double sampleRate);
    void reset() noexcept;
    void setTargets (const Targets& t) noexcept;
    /** `numSamples` is a control chunk (the engine's 32 samples). */
    void process (float* const* ch, int numChannels, int numSamples) noexcept;

    const Band& getBand (int i) const noexcept { return bands[(size_t) i]; }
    /** The deepest cut now (dB, >= 0). */
    float getReductionDb() const noexcept;
    double getBinHz() const noexcept { return binHz; }

private:
    void analyse() noexcept;
    void assign (const float* peakHz, const float* peakExcess, int numPeaks) noexcept;
    void updateBands (int numSamples) noexcept;

    double sr = 48000.0;
    int fftSize = 1024, hop = 512, fill = 0, writePos = 0;
    double binHz = 46.875;
    int kLo = 4, kHi = 170;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> input, windowTable, fftData, levelDb, peakEnv, smoothEnv, prefix, excess;
    float excessCoeff = 0.0f;
    float depth = 0.0f, pitchHz = 0.0f;
    std::array<Band, numBands> bands;
    std::array<SvfCoeffs, numBands> coeffs;
    std::array<std::array<SvfState, numBands>, maxChannels> state;
};
} // namespace sp
