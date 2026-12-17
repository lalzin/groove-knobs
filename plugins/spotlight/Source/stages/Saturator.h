#pragma once

#include "../dsp/SvfEq.h"
#include "../SpotlightParams.h"

namespace sp
{
/** Harmonic saturation, oversampled 2x (or 4x with HQ) with JUCE's
    polyphase IIR half-band filters (a few samples of latency, reported).

    Three characters, each normalised to a small-signal slope of 1 (the
    drive moves where the curve bends, not the level):
      - Tube    asymmetric tanh (even harmonics), DC removed after;
      - Tape    soft symmetric curve, then a gentle top-end dip with the drive;
      - Console symmetric cubic soft clip (discreet odd harmonics).
    out = x + wet · (shape(x) − x): wet 0 is the input itself. Changing the
    character crossfades the two curves over 20 ms. */
class Saturator
{
public:
    static constexpr int maxChannels = 2;
    static constexpr float tubeBias = 0.06f; // 2nd harmonic ~0.7 % at 50 %, ~1.5 % at 100 % (nominal level)

    struct Targets
    {
        float drive = 1.0f;  // input gain into the curve (1 = light)
        float wet = 0.0f;    // 0..1
        int character = params::tube;
    };

    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;
    void setHighQuality (bool on) noexcept { hq = on; }
    bool isHighQuality() const noexcept { return hq; }
    int latencyFor (bool highQuality) const noexcept { return highQuality ? latency4 : latency2; }
    int getLatencySamples() const noexcept { return latencyFor (hq); }

    /** Control rate, for samples [start, start + n) of the next process(). */
    void setTargets (const Targets& t, int start, int n) noexcept;
    /** Whole block (after every setTargets of the block). */
    void process (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) noexcept;

    /** The curve itself (tests): one sample, no oversampling. */
    static float shape (float x, float drive, int character) noexcept;

private:
    double sr = 48000.0;
    bool hq = false;
    int latency2 = 0, latency4 = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os2, os4;
    std::vector<float> driveAt, wetAt;
    int character = params::tube, previous = params::tube;
    float fade = 1.0f, fadeStep = 0.0f;
    float driveNow = 1.0f, wetNow = 0.0f;
    bool snap = true;
    std::array<gk::DcBlocker, maxChannels> dc;
    SvfCoeffs tapeDip;
    std::array<SvfState, maxChannels> tapeState;
    float tapeDipDb = 0.0f;
};
} // namespace sp
