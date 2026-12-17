#pragma once

#include "../analysis/VoiceProfile.h"
#include "../dsp/SvfEq.h"

namespace sp
{
/** Gain staging + high-pass filter.

    Gain staging: the voice is brought to a nominal level (nominalDb, slow and
    gated on the long RMS) before the dynamics, and the inverse gain is
    applied at the end of the chain (postGain). Every threshold of the chain
    is therefore relative to the voice itself: a whisper at -40 dBFS and a
    shout at -8 dBFS get the same amount of leveling, de-essing and
    compression for the same knob position.

    HPF: 12 dB/oct (one 2-pole SVF), crossfading to 18 dB/oct (+ a 1-pole)
    with `slope18`. The frequency glides (no zipper). */
class InputStage
{
public:
    static constexpr int maxChannels = 2;
    static constexpr float nominalDb = -20.0f;     // RMS the dynamics are tuned for
    static constexpr float maxBoostDb = 24.0f, maxCutDb = 12.0f;

    struct Targets
    {
        float hpfHz = 20.0f;   // 20 Hz = practically off
        float slope18 = 0.0f;  // 0 = 12 dB/oct, 1 = 18 dB/oct
    };

    void prepare (double sampleRate, int numChannels);
    void reset() noexcept;

    /** Once per block, before process(): follows the long voice level. */
    void updateGainStaging (const VoiceProfile& p, int numSamples) noexcept;
    /** Control rate (every few samples). */
    void setTargets (const Targets& t) noexcept;
    void process (float* const* ch, int numChannels, int numSamples) noexcept;

    float getPreGain() const noexcept { return preGain; }
    float getPostGain() const noexcept { return 1.0f / preGain; }
    float getStagingDb() const noexcept { return stagingDb; }
    float getHpfHz() const noexcept { return hpfHz; }

private:
    double sr = 48000.0;
    int channels = 2;
    float stagingDb = 0.0f, preGain = 1.0f;
    float hpfHz = 20.0f, slope18 = 0.0f;
    bool snapNext = true;
    SvfCoeffs hp2;
    std::array<SvfState, maxChannels> s2;
    std::array<OnePoleHp, maxChannels> s1;
};
} // namespace sp
