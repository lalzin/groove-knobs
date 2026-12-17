#include "AutoGain.h"

namespace sp
{
void AutoGain::prepare (double sampleRate)
{
    sr = sampleRate;
    hp = SvfCoeffs::highpass (60.0, sr, 0.7071);
    shelf = SvfCoeffs::highShelf (juce::jmin (1500.0, 0.4 * sr), sr, 0.7071, 4.0);
    rmsCoeff = onePoleCoeff (windowSeconds, sr);
    glideCoeff = onePoleCoeff (glideSeconds, sr);
    fastRmsCoeff = onePoleCoeff (fastWindowSeconds, sr);
    fastGlideCoeff = onePoleCoeff (fastGlideSeconds, sr);
    reset();
}

void AutoGain::reset() noexcept
{
    for (auto* s : { &inHp, &inShelf, &outHp, &outShelf, &inSideHp, &inSideShelf, &outSideHp, &outSideShelf })
        s->reset();
    inPow = outPow = 0.0f;
    gainDb = 0.0f;
    inEnergy = outEnergy = 0.0f;
    applied = 1.0f;
    fastRemaining = 0;
}

void AutoGain::measure (const float* in, const float* inSide, const float* out, const float* outSide, int n) noexcept
{
    const bool fast = fastRemaining > 0;
    fastRemaining = juce::jmax (0, fastRemaining - n);
    const float rc = fast ? fastRmsCoeff : rmsCoeff;
    for (int i = 0; i < n; ++i)
    {
        const float a = inShelf.process (inHp.process (in[i], hp), shelf);
        const float b = outShelf.process (outHp.process (out[i], hp), shelf);
        float pa = a * a, pb = b * b;
        if (inSide != nullptr)
        {
            const float s = inSideShelf.process (inSideHp.process (inSide[i], hp), shelf);
            pa += s * s;
        }
        if (outSide != nullptr)
        {
            const float s = outSideShelf.process (outSideHp.process (outSide[i], hp), shelf);
            pb += s * s;
        }
        inPow = pa + rc * (inPow - pa);
        outPow = pb + rc * (outPow - pb);
    }
    const float inDb = 10.0f * std::log10 (inPow + 1.0e-12f);
    const float outDb = 10.0f * std::log10 (outPow + 1.0e-12f);
    if (inDb > gateDb && outDb > gateDb - 24.0f)
    {
        // the powers are averaged over the glide (while the voice plays), and
        // the gain is their ratio: an energy match, like a loudness meter
        // (averaging the dB difference instead left ~+1 dB on compressed voices)
        const float k = std::pow (fast ? fastGlideCoeff : glideCoeff, (float) n);
        if (inEnergy <= 0.0f)
        {
            inEnergy = inPow;
            outEnergy = outPow;
        }
        inEnergy = inPow + k * (inEnergy - inPow);
        outEnergy = outPow + k * (outEnergy - outPow);
        gainDb = 10.0f * std::log10 ((inEnergy + 1.0e-12f) / (outEnergy + 1.0e-12f));
    }
    gainDb = juce::jlimit (-maxDb, maxDb, gainDb);
}

void AutoGain::process (float* const* ch, int numChannels, int n) noexcept
{
    const float target = fromDb (gainDb);
    const float step = (target - applied) / (float) juce::jmax (1, n);
    for (int c = 0; c < numChannels; ++c)
    {
        float g = applied;
        for (int i = 0; i < n; ++i)
        {
            g += step;
            ch[c][i] *= g;
        }
    }
    applied = target;
}
} // namespace sp
