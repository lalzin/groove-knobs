#include "Limiter.h"

namespace sp
{
void Limiter::prepare (double sr)
{
    lookahead = juce::jmax (1, (int) std::lround (lookaheadSeconds * sr));
    ceiling = fromDb (ceilingDb);
    releaseCoeff = onePoleCoeff (releaseSeconds, sr);
    delayLength = lookahead + detectorDelay;
    for (auto& d : delay)
        d.assign ((size_t) delayLength, 0.0f);
    // 8x interpolator: windowed sinc (Blackman), cut-off at the base Nyquist,
    // centred on the middle tap: phase p estimates the signal at (n - detectorDelay + p / 8), so
    // phase 0 is the sample detectorDelay ago itself
    const int len = oversampling * tapsPerPhase;
    const double centre = len / 2;
    for (int k = 0; k < len; ++k)
    {
        const double t = ((double) k - centre) / oversampling;
        const double x = juce::MathConstants<double>::pi * t;
        const double sinc = std::abs (t) < 1.0e-9 ? 1.0 : std::sin (x) / x;
        const double u = ((double) k - centre) / (centre + 0.5);
        const double w = 0.42 + 0.5 * std::cos (juce::MathConstants<double>::pi * u) + 0.08 * std::cos (2.0 * juce::MathConstants<double>::pi * u);
        taps[(size_t) k] = (float) (sinc * w);
    }
    held.assign ((size_t) lookahead, 1.0f);
    queue.assign ((size_t) lookahead + 3, Entry { 1.0f, 0 });
    reset();
}

void Limiter::reset() noexcept
{
    for (auto& d : delay)
        std::fill (d.begin(), d.end(), 0.0f);
    for (auto& r : recent)
        r.fill (0.0f);
    std::fill (held.begin(), held.end(), 1.0f);
    qHead = qTail = pos = dpos = 0;
    index = 0;
    env = 1.0f;
    boxSum = (double) lookahead;
    reductionDb = 0.0f;
}

void Limiter::process (float* const* ch, int numChannels, int n) noexcept
{
    const int nch = juce::jmin (numChannels, maxChannels);
    // the minimum is held over lookahead + 1 samples and averaged over
    // lookahead: at the delayed peak, every averaged value is at most its gain
    const long long window = lookahead + 1;
    const int qSize = (int) queue.size();
    float minGain = 1.0f;
    for (int i = 0; i < n; ++i)
    {
        // the gain this sample needs (stereo-linked, true peak: the
        // interpolated values (8x) around the sample `detectorDelay` ago)
        float peak = 0.0f;
        for (int c = 0; c < nch; ++c)
        {
            auto& r = recent[(size_t) c];
            std::copy_backward (r.begin(), r.end() - 1, r.end());
            r[0] = ch[c][i];
            peak = juce::jmax (peak, truePeakOf (r.data(), taps.data()));
        }
        const float need = peak > ceiling ? ceiling / peak : 1.0f;

        while (qHead != qTail && queue[(size_t) ((qTail - 1 + qSize) % qSize)].gain >= need)
            qTail = (qTail - 1 + qSize) % qSize;
        queue[(size_t) qTail] = { need, index };
        qTail = (qTail + 1) % qSize;
        while (queue[(size_t) qHead].at <= index - window)
            qHead = (qHead + 1) % qSize;
        const float m = queue[(size_t) qHead].gain;

        // instant down, released up
        env = m < env ? m : m + releaseCoeff * (env - m);

        // box average over the lookahead: reaches `m` when the peak comes out
        boxSum += (double) env - (double) held[(size_t) pos];
        held[(size_t) pos] = env;
        const float g = juce::jmin (1.0f, (float) (boxSum / (double) lookahead));

        for (int c = 0; c < nch; ++c)
        {
            auto& d = delay[(size_t) c];
            const float out = d[(size_t) dpos];
            d[(size_t) dpos] = ch[c][i];
            ch[c][i] = out * g;
        }
        dpos = (dpos + 1) % delayLength;
        pos = (pos + 1) % lookahead;
        ++index;
        minGain = juce::jmin (minGain, g);
    }
    reductionDb = -toDb (minGain);
}
float Limiter::truePeakOf (const float* h, const float* t) noexcept
{
    // phase p: sum over j of taps[p + 8 j] * history[j]
    float best = 0.0f;
    for (int p = 0; p < oversampling; ++p)
    {
        float y = 0.0f;
        for (int j = 0; j < tapsPerPhase; ++j)
            y += t[p + oversampling * j] * h[j];
        best = juce::jmax (best, std::abs (y));
    }
    return best;
}
} // namespace sp
