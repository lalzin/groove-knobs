#pragma once

#include "../dsp/SvfEq.h"

namespace sp
{
/** Lookahead peak limiter, stereo-linked, at the very end of the chain.

    Each sample's needed gain (ceiling / peak) is held over the lookahead
    window (running minimum), released exponentially, then averaged over
    the same window: the gain is down exactly when the delayed peak comes
    out, with a smooth (box-shaped) attack. The signal is delayed by the
    lookahead (reported as latency). Ceiling -1 dBFS (sample peak). */
class Limiter
{
public:
    static constexpr int maxChannels = 2;
    static constexpr float lookaheadSeconds = 0.0015f, releaseSeconds = 0.08f;
    static constexpr float ceilingDb = -1.0f;

    void prepare (double sampleRate);
    void reset() noexcept;
    static constexpr int oversampling = 8, tapsPerPhase = 16, detectorDelay = tapsPerPhase / 2;
    int getLatencySamples() const noexcept { return lookahead + detectorDelay; }
    /** The interpolated (8x) peak around the newest samples: tests. */
    static float truePeakOf (const float* history, const float* taps) noexcept;
    void process (float* const* ch, int numChannels, int numSamples) noexcept;
    /** Largest reduction of the last process() call (dB, >= 0). */
    float getReductionDb() const noexcept { return reductionDb; }

private:
    int lookahead = 72;
    float ceiling = 0.89f, releaseCoeff = 0.999f, env = 1.0f, reductionDb = 0.0f;
    // delay line of the audio, and the gains' minimum / average windows
    std::array<std::vector<float>, maxChannels> delay;
    std::array<std::array<float, tapsPerPhase>, maxChannels> recent {}; // detector history (newest first)
    std::array<float, oversampling * tapsPerPhase> taps {};
    int delayLength = 76;
    std::vector<float> held;
    struct Entry { float gain; long long at; };
    std::vector<Entry> queue; // sliding-window minimum: a monotonic deque on a ring
    int qHead = 0, qTail = 0, pos = 0, dpos = 0;
    long long index = 0;
    double boxSum = 0.0;
};
} // namespace sp
