#include "InputStage.h"

namespace sp
{
void InputStage::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate;
    channels = juce::jlimit (1, maxChannels, numChannels);
    reset();
}

void InputStage::reset() noexcept
{
    for (auto& s : s2) s.reset();
    for (auto& s : s1) s.reset();
    stagingDb = 0.0f;
    preGain = 1.0f;
    snapNext = true;
}

void InputStage::updateGainStaging (const VoiceProfile& p, int numSamples) noexcept
{
    const float target = juce::jlimit (-maxCutDb, maxBoostDb, nominalDb - p.longDb);
    if (snapNext)
        stagingDb = target;
    else if (p.active)
    {
        // ~1.5 s glide: the staging follows the singer, never the syllables
        const float c = onePoleCoeff (1.5, sr / juce::jmax (1, numSamples));
        stagingDb = c * stagingDb + (1.0f - c) * target;
    }
    preGain = fromDb (stagingDb);
}

void InputStage::setTargets (const Targets& t) noexcept
{
    if (snapNext)
    {
        hpfHz = t.hpfHz;
        slope18 = t.slope18;
        snapNext = false;
    }
    else
    {
        // the engine's control rate already smooths the macro: a short glide is enough
        hpfHz += 0.25f * (t.hpfHz - hpfHz);
        slope18 += 0.25f * (t.slope18 - slope18);
    }
    hp2 = SvfCoeffs::highpass (hpfHz, sr, 0.7071);
    for (auto& s : s1) s.set (hpfHz, sr);
}

void InputStage::process (float* const* ch, int numChannels, int n) noexcept
{
    const int nch = juce::jmin (numChannels, channels);
    for (int c = 0; c < nch; ++c)
    {
        float* x = ch[c];
        auto& f2 = s2[(size_t) c];
        auto& f1 = s1[(size_t) c];
        for (int i = 0; i < n; ++i)
        {
            const float y12 = f2.process (x[i] * preGain, hp2);
            const float y18 = f1.process (y12);
            x[i] = y12 + slope18 * (y18 - y12);
        }
    }
}
} // namespace sp
