#pragma once

#include "IVoiceAnalyzer.h"
#include "../dsp/SvfEq.h"

namespace sp
{
/** v1 analysis: level statistics of the voice (fast / short / long RMS,
    peak, crest factor, activity). The spectral measures (centroid, pitch,
    resonances) come with the adaptive-engine step. */
class Analyzer final : public IVoiceAnalyzer
{
public:
    /** Below this short RMS the voice is considered silent (the long level
        and everything adaptive freeze, so pauses do not pull the chain). */
    static constexpr float silenceGateDb = -55.0f;

    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void analyze (const float* mono, int numSamples) override;
    const VoiceProfile& profile() const noexcept override { return prof; }

private:
    double sr = 48000.0;
    float fastCoeff = 0, shortCoeff = 0, longCoeff = 0, peakRelease = 0;
    float fastMs = 0, shortMs = 0, longMs = 0, peak = 0;
    bool longPrimed = false;
    VoiceProfile prof;
};
} // namespace sp
