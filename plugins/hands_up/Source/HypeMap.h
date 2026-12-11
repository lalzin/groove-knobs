#pragma once
// HANDS UP - the curves: how the build value (0..1, from HYPE or AUTO RISE)
// drives each of the five effects, and AUTO RISE's shapes.
//
//   effect            0                 1
//   high-pass         20 Hz             800 Hz (exponential in frequency)
//   pitch             0                 +12 semitones (PITCH depth, up to +24)
//   reverb            5 % mix           60 % mix, the decay longer
//   noise (whoosh)    silent            -12 dBFS, its filter open
//   riser (supersaw)  silent            full, one octave higher
//
// Each effect has its switch, its amount and its curve (FX panel).

#include <algorithm>
#include <cmath>

namespace hu::hype
{
enum class Curve { linear, exponential, tension, early, sCurve, steps, wobble };
inline constexpr int numCurves = 7;

/** Shapes a 0..1 value. Linear; exponential (slow start); tension (slow,
    then very fast at the very end); early (fast, then settling); S-curve;
    steps (four stairs); wobble (waves on the way). 0 -> 0, 1 -> 1. */
inline double shape (double x, Curve c) noexcept
{
    x = std::clamp (x, 0.0, 1.0);
    switch (c)
    {
        case Curve::exponential:
            return (std::exp (3.0 * x) - 1.0) / (std::exp (3.0) - 1.0);
        case Curve::tension:
            return 0.25 * x + 0.75 * std::pow (x, 8.0);
        case Curve::early: // fast at first, then it settles
            return 1.0 - std::pow (1.0 - x, 3.0);
        case Curve::sCurve: // slow, fast in the middle, slow again
            return x * x * (3.0 - 2.0 * x);
        case Curve::steps: // four stairs (the last on the top)
            return std::min (1.0, std::floor (x * 4.0 + 1.0e-9) / 4.0 + (x >= 1.0 ? 0.0 : 0.25 * std::pow (x * 4.0 - std::floor (x * 4.0 + 1.0e-9), 12.0)));
        case Curve::wobble: // rising, with six waves on the way (0 and 1 kept)
            return std::clamp (x + 0.6 * x * (1.0 - x) * std::sin (6.283185307179586 * 6.0 * x), 0.0, 1.0);
        case Curve::linear:
        default:
            return x;
    }
}

inline Curve curveFromIndex (int i) noexcept { return static_cast<Curve> (std::clamp (i, 0, numCurves - 1)); }

/** START: an effect waits until the build reaches `start` (0..0.95), then
    covers its whole range over the rest. */
inline double fromStart (double x, double start) noexcept
{
    start = std::clamp (start, 0.0, 0.95);
    return std::clamp ((x - start) / (1.0 - start), 0.0, 1.0);
}

/** High-pass cutoff (Hz): 20 Hz -> 800 Hz, exponential in frequency. */
inline double highPassHz (double v) noexcept { return 20.0 * std::pow (40.0, std::clamp (v, 0.0, 1.0)); }
/** Pitch (semitones): 0 -> `depth` (12 by default, up to 24). */
inline double pitchSemitones (double v, double depth) noexcept { return std::clamp (v, 0.0, 1.0) * depth; }
/** Reverb wet mix: 5 % -> 60 %. */
inline double reverbMix (double v) noexcept { return 0.05 + 0.55 * std::clamp (v, 0.0, 1.0); }
/** Noise level (linear): silent -> -12 dBFS. */
inline double noiseGain (double v) noexcept { return 0.2512 * std::clamp (v, 0.0, 1.0); }
/** Noise low-pass: 400 Hz -> 14 kHz (the whoosh opens). */
inline double noiseCutoffHz (double v) noexcept { return 400.0 * std::pow (35.0, std::clamp (v, 0.0, 1.0)); }
/** Riser level (linear): silent -> full (each voice scaled by the voice count). */
inline double riserGain (double v) noexcept
{
    v = std::clamp (v, 0.0, 1.0);
    return 0.16 * v * v * (3.0 - 2.0 * v) + 0.06 * v; // fades in softly, ends at 0.22
}
/** Riser pitch: one octave up over the build (factor 1 -> 2). */
inline double riserRatio (double v) noexcept { return std::exp2 (std::clamp (v, 0.0, 1.0)); }
/** Riser low-pass: 900 Hz -> 12 kHz. */
inline double riserCutoffHz (double v) noexcept { return 900.0 * std::pow (13.33, std::clamp (v, 0.0, 1.0)); }
} // namespace hu::hype
