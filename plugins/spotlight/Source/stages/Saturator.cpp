#include "Saturator.h"

namespace sp
{
namespace
{
    /** Fast tanh (Padé 7/6), |error| < 2e-4 up to |x| = 4.97, exact clamp above. */
    inline float fastTanh (float x) noexcept
    {
        if (x > 4.97f) return 1.0f;
        if (x < -4.97f) return -1.0f;
        const float x2 = x * x;
        return x * (135135.0f + x2 * (17325.0f + x2 * (378.0f + x2))) / (135135.0f + x2 * (62370.0f + x2 * (3150.0f + 28.0f * x2)));
    }
} // namespace

float Saturator::shape (float x, float g, int character) noexcept
{
    g = juce::jmax (1.0e-3f, g);
    switch (character)
    {
        case params::tape:
        {
            // x / (1 + |x|)^... : a rounder knee than tanh, symmetric
            const float u = g * x;
            return (u / std::sqrt (1.0f + u * u)) / g;
        }
        case params::console:
        {
            // cubic soft clip, flat beyond |u| = 1.5
            const float u = juce::jlimit (-1.5f, 1.5f, g * x);
            return (u - (4.0f / 27.0f) * u * u * u) / g;
        }
        default:
        {
            const float tb = fastTanh (tubeBias);
            const float norm = 1.0f / (g * (1.0f - tb * tb));
            return (fastTanh (g * x + tubeBias) - tb) * norm;
        }
    }
}

void Saturator::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    using OS = juce::dsp::Oversampling<float>;
    os2 = std::make_unique<OS> ((size_t) maxChannels, (size_t) 1, OS::filterHalfBandPolyphaseIIR, false, true);
    os4 = std::make_unique<OS> ((size_t) maxChannels, (size_t) 2, OS::filterHalfBandPolyphaseIIR, false, true);
    os2->initProcessing ((size_t) maxBlockSize);
    os4->initProcessing ((size_t) maxBlockSize);
    latency2 = juce::roundToInt (os2->getLatencyInSamples());
    latency4 = juce::roundToInt (os4->getLatencyInSamples());
    driveAt.assign ((size_t) maxBlockSize, 1.0f);
    wetAt.assign ((size_t) maxBlockSize, 0.0f);
    for (auto& d : dc)
        d.prepare (sr * 4.0, 8.0);
    reset();
}

void Saturator::reset() noexcept
{
    if (os2 != nullptr) os2->reset();
    if (os4 != nullptr) os4->reset();
    for (auto& d : dc) d.reset();
    for (auto& s : tapeState) s.reset();
    fade = 1.0f;
    fadeStep = 0.0f;
    previous = character;
    snap = true;
}

void Saturator::setTargets (const Targets& t, int start, int n) noexcept
{
    if (t.character != character)
    {
        previous = character;
        character = t.character;
        fade = 0.0f;
        fadeStep = (float) (1.0 / (0.020 * sr));
    }
    if (snap)
    {
        driveNow = t.drive;
        wetNow = t.wet;
        snap = false;
    }
    const float d0 = driveNow, w0 = wetNow;
    driveNow += 0.2f * (t.drive - driveNow);
    wetNow += 0.2f * (t.wet - wetNow);
    for (int i = 0; i < n && start + i < (int) driveAt.size(); ++i)
    {
        const float f = (float) (i + 1) / (float) n;
        driveAt[(size_t) (start + i)] = d0 + f * (driveNow - d0);
        wetAt[(size_t) (start + i)] = w0 + f * (wetNow - w0);
    }
    // tape: the top end dips a little with the drive (up to -2 dB at 10 kHz)
    if (character == params::tape || previous == params::tape)
    {
        const float dip = -2.0f * juce::jlimit (0.0f, 1.0f, (driveNow - 1.0f) / 3.0f) * wetNow;
        if (std::abs (dip - tapeDipDb) > 0.01f || start == 0)
        {
            tapeDipDb = dip;
            tapeDip = SvfCoeffs::highShelf (juce::jmin (10000.0, 0.4 * sr), sr, 0.7071, tapeDipDb);
        }
    }
}

void Saturator::process (juce::AudioBuffer<float>& buffer, int numChannels, int n) noexcept
{
    auto& os = hq ? *os4 : *os2;
    const int factor = hq ? 4 : 2;
    const int nch = juce::jmin (numChannels, maxChannels);
    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) nch, (size_t) n);
    auto up = os.processSamplesUp (block);
    const int upN = (int) up.getNumSamples();

    for (int c = 0; c < nch; ++c)
    {
        float* x = up.getChannelPointer ((size_t) c);
        float fd = fade;
        for (int j = 0; j < upN; ++j)
        {
            const int i = juce::jmin (j / factor, n - 1);
            const float g = driveAt[(size_t) i], w = wetAt[(size_t) i];
            const float in = x[j];
            float y = shape (in, g, character);
            if (fd < 1.0f)
            {
                y = shape (in, g, previous) + fd * (y - shape (in, g, previous));
                fd = juce::jmin (1.0f, fd + fadeStep / (float) factor);
            }
            // the tube's bias makes DC on loud material: removed (only what the curve added)
            if (character == params::tube || previous == params::tube)
                y = in + dc[(size_t) c].process (y - in);
            x[j] = in + w * (y - in);
        }
        if (c == nch - 1)
        {
            fade = fd;
            if (fade >= 1.0f)
                previous = character; // the crossfade is over
        }
    }
    os.processSamplesDown (block);

    if (character == params::tape || previous == params::tape)
        for (int c = 0; c < nch; ++c)
        {
            float* x = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
                x[i] = tapeState[(size_t) c].process (x[i], tapeDip);
        }
}
} // namespace sp
