#pragma once

#include <groove_core/groove_core.h>

namespace sp
{
/** Linear trapezoidal state-variable filter (A. Simper, Cytomic), with the
    mixing coefficients of every mode the chain needs. Modulation-friendly:
    coefficients can change on every sample without clicks or blow-ups.

        out = m0 · v0 + m1 · v1 + m2 · v2

    One Coeffs can drive several channel states (stereo-linked filters). */
struct SvfCoeffs
{
    float a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    float m0 = 1.0f, m1 = 0.0f, m2 = 0.0f;

    static float warp (double fc, double fs) noexcept
    {
        const double f = juce::jlimit (5.0, 0.49 * fs, fc);
        return (float) std::tan (juce::MathConstants<double>::pi * f / fs);
    }

    void setCore (float g, float k) noexcept
    {
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    static SvfCoeffs lowpass (double fc, double fs, double q) noexcept
    {
        SvfCoeffs c;
        c.setCore (warp (fc, fs), (float) (1.0 / q));
        c.m0 = 0.0f; c.m1 = 0.0f; c.m2 = 1.0f;
        return c;
    }

    static SvfCoeffs highpass (double fc, double fs, double q) noexcept
    {
        SvfCoeffs c;
        const float k = (float) (1.0 / q);
        c.setCore (warp (fc, fs), k);
        c.m0 = 1.0f; c.m1 = -k; c.m2 = -1.0f;
        return c;
    }

    /** Band-pass with a gain of exactly 1 at fc (constant-Q). */
    static SvfCoeffs bandpass (double fc, double fs, double q) noexcept
    {
        SvfCoeffs c;
        const float k = (float) (1.0 / q);
        c.setCore (warp (fc, fs), k);
        c.m0 = 0.0f; c.m1 = k; c.m2 = 0.0f;
        return c;
    }

    /** Peaking EQ (bell): `gainDb` at fc, 0 dB far from it. */
    static SvfCoeffs bell (double fc, double fs, double q, float gainDb) noexcept
    {
        SvfCoeffs c;
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float k = (float) (1.0 / (q * A));
        c.setCore (warp (fc, fs), k);
        c.m0 = 1.0f; c.m1 = k * (A * A - 1.0f); c.m2 = 0.0f;
        return c;
    }

    static SvfCoeffs lowShelf (double fc, double fs, double q, float gainDb) noexcept
    {
        SvfCoeffs c;
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float k = (float) (1.0 / q);
        c.setCore (warp (fc, fs) / std::sqrt (A), k);
        c.m0 = 1.0f; c.m1 = k * (A - 1.0f); c.m2 = A * A - 1.0f;
        return c;
    }

    static SvfCoeffs highShelf (double fc, double fs, double q, float gainDb) noexcept
    {
        SvfCoeffs c;
        const float A = std::pow (10.0f, gainDb / 40.0f);
        const float k = (float) (1.0 / q);
        c.setCore (warp (fc, fs) * std::sqrt (A), k);
        c.m0 = A * A; c.m1 = k * (1.0f - A) * A; c.m2 = 1.0f - A * A;
        return c;
    }
};

struct SvfState
{
    float ic1 = 0.0f, ic2 = 0.0f;

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    inline float process (float v0, const SvfCoeffs& c) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = c.a1 * ic1 + c.a2 * v3;
        const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
    }
};

/** First-order TPT high-pass (the extra 6 dB/oct of the 18 dB/oct HPF). */
struct OnePoleHp
{
    float G = 0.0f, s = 0.0f;

    void set (double fc, double fs) noexcept
    {
        const float g = SvfCoeffs::warp (fc, fs);
        G = g / (1.0f + g);
    }
    void reset() noexcept { s = 0.0f; }
    inline float process (float x) noexcept
    {
        const float v = (x - s) * G;
        const float lp = v + s;
        s = lp + v;
        return x - lp;
    }
};

/** One-pole coefficient for a time constant (seconds) at a rate (Hz). */
inline float onePoleCoeff (double seconds, double rate) noexcept
{
    return seconds <= 0.0 ? 0.0f : (float) std::exp (-1.0 / (seconds * rate));
}

inline float toDb (float linear) noexcept { return 20.0f * std::log10 (juce::jmax (linear, 1.0e-9f)); }
inline float fromDb (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
} // namespace sp
