#include "Doubler.h"

namespace sp
{
void Doubler::prepare (double sampleRate)
{
    sr = sampleRate;
    msToSamples = (float) (sr / 1000.0);
    line.prepare (sr, (baseMaxMs + windowMs + 2.0f) / 1000.0);
    hp.set (highPassHz, sr);
    smooth = onePoleCoeff (0.02, sr);
    driftCoeff = onePoleCoeff (0.5 * driftSeconds, sr);
    reset();
}

void Doubler::reset() noexcept
{
    line.reset();
    hp.reset();
    const std::uint32_t seeds[] { 0x5107u, 0xd0b1u };
    const float starts[] { 9.5f, 11.5f };
    for (size_t k = 0; k < voices.size(); ++k)
    {
        auto& v = voices[k];
        v.rng = gk::testsignals::Rng (seeds[k]);
        v.phase = 0.25 * (double) k;
        v.base = v.baseMid = v.baseGoal = starts[k];
        v.untilNextGoal = 0;
    }
    snap = true;
}

void Doubler::nextGoal (Voice& v) noexcept
{
    const float u = 0.5f + 0.5f * v.rng.bipolar(); // 0..1
    const float w = 0.5f + 0.5f * v.rng.bipolar();
    v.baseGoal = baseMinMs + (baseMaxMs - baseMinMs) * u;
    v.untilNextGoal = (int) ((0.6 + 0.8 * w) * sr); // a new place every 0.6 to 1.4 s
}

float Doubler::voiceSample (Voice& v, float sign) noexcept
{
    if (--v.untilNextGoal <= 0)
        nextGoal (v);
    v.baseMid = v.baseGoal + driftCoeff * (v.baseMid - v.baseGoal);
    v.base = v.baseMid + driftCoeff * (v.base - v.baseMid);

    // rotating taps: the delay falls (pitch up) or rises (pitch down) at the rate of the detune
    const float window = windowMs * msToSamples;
    const double ratio = std::exp2 ((double) (sign * cents) / 1200.0);
    v.phase += (1.0 - ratio) / (double) window;
    v.phase -= std::floor (v.phase);
    const double p2 = v.phase < 0.5 ? v.phase + 0.5 : v.phase - 0.5;
    const float base = v.base * msToSamples;
    const float s1 = (float) std::sin (juce::MathConstants<double>::pi * v.phase);
    const float w1 = s1 * s1; // the other tap gets 1 - w1 (cos^2)
    const float y1 = line.read ((double) base + (double) window * v.phase);
    const float y2 = line.read ((double) base + (double) window * p2);
    return w1 * y1 + (1.0f - w1) * y2;
}

template <typename Out>
void Doubler::run (const float* voice, int n, Out&& out) noexcept
{
    if (snap)
    {
        level = target.level;
        cents = target.cents;
        snap = false;
    }
    for (int i = 0; i < n; ++i)
    {
        level = target.level + smooth * (level - target.level);
        cents = target.cents + smooth * (cents - target.cents);
        line.push (hp.process (voice[i]));
        const float up = voiceSample (voices[0], 1.0f);
        const float down = voiceSample (voices[1], -1.0f);
        out (i, level * (up - crossBleed * down), level * (down - crossBleed * up));
    }
}

void Doubler::process (const float* voice, float* const* ch, int numChannels, int n) noexcept
{
    if (numChannels >= 2)
        run (voice, n, [ch] (int i, float l, float r) {
            ch[0][i] += l;
            ch[1][i] += r;
        });
    else if (numChannels == 1)
        run (voice, n, [ch] (int i, float l, float r) { ch[0][i] += 0.5f * (l + r); });
}

void Doubler::render (const float* voice, float* left, float* right, int n) noexcept
{
    run (voice, n, [left, right] (int i, float l, float r) {
        left[i] = l;
        right[i] = r;
    });
}
} // namespace sp
