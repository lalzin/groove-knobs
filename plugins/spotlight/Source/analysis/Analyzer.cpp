#include "Analyzer.h"

namespace sp
{
void Analyzer::prepare (double sampleRate, int)
{
    sr = sampleRate;
    fastCoeff = onePoleCoeff (0.050, sr);
    shortCoeff = onePoleCoeff (0.300, sr);
    longCoeff = onePoleCoeff (3.0, sr);
    peakRelease = onePoleCoeff (0.300, sr);
    reset();
}

void Analyzer::reset()
{
    fastMs = shortMs = peak = 0.0f;
    longMs = fromDb (-20.0f) * fromDb (-20.0f);
    longPrimed = false;
    prof = {};
}

void Analyzer::analyze (const float* x, int n)
{
    const float gateMs = fromDb (silenceGateDb) * fromDb (silenceGateDb);
    for (int i = 0; i < n; ++i)
    {
        const float s = x[i];
        const float s2 = s * s;
        fastMs = fastCoeff * fastMs + (1.0f - fastCoeff) * s2;
        shortMs = shortCoeff * shortMs + (1.0f - shortCoeff) * s2;
        const float a = std::abs (s);
        peak = a > peak ? a : peakRelease * peak;
        if (shortMs > gateMs)
        {
            // the first phrase sets the long level quickly, then it averages slowly
            if (! longPrimed)
            {
                longMs = shortMs;
                longPrimed = true;
            }
            longMs = longCoeff * longMs + (1.0f - longCoeff) * fastMs;
        }
    }
    // tiny offsets keep the states out of the denormal range
    fastMs += 1.0e-20f;
    shortMs += 1.0e-20f;

    prof.levelDb = 10.0f * std::log10 (fastMs + 1.0e-12f);
    prof.shortDb = 10.0f * std::log10 (shortMs + 1.0e-12f);
    prof.longDb = 10.0f * std::log10 (longMs + 1.0e-12f);
    prof.peakDb = toDb (peak);
    prof.active = prof.shortDb > silenceGateDb;
    if (prof.active)
        prof.crestDb = juce::jlimit (0.0f, 30.0f, prof.peakDb - prof.shortDb);
}
} // namespace sp
