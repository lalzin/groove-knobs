#pragma once
// HANDS UP - the roll: when the hits fall while a note is held.
//
// Three ways (ROLL):
//   RAMP  : 1/4 -> 1/8 -> 1/16 -> 1/32 (-> 1/64) as the build goes. STEP changes
//           division in steps on the bar (or the beat for short builds), every
//           hit on the host's grid; SMOOTH speeds up continuously (exponential
//           rate, from 1 hit per beat to the top division), back on the grid
//           once the build is complete.
//   FIXED : one division (1/4 .. 1/128), straight, triplet or dotted, on the grid.
//   FREE  : 2..64 Hz, not tied to the tempo.
// The build's progress (0..1) comes from AUTO RISE (beats elapsed / its
// length; LOOP: a length the engine gives, the host's loop) or, with AUTO RISE off, from HYPE (the big knob).
// Velocity rises with the build (40 % -> 100 %) with a small human
// variation; SWING delays every second hit of the grid modes.
// Pure code (no JUCE audio objects), real-time safe: one call per sample.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace hu
{
struct RollSettings
{
    enum class Mode { ramp, fixed, free };
    enum class Feel { straight, triplet, dotted };

    Mode mode = Mode::ramp;
    bool smooth = false;           // RAMP: SMOOTH (continuous) instead of STEP
    bool to64 = false;             // RAMP: up to 1/64 (else 1/32)
    int rampFrom = 0;              // RAMP: first division, 0 = 1/4, 1 = 1/8, 2 = 1/16
    int fixedDivision = 2;         // FIXED: 0 = 1/4, 1 = 1/8 ... 5 = 1/128
    Feel feel = Feel::straight;    // FIXED
    double swing = 0.0;            // 0..0.75: every second grid hit later by swing x half the interval
    double freeHz = 16.0;          // FREE: 2..64 Hz
    double human = 0.05;           // velocity variation (+/-, fraction)
    int riseBars = 8;              // AUTO RISE length in bars (0 = off: HYPE drives the build)
    double riseTotal = 0.0;        // > 0: AUTO RISE LOOP: the build's length in beats (replaces riseBars) ...
    double riseElapsed = 0.0;      // ... and the beats elapsed in it (the engine re-targets it to the host's loop)
    double velStart = 0.4, velEnd = 1.0; // velocity at the start / end of the build
    bool reverse = false;          // DOWNLIFTER: the ramp slows down (top division -> 1/4)
    bool sequencer = false;        // the step pattern replaces RAMP (at FIXED's division)
    const float* steps = nullptr;  // the steps' velocities (0 = rest), read by the audio thread
    const float* chances = nullptr; // each step's chance to play (0..1; null: always)
    int seqSteps = 16;             // the sequence's length: 16, 32 or 64 steps

    /** Number of RAMP stages: from rampFrom (1/4, 1/8 or 1/16) to 1/32 (or 1/64). */
    int rampStages() const noexcept { return (to64 ? 5 : 4) - std::clamp (rampFrom, 0, 2); }
};

class RollEngine
{
public:
    struct Hit
    {
        bool fired = false;
        float velocity = 0.0f;
    };

    /** Starts a build at `beat` (quarter notes). `onGrid`: the host plays, the
        grid is the host's (beat 0 = bar 1); otherwise the grid starts at the
        note. `tolBeats`: a note this little after a grid point (a live
        player's lateness) counts as on it. */
    void start (double beat, bool onGrid, double tolBeats, std::uint32_t seed) noexcept
    {
        active = true;
        double origin = beat;
        if (onGrid)
        {
            // snap the start to the nearest 1/16 when it is that close
            const double g = std::round (beat * 4.0) / 4.0;
            if (std::abs (beat - g) <= tolBeats)
                origin = g;
            gridOrigin = 0.0;
        }
        else
            gridOrigin = origin;
        buildOrigin = origin;
        startBeat = beat;
        tolerance = tolBeats;
        rng = seed == 0 ? 0x9E3779B9u : seed;
        chanceRng = rng ^ 0xA5A5A5A5u;
        progressNow = 0.0;
        interval = 0.0;
        haveNext = false;
        phase = 1.0; // SMOOTH / FREE: the first hit at once
        hitIndex = 0;
    }

    void stop() noexcept { active = false; }
    bool isActive() const noexcept { return active; }
    double progress() const noexcept { return progressNow; }
    /** The current interval between hits, in beats (0 = FREE / not started). */
    double intervalBeats() const noexcept { return interval; }
    double getBuildOrigin() const noexcept { return buildOrigin; }
    /** The sequencer's step that played last (0 .. seqSteps - 1). */
    int getCurrentStep() const noexcept { return currentStep; }

    /** One sample at `beat` (beats advance `bps` per sample, `sr` Hz). `hype`:
        the big knob (0..1), which picks the RAMP step when AUTO RISE is off;
        `build`: the build value the velocity follows (0..1). */
    Hit tick (double beat, double bps, double sr, double beatsPerBar, float hype, double build, const RollSettings& s) noexcept
    {
        Hit h;
        if (! active)
            return h;
        beatsPerBarCache = beatsPerBar;
        buildNow = std::clamp (build, 0.0, 1.0);

        // --- the build's progress
        const bool byLength = s.riseTotal > 0.0;
        const double total = byLength ? s.riseTotal : s.riseBars * beatsPerBar;
        const double elapsed = std::max (0.0, byLength ? s.riseElapsed : beat - buildOrigin);
        progressNow = byLength || s.riseBars > 0 ? std::min (1.0, elapsed / total) : (double) std::clamp (hype, 0.0f, 1.0f);

        if (s.mode == RollSettings::Mode::free && ! s.sequencer)
        {
            interval = 0.0;
            phase += std::clamp (s.freeHz, 2.0, 64.0) / sr;
            if (phase >= 1.0)
            {
                phase -= std::floor (phase);
                h = fire (s);
            }
            return h;
        }

        if (s.mode == RollSettings::Mode::ramp && s.smooth && ! s.sequencer && progressNow < 1.0)
        {
            const double k = s.rampStages() - 1;
            const double rate = std::exp2 (std::clamp (s.rampFrom, 0, 2) + k * (s.reverse ? 1.0 - progressNow : progressNow)); // hits per beat
            interval = 1.0 / rate;
            phase += rate * bps;
            haveNext = false; // back on the grid at the end: from the next grid point
            if (phase >= 1.0)
            {
                phase -= std::floor (phase);
                lastNominal = beat;
                lastHitBeat = beat;
                h = fire (s);
            }
            return h;
        }

        // --- grid modes (FIXED, RAMP STEP, RAMP SMOOTH once complete)
        const double d = gridInterval (s, elapsed, total);
        if (std::abs (d - interval) > 1.0e-12 || ! haveNext)
        {
            const bool first = ! haveNext && hitIndex == 0;
            interval = d;
            scheduleFrom (lastNominal, first, beat, bps, s);
        }
        if (beat + 0.5 * bps >= nextActual) // the sample nearest the hit
        {
            lastNominal = nextNominal;
            lastHitBeat = beat;
            float stepVel = 1.0f;
            if (s.sequencer && s.steps != nullptr)
            {
                const auto k = (long long) std::llround ((lastNominal - gridOrigin) / interval);
                const int n = std::clamp (s.seqSteps, 1, 64);
                currentStep = (int) (((k % n) + n) % n);
                stepVel = std::clamp (s.steps[currentStep], 0.0f, 1.0f);
                // the step's chance: a roll of the dice (its own generator: the
                // velocity's human variation stays the same)
                if (stepVel > 0.0f && s.chances != nullptr && s.chances[currentStep] < 1.0f)
                {
                    chanceRng ^= chanceRng << 13;
                    chanceRng ^= chanceRng >> 17;
                    chanceRng ^= chanceRng << 5;
                    if ((float) (chanceRng & 0xFFFFFF) / (float) 0xFFFFFF >= std::clamp (s.chances[currentStep], 0.0f, 1.0f))
                        stepVel = 0.0f;
                }
            }
            if (stepVel > 0.0f)
            {
                h = fire (s);
                h.velocity *= stepVel;
            }
            scheduleFrom (lastNominal, false, beat, bps, s);
        }
        return h;
    }

    /** Division (beats) of the i-th RAMP stage: 1/4 = 1 beat, 1/8 = 0.5 ... */
    static double stageBeats (int stage) noexcept { return std::ldexp (1.0, -stage); }
    /** FIXED's division in beats (index 0 = 1/4 .. 5 = 1/128), with its feel. */
    static double fixedBeats (int index, RollSettings::Feel feel) noexcept
    {
        const double d = std::ldexp (1.0, -std::clamp (index, 0, 5));
        return feel == RollSettings::Feel::triplet ? d * 2.0 / 3.0 : feel == RollSettings::Feel::dotted ? d * 1.5 : d;
    }

    /** RAMP STEP's stage at `elapsed` beats of a `total`-beat build (or for a
        HYPE value when total = 0): stages change on bar lines, or on beats
        when the build has fewer bars than stages. */
    static int rampStage (const RollSettings& s, double elapsed, double total, double beatsPerBar, double hype) noexcept
    {
        const int n = s.rampStages();
        if (total <= 0.0)
            return std::min (n - 1, (int) std::floor (hype * n));
        const double unit = total / beatsPerBar >= n ? beatsPerBar : 1.0;
        const double q = std::floor (elapsed / unit + 1.0e-9) * unit;
        return std::min (n - 1, (int) std::floor (q / total * n + 1.0e-9));
    }

private:
    double gridInterval (const RollSettings& s, double elapsed, double total) const noexcept
    {
        if (s.mode == RollSettings::Mode::fixed || s.sequencer)
            return fixedBeats (s.fixedDivision, s.feel);
        if (s.smooth) // complete: the top division (DOWNLIFTER: the slowest)
            return stageBeats (std::clamp (s.rampFrom, 0, 2) + (s.reverse ? 0 : s.rampStages() - 1));
        const int st = rampStage (s, elapsed, total, beatsPerBarCache, progressNow);
        return stageBeats (std::clamp (s.rampFrom, 0, 2) + (s.reverse ? s.rampStages() - 1 - st : st));
    }

public:
    /** The bar length used by RAMP STEP (set by the engine each block). */
    double beatsPerBarCache = 4.0;

private:
    /** The next grid point: for the first hit, the last one at or before
        the note when the note is within the tolerance after it (played at
        once), else the next one; later, the next one after `from`, never in
        the past (beyond the half sample of rounding) and never closer than
        half an interval to the last hit (a change of division, the end of
        SMOOTH: no flam). Then its swung time. */
    void scheduleFrom (double from, bool first, double now, double bps, const RollSettings& s) noexcept
    {
        const double d = interval;
        double k;
        if (first)
        {
            k = std::floor ((startBeat - gridOrigin) / d + 1.0e-9);
            if (startBeat - (gridOrigin + k * d) > tolerance)
                k += 1.0;
        }
        else
        {
            k = std::floor ((from - gridOrigin) / d + 1.0e-9) + 1.0;
            k = std::max (k, std::ceil ((now - 0.5 * bps - gridOrigin) / d - 1.0e-9));
            if (hitIndex > 0)
                while (gridOrigin + k * d - lastHitBeat < 0.5 * d - bps) // (a hit lands up to half a sample late)
                    k += 1.0;
        }
        nextNominal = gridOrigin + k * d;
        const bool odd = std::fmod (std::abs (k), 2.0) >= 1.0;
        nextActual = nextNominal + (odd ? std::clamp (s.swing, 0.0, 0.75) * d * 0.5 : 0.0);
        haveNext = true;
    }

    Hit fire (const RollSettings& s) noexcept
    {
        Hit h;
        h.fired = true;
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        const double u = (double) (rng & 0xFFFFFF) / (double) 0xFFFFFF * 2.0 - 1.0;
        const double v = (s.velStart + (s.velEnd - s.velStart) * buildNow) * (1.0 + std::clamp (s.human, 0.0, 0.2) * u);
        h.velocity = (float) std::clamp (v, 0.0, 1.0);
        ++hitIndex;
        return h;
    }

    bool active = false, haveNext = false;
    double gridOrigin = 0.0, buildOrigin = 0.0, startBeat = 0.0, tolerance = 0.0;
    double progressNow = 0.0, buildNow = 0.0, interval = 0.0, phase = 0.0;
    int currentStep = 0;
    double nextNominal = 0.0, nextActual = 0.0, lastNominal = 0.0, lastHitBeat = 0.0;
    std::uint32_t rng = 1, chanceRng = 2;
    std::int64_t hitIndex = 0;
};
} // namespace hu
