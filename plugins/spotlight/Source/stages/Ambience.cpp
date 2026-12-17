#include "Ambience.h"

namespace sp
{
namespace
{
    // the network's delays (ms): mutually prime-ish, 23 to 50 ms (a small, dense plate)
    constexpr float lineMs[Ambience::numLines] { 23.1f, 26.9f, 30.3f, 33.7f, 37.9f, 41.3f, 45.7f, 49.9f };
    constexpr float diffuserMs[4] { 4.77f, 3.59f, 12.73f, 9.31f };
    constexpr float diffuserGain[4] { 0.70f, 0.70f, 0.62f, 0.62f };
    constexpr float preDelayMs = 10.0f, dampHz = 6500.0f, modMs = 0.25f, modHz = 0.7f;

    /** In-place 8-point Hadamard transform, normalised (orthogonal: lossless). */
    inline void hadamard8 (float* x) noexcept
    {
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += 2 * h)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = x[j], b = x[j + h];
                    x[j] = a + b;
                    x[j + h] = a - b;
                }
        constexpr float norm = 0.35355339f; // 1 / sqrt (8)
        for (int i = 0; i < 8; ++i)
            x[i] *= norm;
    }
} // namespace

void Ambience::prepare (double sampleRate)
{
    sr = sampleRate;
    const float ms = (float) (sr / 1000.0);
    preDelaySamples = preDelayMs * ms;
    preDelay.prepare (sr, (preDelayMs + 2.0f) / 1000.0);
    inHp.set (200.0, sr);
    inLp.set (7000.0, sr);
    for (size_t k = 0; k < diffusers.size(); ++k)
    {
        diffusers[k].buf.assign ((size_t) juce::jmax (1, juce::roundToInt (diffuserMs[k] * ms)), 0.0f);
        diffusers[k].g = diffuserGain[k];
    }
    for (size_t k = 0; k < (size_t) numLines; ++k)
    {
        lengths[k] = lineMs[k] * ms;
        lines[k].prepare (sr, (lineMs[k] + modMs + 2.0f) / 1000.0);
        damp[k].set (dampHz, sr);
    }
    modStep = modHz / sr;
    modDepth = modMs * ms;
    echoLine.prepare (sr, maxDelaySeconds + 0.01);
    echoHp.set (300.0, sr);
    echoLp.set (4000.0, sr);
    delayGlide = onePoleCoeff (0.25, sr);
    envAttack = onePoleCoeff (0.002, sr);
    envRelease = onePoleCoeff (0.02, sr);
    duckDown = onePoleCoeff (duckAttackSeconds, sr);
    duckUp = onePoleCoeff (duckReleaseSeconds, sr);
    smooth = onePoleCoeff (0.03, sr);
    reset();
}

void Ambience::reset() noexcept
{
    preDelay.reset();
    inHp.reset();
    inLp.s = 0.0f;
    for (auto& d : diffusers)
    {
        std::fill (d.buf.begin(), d.buf.end(), 0.0f);
        d.pos = 0;
    }
    for (auto& l : lines)
        l.reset();
    for (auto& d : damp)
        d.s = 0.0f;
    modPhase = 0.0;
    echoLine.reset();
    echoHp.reset();
    echoLp.s = 0.0f;
    env = 0.0f;
    duckDb = 0.0f;
    snap = true;
}

void Ambience::updateDecay (float seconds) noexcept
{
    seconds = juce::jlimit (minDecaySeconds, maxDecaySeconds, seconds);
    if (std::abs (seconds - decayNow) < 1.0e-3f)
        return;
    decayNow = seconds;
    for (size_t k = 0; k < (size_t) numLines; ++k)
        gains[k] = std::pow (10.0f, -3.0f * lengths[k] / (seconds * (float) sr)); // -60 dB after `seconds`
    // about the same loudness at every decay (the energy grows with the RT60)
    outScale = 0.14f * std::sqrt (1.2f / seconds); // plate 1 = a return about as loud as the voice (measured: +0.8 dB at 0.4 s, 0 dB at 1.2 s, -0.3 dB at 3 s)
}

float Ambience::plateSample (float in, float& outR) noexcept
{
    preDelay.push (in);
    float x = inLp.process (inHp.process (preDelay.read ((double) preDelaySamples)));
    for (auto& d : diffusers)
        x = d.process (x);

    modPhase += modStep;
    if (modPhase >= 1.0)
        modPhase -= 1.0;
    const float m1 = modDepth * (float) std::sin (2.0 * juce::MathConstants<double>::pi * modPhase);
    const float m2 = modDepth * (float) std::cos (2.0 * juce::MathConstants<double>::pi * modPhase);

    float v[numLines];
    for (int k = 0; k < numLines; ++k)
    {
        const float mod = k == 0 ? m1 : (k == 5 ? m2 : 0.0f);
        v[k] = lines[(size_t) k].read ((double) (lengths[(size_t) k] + mod));
    }
    const float left = v[0] - v[1] + v[2] - v[3] + v[4] - v[5] + v[6] - v[7];
    outR = v[0] + v[1] - v[2] - v[3] + v[4] + v[5] - v[6] - v[7];

    float fb[numLines];
    for (int k = 0; k < numLines; ++k)
        fb[k] = gains[(size_t) k] * damp[(size_t) k].process (v[k]);
    hadamard8 (fb);
    for (int k = 0; k < numLines; ++k)
        lines[(size_t) k].push (fb[k] + ((k & 1) ? -x : x));

    outR *= outScale;
    return left * outScale;
}

void Ambience::process (const float* voice, float* left, float* right, int n) noexcept
{
    updateDecay (target.decaySeconds);
    const float delayTarget = delayTargetSeconds() * (float) sr;
    if (snap)
    {
        plate = target.plate;
        echo = target.echo;
        delaySamples = delayTarget;
        snap = false;
    }
    const float depthDb = maxDuckDb * juce::jlimit (0.0f, 1.0f, target.duck);
    for (int i = 0; i < n; ++i)
    {
        plate = target.plate + smooth * (plate - target.plate);
        echo = target.echo + smooth * (echo - target.echo);
        delaySamples = delayTarget + delayGlide * (delaySamples - delayTarget);

        const float x = voice[i];

        // echo: the line's output feeds back through a band
        const float e = echoLine.read ((double) delaySamples);
        echoLine.push (x + echoFeedback * echoLp.process (echoHp.process (e)));

        float r = 0.0f;
        const float l = plateSample (x + echoIntoPlate * e, r);

        // ducking by the voice
        const float a = std::abs (x);
        env = a + (a > env ? envAttack : envRelease) * (env - a);
        const float over = juce::jlimit (0.0f, 1.0f, (toDb (env) - duckFromDb) / (duckFullDb - duckFromDb));
        const float duckTarget = -depthDb * over;
        duckDb = duckTarget + (duckTarget < duckDb ? duckDown : duckUp) * (duckDb - duckTarget);
        const float g = fromDb (duckDb);

        left[i] = g * (plate * l + echo * e);
        right[i] = g * (plate * r + echo * e);
    }
}
} // namespace sp
