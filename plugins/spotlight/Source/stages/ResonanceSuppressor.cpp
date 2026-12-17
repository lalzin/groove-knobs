#include "ResonanceSuppressor.h"

namespace sp
{
void ResonanceSuppressor::prepare (double sampleRate)
{
    sr = sampleRate;
    // ~47 Hz per bin at every rate: 1024 points at 44.1 / 48 kHz, 2048 at 96, 4096 at 192
    const int order = juce::jlimit (8, 13, (int) std::lround (std::log2 (sr / 46.875)));
    fftSize = 1 << order;
    hop = fftSize / 2;
    binHz = sr / fftSize;
    fft = std::make_unique<juce::dsp::FFT> (order);
    input.assign ((size_t) fftSize, 0.0f);
    windowTable.resize ((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i)
        windowTable[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) fftSize);
    fftData.assign ((size_t) fftSize * 2, 0.0f);
    const size_t bins = (size_t) fftSize / 2 + 1;
    levelDb.assign (bins, 0.0f);
    peakEnv.assign (bins, 0.0f);
    smoothEnv.assign (bins, 0.0f);
    prefix.assign (bins + 1, 0.0f);
    excess.assign (bins, 0.0f);
    kLo = juce::jmax (2, (int) std::ceil (lowestHz / binHz));
    kHi = juce::jmin ((int) bins - 3, (int) std::floor (juce::jmin ((double) highestHz, 0.42 * sr) / binHz));
    excessCoeff = onePoleCoeff (0.25, sr / hop);
    reset();
}

void ResonanceSuppressor::reset() noexcept
{
    std::fill (input.begin(), input.end(), 0.0f);
    std::fill (excess.begin(), excess.end(), 0.0f);
    fill = writePos = 0;
    for (auto& b : bands)
        b = Band {};
    for (auto& chs : state)
        for (auto& s : chs)
            s.reset();
    for (auto& c : coeffs)
        c = SvfCoeffs::bell (1000.0, sr, bellQ, 0.0f);
}

void ResonanceSuppressor::setTargets (const Targets& t) noexcept
{
    depth = juce::jmax (0.0f, t.depthDb);
    pitchHz = t.pitchHz;
}

float ResonanceSuppressor::getReductionDb() const noexcept
{
    float m = 0.0f;
    for (const auto& b : bands)
        m = juce::jmax (m, -b.db);
    return m;
}

void ResonanceSuppressor::analyse() noexcept
{
    // the last fftSize samples, windowed
    float ms = 0.0f;
    for (int i = 0; i < fftSize; ++i)
    {
        const float x = input[(size_t) ((writePos + i) & (fftSize - 1))];
        ms += x * x;
        fftData[(size_t) i] = x * windowTable[(size_t) i];
    }
    ms /= (float) fftSize;
    if (ms < fromDb (gateDb) * fromDb (gateDb))
        return; // a pause: the detection holds
    std::fill (fftData.begin() + fftSize, fftData.end(), 0.0f);
    fft->performFrequencyOnlyForwardTransform (fftData.data(), true);

    // the bins we look at, with margins for the envelopes
    const int h = pitchHz > 0.0f ? juce::jlimit (1, 12, (int) std::lround (0.6 * pitchHz / binHz)) : 1;
    const int last = fftSize / 2;
    const int from = juce::jmax (0, kLo / 2 - h), to = juce::jmin (last, kHi + kHi / 3 + 2 * h);
    for (int k = from; k <= to; ++k)
        levelDb[(size_t) k] = 20.0f * std::log10 (fftData[(size_t) k] + 1.0e-9f);

    // 1. the comb's tops (max over +-h), then their mean over +-h
    for (int k = from; k <= to; ++k)
    {
        float m = levelDb[(size_t) k];
        for (int j = juce::jmax (from, k - h); j <= juce::jmin (to, k + h); ++j)
            m = juce::jmax (m, levelDb[(size_t) j]);
        peakEnv[(size_t) k] = m;
    }
    prefix[(size_t) from] = 0.0f;
    for (int k = from; k <= to; ++k)
        prefix[(size_t) k + 1] = prefix[(size_t) k] + peakEnv[(size_t) k];
    auto mean = [&] (int a, int b) {
        a = juce::jmax (from, a);
        b = juce::jmin (to, b);
        return (prefix[(size_t) b + 1] - prefix[(size_t) a]) / (float) (b - a + 1);
    };
    for (int k = from; k <= to; ++k)
        smoothEnv[(size_t) k] = mean (k - h, k + h);
    // prefix sums of the smoothed envelope for the broad one
    for (int k = from; k <= to; ++k)
        prefix[(size_t) k + 1] = prefix[(size_t) k] + smoothEnv[(size_t) k];

    // 2. + 3. the excess over the broad envelope, averaged in time. The
    // envelope is the higher of the two sides (+-25 %, without the middle):
    // a bump is above both, a slope or a cliff (the end of the harmonics) is not
    for (int k = kLo; k <= kHi; ++k)
    {
        const int w = juce::jmax (3 + 2 * h, k / 4), gap = juce::jmax (h + 1, w / 2);
        const float side = juce::jmax (mean (k - w, k - gap), mean (k + gap, k + w));
        const float e = juce::jmax (0.0f, smoothEnv[(size_t) k] - side);
        float& x = excess[(size_t) k];
        x = excessCoeff * x + (1.0f - excessCoeff) * e + 1.0e-12f;
    }

    // the strongest local maxima, at least 1/4 octave apart, not the fundamental
    std::array<float, numBands> pk {}, pe {};
    int count = 0;
    for (int k = kLo + 1; k < kHi; ++k)
    {
        const float x = excess[(size_t) k];
        if (x <= thresholdDb || x < excess[(size_t) k - 1] || x < excess[(size_t) k + 1])
            continue;
        const float l = excess[(size_t) k - 1], r = excess[(size_t) k + 1];
        const float den = l - 2.0f * x + r;
        const float pos = (float) k + (den < -1.0e-6f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (l - r) / den) : 0.0f);
        const float hz = (float) (pos * binHz);
        if (pitchHz > 0.0f && std::abs (hz / pitchHz - 1.0f) < 0.15f)
            continue;
        // close to a stronger one already kept? keep the stronger
        int clash = -1;
        for (int i = 0; i < count; ++i)
            if (std::abs (std::log2 (hz / pk[(size_t) i])) < 0.25f)
                clash = i;
        if (clash >= 0)
        {
            if (x > pe[(size_t) clash])
            {
                pk[(size_t) clash] = hz;
                pe[(size_t) clash] = x;
            }
            continue;
        }
        if (count < numBands)
        {
            pk[(size_t) count] = hz;
            pe[(size_t) count] = x;
            ++count;
        }
        else
        {
            int weakest = 0;
            for (int i = 1; i < numBands; ++i)
                if (pe[(size_t) i] < pe[(size_t) weakest])
                    weakest = i;
            if (x > pe[(size_t) weakest])
            {
                pk[(size_t) weakest] = hz;
                pe[(size_t) weakest] = x;
            }
        }
    }
    assign (pk.data(), pe.data(), count);
}

