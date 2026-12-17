#include "FetComp.h"

namespace sp
{
void FetComp::prepare (double sampleRate)
{
    sr = sampleRate;
    attCoeff = onePoleCoeff (0.0003, sr);
    relFast = onePoleCoeff (0.060, sr);
    relSlow = onePoleCoeff (0.150, sr);
    mixCoeff = onePoleCoeff (0.010, sr);
    detDecay = onePoleCoeff (0.040, sr);
    reset();
}

void FetComp::reset() noexcept
{
    env = grDb = outGrDb = 0.0f;
    mixNow = mix;
    snap = true;
}

void FetComp::setTargets (const Targets& t) noexcept
{
    threshold = t.thresholdDb;
    slope = 1.0f - 1.0f / juce::jmax (1.0f, t.ratio);
    mix = juce::jlimit (0.0f, 1.0f, t.mix);
    if (snap)
    {
        mixNow = mix;
        snap = false;
    }
}

void FetComp::process (float* const* ch, int numChannels, int n) noexcept
{
    float minGain = 1.0f;
    for (int i = 0; i < n; ++i)
    {
        float a = 0.0f;
        for (int c = 0; c < numChannels; ++c)
            a = juce::jmax (a, std::abs (ch[c][i]));
        env = a > env ? a : env; // instant peak catch, the gain smoothing does the attack
        const float levelDb = toDb (env);
        env *= detDecay;         // detector decay (40 ms), then the release below

        const float over = levelDb - threshold;
        float target = 0.0f;
        if (over > 0.5f * kneeDb)
            target = slope * over;
        else if (over > -0.5f * kneeDb)
            target = slope * (over + 0.5f * kneeDb) * (over + 0.5f * kneeDb) / (2.0f * kneeDb);

        if (target > grDb)
            grDb = attCoeff * grDb + (1.0f - attCoeff) * target;
        else
        {
            const float deep = juce::jlimit (0.0f, 1.0f, grDb / 10.0f);
            const float rc = relFast + deep * (relSlow - relFast);
            grDb = rc * grDb + (1.0f - rc) * target;
        }

        mixNow = mixCoeff * mixNow + (1.0f - mixCoeff) * mix;
        const float gain = (1.0f - mixNow) + mixNow * fromDb (-grDb);
        minGain = juce::jmin (minGain, gain);
        for (int c = 0; c < numChannels; ++c)
            ch[c][i] *= gain;
    }
    outGrDb = -toDb (minGain);
}
} // namespace sp
