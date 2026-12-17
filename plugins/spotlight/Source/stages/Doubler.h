#pragma once

#include "../dsp/SvfEq.h"

namespace sp
{
/** Doubler: two short copies of the voice, one tuned up and one down by a
    few cents, each 8 to 25 ms late with a slowly wandering delay (smooth
    random drift, not a periodic LFO), one on each side.

    Pitch: a two-tap rotating delay (the taps sweep a 12 ms window at the
    rate the detune asks for, each faded out by a sin^2 window where it jumps
    back). The window rides on the drifting base delay (8..13 ms), so the
    copies stay between 8 and 25 ms behind the voice.

    Mono compatibility: left = a.up - b.down, right = a.down - b.up. The two
    sides are mostly one copy each (the stereo image of a double), but their
    sum is only (a - b).(up + down): with b = 0.75 the doubles almost vanish
    in mono, so the voice is not comb-filtered by them (test SP 30). On a mono
    output the copies are folded the same way (their mono sum). */
class Doubler
{
public:
    static constexpr int maxChannels = 2;
    static constexpr float windowMs = 12.0f;                  // the rotating taps' sweep
    static constexpr float baseMinMs = 8.0f, baseMaxMs = 13.0f; // the drifting base delay
    static constexpr float crossBleed = 0.75f;                // b (a = 1)
    static constexpr float driftSeconds = 1.4f;               // time constant of the random drift
    static constexpr float highPassHz = 140.0f;               // the copies leave the low end to the voice

    struct Targets
    {
        float level = 0.0f;  // gain of each copy (0 = off)
        float cents = 5.0f;  // detune of each copy (+ / -)
    };

    void prepare (double sampleRate);
    void reset() noexcept;
    void setTargets (const Targets& t) noexcept { target = t; }

    /** Adds the copies of `voice` (mono, n samples) into the channels. */
    void process (const float* voice, float* const* ch, int numChannels, int n) noexcept;

    /** Tests: the copies only (left, right), for the mono-sum measurement. */
    void render (const float* voice, float* left, float* right, int n) noexcept;

private:
    struct Voice
    {
        double phase = 0.0;          // rotating taps (0..1)
        float base = 10.0f;          // ms, smoothed twice
        float baseMid = 10.0f, baseGoal = 10.0f;
        int untilNextGoal = 0;
        gk::testsignals::Rng rng;
    };

    float voiceSample (Voice& v, float sign) noexcept;
    void nextGoal (Voice& v) noexcept;
    template <typename Out> void run (const float* voice, int n, Out&& out) noexcept;

    double sr = 48000.0;
    gk::ModDelay line; // the voice, read by both copies
    std::array<Voice, 2> voices;
    OnePoleHp hp;
    float level = 0.0f, cents = 5.0f, smooth = 0.999f, driftCoeff = 0.9999f;
    float msToSamples = 48.0f;
    bool snap = true;
    Targets target;
};
} // namespace sp
