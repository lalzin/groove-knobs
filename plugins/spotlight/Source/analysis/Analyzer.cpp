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
    brightCoeff = onePoleCoeff (0.300, sr);

    // pitch: low-pass 1.8 kHz (4th-order Butterworth), decimated to ~8 kHz
    decim = juce::jmax (1, (int) std::lround (sr / 8000.0));
    dsr = sr / decim;
    aaCoeffs = SvfCoeffs::lowpass (juce::jmin (1800.0, 0.4 * dsr), sr, 0.7071);
    window = (int) std::lround (0.032 * dsr);
    tauMin = juce::jmax (2, (int) std::floor (dsr / maxPitchHz));
    tauMax = (int) std::ceil (dsr / minPitchHz);
    hop = juce::jmax (1, window / 2);
    const int need = window + tauMax + 2;
    int size = 1;
    while (size < need)
        size <<= 1;
    ring.assign ((size_t) size, 0.0f);
    ringMask = size - 1;
    frame.assign ((size_t) (window + tauMax + 1), 0.0f);
    diff.assign ((size_t) (tauMax + 2), 0.0f);
    reset();
}

void Analyzer::reset()
{
    fastMs = shortMs = peak = 0.0f;
    longMs = fromDb (-20.0f) * fromDb (-20.0f);
    longPrimed = false;
    prevX = diffMs = sigMs = 0.0f;
    aa1.reset();
    aa2.reset();
    std::fill (ring.begin(), ring.end(), 0.0f);
    ringPos = filled = hopCount = decimPhase = 0;
    recent.fill (0.0f);
    recentCount = 0;
    log2Lowest = 0.0f;
    lowestPrimed = false;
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

        // brightness: energy of the first difference over the energy
        const float d = s - prevX;
        prevX = s;
        diffMs = brightCoeff * diffMs + (1.0f - brightCoeff) * d * d;
        sigMs = brightCoeff * sigMs + (1.0f - brightCoeff) * s2;

        // pitch: anti-aliased, decimated, analysed every `hop` decimated samples
        const float lp = aa2.process (aa1.process (s, aaCoeffs), aaCoeffs);
        if (++decimPhase >= decim)
        {
            decimPhase = 0;
            ring[(size_t) ringPos] = lp;
            ringPos = (ringPos + 1) & ringMask;
            filled = juce::jmin (filled + 1, ringMask + 1);
            if (++hopCount >= hop)
            {
                hopCount = 0;
                runPitch();
            }
        }
    }
    // tiny offsets keep the states out of the denormal range
    fastMs += 1.0e-20f;
    shortMs += 1.0e-20f;
    diffMs += 1.0e-20f;
    sigMs += 1.0e-20f;
    aa1.ic1 += 1.0e-20f;
    aa2.ic1 += 1.0e-20f;

    prof.levelDb = 10.0f * std::log10 (fastMs + 1.0e-12f);
    prof.shortDb = 10.0f * std::log10 (shortMs + 1.0e-12f);
    prof.longDb = 10.0f * std::log10 (longMs + 1.0e-12f);
    prof.peakDb = toDb (peak);
    prof.active = prof.shortDb > silenceGateDb;
    if (prof.active)
    {
        prof.crestDb = juce::jlimit (0.0f, 30.0f, prof.peakDb - prof.shortDb);
        const float r = juce::jlimit (0.0f, 1.0f, diffMs / (4.0f * sigMs));
        prof.centroidHz = (float) (2.0 * std::asin (std::sqrt (r)) * sr / juce::MathConstants<double>::twoPi);
    }
    if (lowestPrimed)
        prof.lowestPitchHz = std::exp2 (log2Lowest);
}

void Analyzer::runPitch() noexcept
{
    const int len = window + tauMax;
    if (filled < len)
        return;

    // the last `len` decimated samples, in order
    int r = (ringPos - len) & ringMask;
    float energy = 0.0f;
    for (int j = 0; j < len; ++j)
    {
        frame[(size_t) j] = ring[(size_t) r];
        r = (r + 1) & ringMask;
    }
    for (int j = 0; j < window; ++j)
        energy += frame[(size_t) j] * frame[(size_t) j];

    const float gateMs = fromDb (silenceGateDb) * fromDb (silenceGateDb);
    bool voiced = false;
    float hz = 0.0f;
    if (energy > gateMs * (float) window)
    {
        // difference function and its cumulative mean normalisation (YIN)
        const float* f = frame.data();
        diff[0] = 1.0f;
        float running = 0.0f;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            float sum = 0.0f;
            const float* g = f + tau;
            for (int j = 0; j < window; ++j)
            {
                const float e = f[j] - g[j];
                sum += e * e;
            }
            running += sum;
            diff[(size_t) tau] = running > 0.0f ? sum * (float) tau / running : 1.0f;
        }

        // the first dip under the threshold (then down to its bottom), else the deepest
        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (diff[(size_t) tau] < yinThreshold)
            {
                while (tau + 1 < tauMax && diff[(size_t) tau + 1] < diff[(size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        if (best < 0)
        {
            best = tauMin;
            for (int tau = tauMin + 1; tau < tauMax; ++tau)
                if (diff[(size_t) tau] < diff[(size_t) best])
                    best = tau;
        }
        if (diff[(size_t) best] < voicedMaxCmndf && best > tauMin && best < tauMax)
        {
            // parabolic interpolation of the dip
            const float l = diff[(size_t) best - 1], c = diff[(size_t) best], rr = diff[(size_t) best + 1];
            const float den = l - 2.0f * c + rr;
            float tau = (float) best;
            if (den > 1.0e-9f)
                tau += juce::jlimit (-0.5f, 0.5f, 0.5f * (l - rr) / den);
            hz = (float) (dsr / tau);
            voiced = hz >= minPitchHz && hz <= maxPitchHz;
        }
    }

    if (! voiced)
    {
        prof.pitchHz = 0.0f;
        recentCount = 0;
        return;
    }
    recent[(size_t) (recentCount % 3)] = hz;
    ++recentCount;
    if (recentCount < 3)
    {
        prof.pitchHz = hz;
        return;
    }
    // median of the last three voiced frames: an octave slip does not get through
    const float a = recent[0], b = recent[1], c = recent[2];
    const float median = juce::jmax (juce::jmin (a, b), juce::jmin (juce::jmax (a, b), c));
    prof.pitchHz = median;
    trackLowest (median);
}

void Analyzer::trackLowest (float hz) noexcept
{
    // stochastic quantile on log2 (hz): down fast when under it, up slowly
    // (about 5 s for an octave up, under a second for an octave down)
    const float l = std::log2 (hz);
    if (! lowestPrimed)
    {
        log2Lowest = l;
        lowestPrimed = true;
        return;
    }
    constexpr float stepOct = 0.03f;
    log2Lowest += l < log2Lowest ? -stepOct * (1.0f - lowPercentile) : stepOct * lowPercentile;
}
} // namespace sp
