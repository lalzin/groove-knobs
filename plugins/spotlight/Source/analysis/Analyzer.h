#pragma once

#include "IVoiceAnalyzer.h"
#include "../dsp/SvfEq.h"

namespace sp
{
/** v1 analysis, plain DSP:
    - level statistics of the voice (fast / short / long RMS, peak, crest
      factor, activity);
    - pitch: YIN (cumulative mean normalised difference) on the voice
      low-passed at 1.8 kHz and decimated to ~8 kHz, a 32 ms window every
      ~16 ms, 60..1000 Hz, voiced / unvoiced decision;
    - lowest pitch: the 10th percentile of the voiced pitch, tracked over a
      few seconds (stochastic quantile on log2 frequency);
    - brightness ("centroid"): the RMS frequency of the spectrum, exact from
      the energy of the first difference, sqrt (E[d^2] / E[x^2]) = 2 sin (w / 2).
    Every buffer is sized in prepare(): analyze() allocates nothing. */
class Analyzer final : public IVoiceAnalyzer
{
public:
    /** Below this short RMS the voice is considered silent (the long level
        and everything adaptive freeze, so pauses do not pull the chain). */
    static constexpr float silenceGateDb = -55.0f;
    static constexpr float minPitchHz = 60.0f, maxPitchHz = 1000.0f;
    static constexpr float yinThreshold = 0.2f;     // first dip of the CMNDF under this = the period
    static constexpr float voicedMaxCmndf = 0.3f;   // the dip must also be this deep to count as voiced
    static constexpr float lowPercentile = 0.1f;    // "lowest" pitch = 10th percentile

    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void analyze (const float* mono, int numSamples) override;
    const VoiceProfile& profile() const noexcept override { return prof; }

    double getDecimatedRate() const noexcept { return dsr; }

private:
    void runPitch() noexcept;
    void trackLowest (float hz) noexcept;

    double sr = 48000.0;
    float fastCoeff = 0, shortCoeff = 0, longCoeff = 0, peakRelease = 0, brightCoeff = 0;
    float fastMs = 0, shortMs = 0, longMs = 0, peak = 0;
    bool longPrimed = false;

    // brightness
    float prevX = 0, diffMs = 0, sigMs = 0;

    // pitch
    int decim = 6, decimPhase = 0;
    double dsr = 8000.0;
    SvfCoeffs aaCoeffs;
    SvfState aa1, aa2;
    std::vector<float> ring;      // decimated signal, power-of-two size
    int ringMask = 0, ringPos = 0, filled = 0;
    int window = 256, tauMin = 8, tauMax = 134, hop = 128, hopCount = 0;
    std::vector<float> frame, diff;
    std::array<float, 3> recent {}; // last voiced pitches (median of 3 against octave slips)
    int recentCount = 0;
    float log2Lowest = 0.0f;
    bool lowestPrimed = false;

    VoiceProfile prof;
};
} // namespace sp
