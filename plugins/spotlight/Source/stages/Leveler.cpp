#include "Leveler.h"
#include "InputStage.h"

namespace sp
{
void Leveler::prepare (double sampleRate)
{
    sr = sampleRate;
    detCoeff = onePoleCoeff (detectorSeconds, sr);
    memCoeff = onePoleCoeff (2.0, sr);
    releaseFast = onePoleCoeff (0.080, sr);
    releaseSlow = onePoleCoeff (1.2, sr);
    attCoeff = onePoleCoeff (0.010, sr);
    reset();
}

void Leveler::reset() noexcept
{
    ms = grDb = memory = 0.0f;
}

void Leveler::setTargets (const Targets& t) noexcept
{
    depth = juce::jmax (0.0f, t.depthDb);
    slope = juce::jmin (maxSlope, depth / span);
    // punchy delivery (crest 18 dB+): 6 ms; flat delivery (8 dB): 14 ms
    const float att = juce::jmap (juce::jlimit (8.0f, 18.0f, t.crestDb), 8.0f, 18.0f, 0.014f, 0.006f);
    attCoeff = onePoleCoeff (att, sr);
}

void Leveler::process (float* const* ch, int numChannels, int n) noexcept
{
    const float threshold = InputStage::nominalDb - span;
    const float knee = 6.0f;
    for (int i = 0; i < n; ++i)
    {
        float s2 = 0.0f;
        for (int c = 0; c < numChannels; ++c)
            s2 = juce::jmax (s2, ch[c][i] * ch[c][i]);
        ms = detCoeff * ms + (1.0f - detCoeff) * s2 + 1.0e-20f;
        const float levelDb = 10.0f * std::log10 (ms + 1.0e-12f);

        // soft knee around the threshold
        const float over = levelDb - threshold;
        float target = 0.0f;
        if (over > 0.5f * knee)
            target = slope * over;
        else if (over > -0.5f * knee)
            target = slope * (over + 0.5f * knee) * (over + 0.5f * knee) / (2.0f * knee);

        if (target > grDb)
            grDb = attCoeff * grDb + (1.0f - attCoeff) * target;
        else
        {
            // optical release: slow after a long reduction, fast after a peak
            const float m = juce::jlimit (0.0f, 1.0f, memory / 6.0f);
            const float rc = releaseFast + m * (releaseSlow - releaseFast);
            grDb = rc * grDb + (1.0f - rc) * target;
        }
        memory = memCoeff * memory + (1.0f - memCoeff) * grDb;

        const float g = fromDb (-grDb);
        for (int c = 0; c < numChannels; ++c)
            ch[c][i] *= g;
    }
}
} // namespace sp
