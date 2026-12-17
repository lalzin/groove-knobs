#pragma once

#include "../dsp/SvfEq.h"

namespace sp
{
/** Fast FET-style peak compressor with a parallel mix (stereo-linked).

    Peak detector, hard-ish knee (4 dB), ratio 4:1 .. 8:1, attack ~0.3 ms,
    release 60..150 ms (longer when the reduction is deep, so big hits do not
    pump). The parallel mix keeps the transients' life:
        out = x · ((1 - mix) + mix · g)
    mix 0 = the input, bit for bit. */
class FetComp
{
public:
    static constexpr float kneeDb = 4.0f;

    struct Targets
    {
        float thresholdDb = 0.0f;  // dBFS after the gain staging
        float ratio = 4.0f;
        float mix = 0.0f;          // 0..1 share of the compressed signal
    };

    void prepare (double sampleRate);
    void reset() noexcept;
    void setTargets (const Targets& t) noexcept;
    void process (float* const* ch, int numChannels, int numSamples) noexcept;

    /** Effective reduction of the output (the parallel mix included). */
    float getReductionDb() const noexcept { return outGrDb; }

private:
    double sr = 48000.0;
    float attCoeff = 0, relFast = 0, relSlow = 0, mixCoeff = 0, detDecay = 0;
    float env = 0, grDb = 0, outGrDb = 0;
    float threshold = 0, slope = 0, mix = 0, mixNow = 0;
    bool snap = true;
};
} // namespace sp
