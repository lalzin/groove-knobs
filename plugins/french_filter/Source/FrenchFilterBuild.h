#pragma once

#include <groove_core/groove_core.h>

namespace ff
{
/** The build-up / riser modules of a French Filter side (JSON section
    "build"). Each one is off unless its section is in the preset (and its
    level above 0): a preset without them is processed exactly as before.
    Each grows with the knob from its own `start` (0..1 of the side's travel).

      rise   barber-pole phaser: three 4-stage allpass voices whose notches
             sweep up (or down) over `bars` bars, each fading in at the bottom
             and out at the top, a third of a cycle apart: the motion seems to
             rise forever (a Shepard-style "endless rise")
      gate   tempo gate that speeds up along the knob (1/4 -> 1/8 -> 1/16 ->
             1/32, `fromSteps` .. `toSteps` per beat), soft edges, smoothed
      noise  white-noise layer filtered with the side's sweep (high side: a
             high-pass that rises; low side: a low-pass that falls), its level
             along a curve; `followInput`: only where there is music
      delay  tempo delay (`beats`: 0.75 = dotted eighth), send and feedback
             growing with the knob, band-limited repeats, ping-pong option
      width  mid / side widening of everything above `lowCutHz` (the low end
             stays mono; L + R is untouched, so mono-safe), applied last */
struct BuildSettings
{
    float riseMix = 0.0f, riseBars = 4.0f, riseFeedback = 0.3f, riseMinHz = 200.0f, riseMaxHz = 6000.0f, riseStart = 0.2f, riseDirection = 1.0f;
    float gateDepth = 0.0f, gateStart = 0.3f, gateFromSteps = 1.0f, gateToSteps = 8.0f, gateDuty = 0.5f;
    float noiseLevel = 0.0f, noiseCurve = 2.0f, noiseStart = 0.1f;
    bool noiseFollowsInput = true;
    float delaySend = 0.0f, delayFeedback = 0.5f, delayBeats = 0.75f, delayLowCutHz = 300.0f, delayHighCutHz = 6000.0f, delayStart = 0.2f;
    bool delayPingPong = false;
    float width = 0.0f, widthLowCutHz = 200.0f, widthStart = 0.2f;

    bool hasRise() const noexcept { return riseMix > 0.0f; }
    bool hasGate() const noexcept { return gateDepth > 0.0f; }
    bool hasNoise() const noexcept { return noiseLevel > 0.0f; }
    bool hasDelay() const noexcept { return delaySend > 0.0f; }
    bool hasWidth() const noexcept { return width > 0.0f; }
    bool any() const noexcept { return hasRise() || hasGate() || hasNoise() || hasDelay() || hasWidth(); }

    /** From a side's "build" section (absent: everything off). */
    static BuildSettings fromJson (const juce::var& build);
};

/** Each module's amount for a knob position on a side (0..1 of its travel). */
struct BuildTargets
{
    float rise = 0.0f, gate = 0.0f, gateProgress = 0.0f, noise = 0.0f, delaySend = 0.0f, delayFeedback = 0.0f, width = 0.0f;
    static BuildTargets compute (const BuildSettings& s, float amount) noexcept;
};

/** The modules' processing, at the base rate (after the filter, before the
    room). Real-time safe, sample-rate independent. */
class BuildModules
{
public:
    static constexpr int maxChannels = 2, riseVoices = 3, controlInterval = 8;
    static constexpr double maxDelaySeconds = 4.0;

    void prepare (double sampleRate, int numChannels);
    void reset() noexcept;

    /** Rise, gate, noise and delay, in place. `side` / `amount`: the side in
        use and its per-sample knob (|macro|); `noiseLpHz` / `noiseHpHz`: the
        noise band for the block (from the side's sweep). `input`: the dry
        input (noise following it), may be null. */
    void processMain (juce::AudioBuffer<float>& buffer, int numSamples, const BuildSettings& side, const float* amount,
                      const gk::BlockTiming& timing, const float* const* input, bool lowSide) noexcept;
    /** Width, in place (after the room). */
    void processWidth (juce::AudioBuffer<float>& buffer, int numSamples) noexcept;

    /** The noise band follows the side's filter sweep (Hz). */
    void setNoiseBand (double hpHz, double lpHz) noexcept { noiseHp = hpHz; noiseLp = lpHz; }

    /** Tests only: mutes the noise riser (a noise generator by design, it
        would mask clicks in the anti-zipper test). */
    void setNoiseEnabled (bool enabled) noexcept { noiseEnabled = enabled; }

    /** For tests: is any module still producing sound? */
    bool isActive() const noexcept { return active; }

private:
    struct Voice
    {
        std::array<gk::AllpassPhaser<4>, maxChannels> ap;
        gk::SmoothParam logHz, weight; // control rate
        std::array<gk::ControlRamp, maxChannels> g;
        gk::ControlRamp w;
    };

    double sr = 48000.0;
    int nch = 2;
    std::uint32_t counter = 0;
    bool active = false;

    // smoothed amounts (per sample)
    gk::SmoothParam riseMix, gateDepth, noiseLevel, delaySend, delayFeedback, widthAmount;
    // rise
    std::array<Voice, riseVoices> voices;
    bool riseRunning = false;
    // gate
    std::array<float, maxChannels> gateGain { 1.0f, 1.0f };
    float gateCoeff = 1.0f;
    // noise
    gk::testsignals::Rng rng { 0x2545f491u };
    std::array<gk::TptSvf, maxChannels> noiseHpF, noiseLpF;
    gk::TptSvf::Coeffs noiseHpC, noiseLpC;
    double noiseHp = 300.0, noiseLp = 16000.0;
    gk::EnvelopeFollower inputEnv;
    float noiseScale = 1.0f;
    bool noiseEnabled = true;
    // delay
    std::array<std::vector<float>, maxChannels> line;
    int writePos = 0;
    double delaySamples = -1.0, delayGlide = 0.0;
    std::array<double, maxChannels> fbLp {}, fbHp {};
    bool delayRunning = false;
    // width
    std::vector<float> haas;
    int haasPos = 0, haasDelay = 1;
    float sideLp = 0.0f, midLp = 0.0f, widthLowCut = 200.0f;
    bool widthRunning = false;
};
} // namespace ff
