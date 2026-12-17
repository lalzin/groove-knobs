#pragma once

#include "VoiceProfile.h"

namespace sp
{
/** The analysis behind the adaptive engine. v1 is plain DSP heuristics
    (Analyzer); a heavier analysis (e.g. a trained model) can replace it later
    without touching the stages, as long as it stays real-time safe: no
    allocation, no lock, bounded work per sample. */
class IVoiceAnalyzer
{
public:
    virtual ~IVoiceAnalyzer() = default;
    /** Message thread / prepareToPlay: may allocate. */
    virtual void prepare (double sampleRate, int maxBlockSize) = 0;
    /** Real-time safe. */
    virtual void reset() = 0;
    /** Analyses one block of the mono detection signal. Real-time safe. */
    virtual void analyze (const float* mono, int numSamples) = 0;
    virtual const VoiceProfile& profile() const noexcept = 0;
};
} // namespace sp
