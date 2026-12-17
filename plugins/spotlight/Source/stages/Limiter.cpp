#include "Limiter.h"

namespace sp
{
void Limiter::prepare (double sr)
{
    lookahead = juce::jmax (1, (int) std::lround (lookaheadSeconds * sr));
    ceiling = fromDb (ceilingDb);
    releaseCoeff = onePoleCoeff (releaseSeconds, sr);
    for (auto& d : delay)
        d.assign ((size_t) lookahead, 0.0f);
    held.assign ((size_t) lookahead, 1.0f);
    queue.assign ((size_t) lookahead + 3, Entry { 1.0f, 0 });
    reset();
}

void Limiter::reset() noexcept
{
    for (auto& d : delay)
        std::fill (d.begin(), d.end(), 0.0f);
    std::fill (held.begin(), held.end(), 1.0f);
    qHead = qTail = pos = 0;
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
        // the gain this sample needs (stereo-linked)
        float peak = 0.0f;
        for (int c = 0; c < nch; ++c)
            peak = juce::jmax (peak, std::abs (ch[c][i]));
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
            const float out = d[(size_t) pos];
            d[(size_t) pos] = ch[c][i];
            ch[c][i] = out * g;
        }
        pos = (pos + 1) % lookahead;
        ++index;
        minGain = juce::jmin (minGain, g);
    }
    reductionDb = -toDb (minGain);
}
} // namespace sp