void ResonanceSuppressor::assign (const float* peakHz, const float* peakExcess, int numPeaks) noexcept
{
    std::array<bool, numBands> taken {};
    std::array<bool, numBands> used {};
    // each peak keeps the band already near it (within 1/3 octave)
    for (int p = 0; p < numPeaks; ++p)
    {
        int best = -1;
        float bestD = 1.0f / 3.0f;
        for (int b = 0; b < numBands; ++b)
        {
            if (taken[(size_t) b] || (bands[(size_t) b].db > -0.05f && bands[(size_t) b].targetDb > -0.05f))
                continue;
            const float d = std::abs (std::log2 (peakHz[p] / bands[(size_t) b].targetHz));
            if (d < bestD)
            {
                bestD = d;
                best = b;
            }
        }
        if (best >= 0)
        {
            taken[(size_t) best] = used[(size_t) p] = true;
            auto& band = bands[(size_t) best];
            band.targetHz = peakHz[p];
            band.pendingHz = 0.0f;
            band.targetDb = -juce::jmin (depth, depth * (peakExcess[p] - thresholdDb) / rangeDb);
        }
    }
    // the new peaks take the free bands (a band still cutting elsewhere fades out first)
    for (int p = 0; p < numPeaks; ++p)
    {
        if (used[(size_t) p])
            continue;
        int best = -1;
        for (int b = 0; b < numBands; ++b)
            if (! taken[(size_t) b] && (best < 0 || bands[(size_t) b].db > bands[(size_t) best].db))
                best = b;
        if (best < 0)
            break;
        taken[(size_t) best] = true;
        auto& band = bands[(size_t) best];
        const float cut = -juce::jmin (depth, depth * (peakExcess[p] - thresholdDb) / rangeDb);
        if (band.db > -0.5f)
        {
            band.hz = band.targetHz = peakHz[p];
            band.pendingHz = 0.0f;
            band.targetDb = cut;
        }
        else
        {
            band.pendingHz = peakHz[p];
            band.targetDb = 0.0f;
        }
    }
    // the others let go
    for (int b = 0; b < numBands; ++b)
        if (! taken[(size_t) b])
        {
            bands[(size_t) b].targetDb = 0.0f;
            bands[(size_t) b].pendingHz = 0.0f;
        }
}

void ResonanceSuppressor::updateBands (int n) noexcept
{
    const double dt = (double) n / sr;
    const float att = (float) std::exp (-dt / 0.040), rel = (float) std::exp (-dt / 0.250), glide = (float) std::exp (-dt / 0.080);
    for (int b = 0; b < numBands; ++b)
    {
        auto& band = bands[(size_t) b];
        if (band.pendingHz > 0.0f && band.db > -0.5f)
        {
            band.hz = band.targetHz = band.pendingHz;
            band.pendingHz = 0.0f;
        }
        // the depth can drop under the target in the meantime (knob turned down)
        const float target = juce::jmax (band.targetDb, -depth);
        const float c = target < band.db ? att : rel;
        band.db = c * band.db + (1.0f - c) * target;
        if (band.db > -1.0e-4f)
            band.db = 0.0f;
        band.hz = std::exp2 (glide * std::log2 (band.hz) + (1.0f - glide) * std::log2 (band.targetHz));
        coeffs[(size_t) b] = SvfCoeffs::bell (band.hz, sr, bellQ, band.db);
    }
}

void ResonanceSuppressor::process (float* const* ch, int numChannels, int n) noexcept
{
    const int nch = juce::jmin (numChannels, maxChannels);
    const float norm = 1.0f / (float) juce::jmax (1, nch);
    for (int i = 0; i < n; ++i)
    {
        float m = 0.0f;
        for (int c = 0; c < nch; ++c)
            m += ch[c][i];
        input[(size_t) writePos] = m * norm;
        writePos = (writePos + 1) & (fftSize - 1);
        if (++fill >= hop)
        {
            fill = 0;
            analyse();
        }
    }
    updateBands (n);

    for (int c = 0; c < nch; ++c)
    {
        auto& st = state[(size_t) c];
        float* x = ch[c];
        for (int i = 0; i < n; ++i)
        {
            float y = x[i];
            for (int b = 0; b < numBands; ++b)
                y = st[(size_t) b].process (y, coeffs[(size_t) b]);
            x[i] = y;
        }
    }
}
} // namespace sp
