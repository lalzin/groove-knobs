#include "DeEsser.h"

namespace sp
{
void DeEsser::prepare (double sampleRate)
{
    sr = sampleRate;
    usableBands = 0;
    for (int b = 0; b < numBands; ++b)
    {
        bandCoeffs[(size_t) b] = SvfCoeffs::bandpass (bandFrequency (b), sr, 3.0);
        if (bandFrequency (b) < 0.42 * sr)
            usableBands = b + 1;
    }
    voiceCoeffs = SvfCoeffs::lowpass (3000.0, sr, 0.7071);
    envAtt = onePoleCoeff (0.0005, sr);
    envRel = onePoleCoeff (0.020, sr);
    voiceRel = onePoleCoeff (0.040, sr);
    grAtt = onePoleCoeff (0.001, sr);
    grRel = onePoleCoeff (0.045, sr);
    freqCoeff = onePoleCoeff (0.015, sr);
    reset();
}

void DeEsser::reset() noexcept
{
    for (auto& s : bandState) s.reset();
    bandEnv.fill (0.0f);
    voiceState.reset();
    for (auto& s : bellState) s.reset();
    voiceEnv = 0.0f;
    grDb = 0.0f;
    freqHz = 6500.0f;
    countdown = 0;
    updateBell();
}

void DeEsser::setTargets (const Targets& t) noexcept
{
    depth = juce::jmax (0.0f, t.depthDb);
    // the HF bands' peak over the voice band, in dB: about -12 on vowels,
    // around 0 or above on an "s". SIBILANCE 0 -> +4 dB (only harsh "s"),
    // 1 -> -8 dB (every "s" and "t")
    thresholdDb = juce::jmap (juce::jlimit (0.0f, 1.0f, t.sensitivity), 4.0f, -8.0f);
    fixedHz = t.fixedHz > 0.0f ? juce::jmin (t.fixedHz, (float) (0.42 * sr)) : 0.0f;
}

void DeEsser::updateBell() noexcept
{
    bellCoeffs = SvfCoeffs::bell (freqHz, sr, bellQ, -grDb);
}

void DeEsser::process (float* const* ch, int numChannels, int n) noexcept
{
    const float norm = 1.0f / (float) juce::jmax (1, numChannels);
    for (int i = 0; i < n; ++i)
    {
        float m = 0.0f;
        for (int c = 0; c < numChannels; ++c)
            m += ch[c][i];
        m *= norm;

        // --- detection
        int best = 0;
        float bestEnv = 0.0f;
        for (int b = 0; b < usableBands; ++b)
        {
            const float a = std::abs (bandState[(size_t) b].process (m, bandCoeffs[(size_t) b]));
            float& e = bandEnv[(size_t) b];
            e = a > e ? envAtt * e + (1.0f - envAtt) * a : envRel * e + (1.0f - envRel) * a;
            e += 1.0e-20f;
            if (e > bestEnv)
            {
                bestEnv = e;
                best = b;
            }
        }
        const float v = std::abs (voiceState.process (m, voiceCoeffs));
        voiceEnv = v > voiceEnv ? envAtt * voiceEnv + (1.0f - envAtt) * v : voiceRel * voiceEnv + (1.0f - voiceRel) * v;
        voiceEnv += 1.0e-20f;

        const float ratioDb = toDb (bestEnv) - toDb (voiceEnv);
        // silence or hiss: nothing to de-ess below -60 dBFS in the HF bands
        const float over = bestEnv > 1.0e-3f ? ratioDb - thresholdDb : -1.0f;
        const float target = over > 0.0f ? depth * juce::jmin (1.0f, over / 8.0f) : 0.0f;
        grDb = target > grDb ? grAtt * grDb + (1.0f - grAtt) * target : grRel * grDb + (1.0f - grRel) * target;

        // --- frequency of the "s": follows only while a sibilant is there
        if (fixedHz > 0.0f)
            freqHz = freqCoeff * freqHz + (1.0f - freqCoeff) * fixedHz;
        else if (over > 0.0f)
        {
            float pos = (float) best;
            if (best > 0 && best < usableBands - 1)
            {
                const float l = toDb (bandEnv[(size_t) best - 1]), c0 = toDb (bestEnv), r = toDb (bandEnv[(size_t) best + 1]);
                const float den = l - 2.0f * c0 + r;
                if (den < -1.0e-3f)
                    pos += juce::jlimit (-0.5f, 0.5f, 0.5f * (l - r) / den);
            }
            const float hz = lowestHz * std::pow (highestHz / lowestHz, pos / (float) (numBands - 1));
            freqHz = freqCoeff * freqHz + (1.0f - freqCoeff) * hz;
        }

        if (--countdown <= 0)
        {
            countdown = coeffInterval;
            updateBell();
        }

        // --- split-band reduction (a bell at 0 dB is the identity)
        for (int c = 0; c < numChannels; ++c)
            ch[c][i] = bellState[(size_t) c].process (ch[c][i], bellCoeffs);
    }
}
} // namespace sp
