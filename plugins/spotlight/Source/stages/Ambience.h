#pragma once

#include "../dsp/SvfEq.h"
#include "../SpotlightParams.h"

namespace sp
{
/** Ambience: a short plate and a tempo-synced echo, both ducked by the voice.

    Plate: our own 8-line feedback delay network (Hadamard mix, one-pole
    damping in every line, two lines slowly modulated against the metallic
    ring), fed through a 10 ms pre-delay, a 200 Hz - 7 kHz band and four
    allpass diffusers. DECAY sets its RT60.

    Echo: one delay line at `beats` quarter notes of the host tempo (1/8 =
    0.5, 1/4 = 1), feedback 0.3 through a 300 Hz - 4 kHz band (each repeat
    darker and thinner, like a tape echo); a little of it feeds the plate.

    Ducking: a fast follower on the voice (the input of process()); while it
    is over the threshold the return dips by up to `duckDb` (30 ms down,
    300 ms back up): the effect leaves room to the words and blooms in the
    gaps. The thresholds are absolute, the voice being at the chain's nominal
    level here (InputStage gain staging). */
class Ambience
{
public:
    static constexpr int numLines = 8;
    static constexpr float maxDelaySeconds = 1.5f, minDelaySeconds = 0.05f;
    static constexpr float echoFeedback = 0.3f, echoIntoPlate = 0.3f;
    static constexpr float maxDuckDb = 18.0f;                     // DUCK 100 %
    static constexpr float duckFromDb = -45.0f, duckFullDb = -30.0f; // voice level (dBFS at the nominal -20 dB RMS)
    static constexpr float duckAttackSeconds = 0.03f, duckReleaseSeconds = 0.3f;
    static constexpr float minDecaySeconds = params::decayMinSeconds, maxDecaySeconds = params::decayMaxSeconds;
    static constexpr float fallbackBpm = 120.0f;

    struct Targets
    {
        float plate = 0.0f;         // plate return gain
        float echo = 0.0f;          // echo return gain
        float decaySeconds = 1.2f;  // plate RT60
        float duck = 0.5f;          // 0..1 (x maxDuckDb)
        float beats = 1.0f;         // echo time in quarter notes
    };

    void prepare (double sampleRate);
    void reset() noexcept;
    void setTargets (const Targets& t) noexcept { target = t; }
    /** Host tempo, once per block (<= 0: unknown, 120 BPM). */
    void setTempo (double bpm) noexcept { tempo = bpm > 1.0 ? (float) bpm : fallbackBpm; }

    /** Writes the (ducked) return of `voice` (mono) into left / right. */
    void process (const float* voice, float* left, float* right, int n) noexcept;

    /** The echo time the tempo and the division ask for (seconds). */
    float getDelaySeconds() const noexcept { return delayTargetSeconds(); }
    /** Longest tail: the plate's longest decay, or the echo's repeats down
        to -60 dB at its longest time (the larger: 1.5 s x (1 + 60 / 10.5)). */
    static double tailSeconds() noexcept
    {
        const double repeats = 60.0 / (-20.0 * std::log10 ((double) echoFeedback));
        return juce::jmax ((double) maxDecaySeconds, (double) maxDelaySeconds * (1.0 + repeats));
    }
    /** The current ducking (dB, <= 0). */
    float getDuckDb() const noexcept { return duckDb; }

private:
    struct Allpass
    {
        std::vector<float> buf;
        int pos = 0;
        float g = 0.6f;
        inline float process (float x) noexcept
        {
            const float d = buf[(size_t) pos];
            const float v = x + g * d;
            buf[(size_t) pos] = v;
            if (++pos >= (int) buf.size())
                pos = 0;
            return d - g * v;
        }
    };
    struct OnePoleLp
    {
        float a = 0.0f, s = 0.0f;
        void set (double fc, double fs) noexcept { a = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * fc / fs); }
        inline float process (float x) noexcept { return s = x + a * (s - x); }
    };

    float delayTargetSeconds() const noexcept
    {
        return juce::jlimit (minDelaySeconds, maxDelaySeconds, target.beats * 60.0f / tempo);
    }
    void updateDecay (float seconds) noexcept;
    float plateSample (float in, float& outR) noexcept;

    double sr = 48000.0;
    float tempo = fallbackBpm;
    Targets target;

    // plate
    gk::ModDelay preDelay;
    float preDelaySamples = 480.0f;
    OnePoleHp inHp;
    OnePoleLp inLp;
    std::array<Allpass, 4> diffusers;
    std::array<gk::ModDelay, numLines> lines;
    std::array<float, numLines> lengths {}, gains {};
    std::array<OnePoleLp, numLines> damp;
    double modPhase = 0.0, modStep = 0.0;
    float modDepth = 0.0f, decayNow = -1.0f, outScale = 1.0f;

    // echo
    gk::ModDelay echoLine;
    OnePoleHp echoHp;
    OnePoleLp echoLp;
    float delaySamples = 24000.0f, delayGlide = 0.9999f;

    // ducking, levels
    float env = 0.0f, envAttack = 0.9f, envRelease = 0.999f;
    float duckDb = 0.0f, duckDown = 0.999f, duckUp = 0.9999f;
    float plate = 0.0f, echo = 0.0f, smooth = 0.999f;
    bool snap = true;
};
} // namespace sp
