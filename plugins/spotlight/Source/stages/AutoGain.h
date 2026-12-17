#pragma once

#include "../dsp/SvfEq.h"

namespace sp
{
/** Automatic level compensation: the voice comes out as loud as it went in,
    at any knob position, preset or setting (fair A/B, no "louder = better").

    Both sides are measured the same way (mono, weighted like the ear:
    high-pass 60 Hz + high shelf +4 dB from 1.5 kHz, roughly K-weighting),
    as 400 ms RMS levels; while the voice plays, the gain glides (2 s) to
    their difference, within +-12 dB; in the silences it holds. When a
    setting moves (the knob, a preset, a fine setting: nudge()), it follows
    much faster for a second (200 ms levels, 250 ms glide), then calms down. */
class AutoGain
{
public:
    static constexpr float windowSeconds = 0.4f, glideSeconds = 2.0f, maxDb = 12.0f, gateDb = -50.0f;
    static constexpr float fastWindowSeconds = 0.2f, fastGlideSeconds = 0.25f, fastHoldSeconds = 1.0f;
    /** A setting moved: follow fast for a moment. */
    void nudge() noexcept { fastRemaining = (int) (fastHoldSeconds * sr); }

    void prepare (double sampleRate);
    void reset() noexcept;
    /** in: the plugin's input (mono), out: the chain's output before this
        gain (mono), n samples each. Updates the gain to apply. */
    void measure (const float* in, const float* out, int n) noexcept;
    /** Applies the gain (ramped over the block). */
    void process (float* const* ch, int numChannels, int n) noexcept;
    float getGainDb() const noexcept { return gainDb; }

private:
    double sr = 48000.0;
    SvfCoeffs hp, shelf;
    SvfState inHp, inShelf, outHp, outShelf;
    float rmsCoeff = 0.999f, glideCoeff = 0.9999f, fastRmsCoeff = 0.999f, fastGlideCoeff = 0.999f;
    int fastRemaining = 0;
    float inPow = 0.0f, outPow = 0.0f, gainDb = 0.0f, applied = 1.0f;
};
} // namespace sp
