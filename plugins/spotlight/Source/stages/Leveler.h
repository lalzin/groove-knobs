#pragma once

#include "../dsp/SvfEq.h"

namespace sp
{
/** Slow "opto" leveler (stereo-linked, after the gain staging, so levels
    are relative to the nominal voice level).

    Gain computer: above `kneeDb` below nominal, the gain reduction grows with
    a slope s = depthDb / 9 (ratio 1 / (1 - s)), so the reduction at the
    nominal level is exactly depthDb and louder phrases get more.
    Ballistics, program dependent like an optical cell:
      - attack 10 ms (a bit faster on punchy, high-crest deliveries);
      - release from 80 ms (after a short peak) to 1.2 s (after a long
        reduction): a "memory" follows the reduction over ~2 s. */
class Leveler
{
public:
    static constexpr int maxChannels = 2;
    static constexpr float detectorSeconds = 0.020f;
    static constexpr float span = 9.0f;          // dB below nominal where leveling starts
    static constexpr float maxSlope = 0.75f;     // ratio 4:1 at most

    struct Targets
    {
        float depthDb = 0.0f;   // reduction at the nominal voice level
        float crestDb = 12.0f;  // from the analysis (attack)
    };

    void prepare (double sampleRate);
    void reset() noexcept;
    void setTargets (const Targets& t) noexcept;
    void process (float* const* ch, int numChannels, int numSamples) noexcept;

    float getReductionDb() const noexcept { return grDb; }

private:
    double sr = 48000.0;
    float detCoeff = 0, attCoeff = 0, memCoeff = 0;
    float ms = 0, grDb = 0, memory = 0;
    float slope = 0, depth = 0;
    float releaseFast = 0, releaseSlow = 0;
};
} // namespace sp
