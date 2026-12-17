#pragma once

#include "../dsp/SvfEq.h"

namespace sp
{
/** Tonal EQ, three low-Q filters whose gains the knob drives:
      - "body"     low shelf  150..300 Hz
      - "presence" bell       2..5 kHz (Q 0.7)
      - "air"      high shelf 10..16 kHz
    TONE tilts the three (dark <-> bright) on top of the knob's curve. Gains
    glide at the control rate; at 0 dB a filter is exactly the identity. */
class ToneEQ
{
public:
    static constexpr int maxChannels = 2;

    struct Targets
    {
        float bodyHz = 200.0f, presenceHz = 3200.0f, airHz = 12000.0f;
        float bodyDb = 0.0f, presenceDb = 0.0f, airDb = 0.0f;
    };

    void prepare (double sampleRate);
    void reset() noexcept;
    void setTargets (const Targets& t) noexcept;
    void process (float* const* ch, int numChannels, int numSamples) noexcept;

    const Targets& getCurrent() const noexcept { return now; }

private:
    double sr = 48000.0;
    Targets now;
    bool snap = true;
    SvfCoeffs body, presence, air;
    std::array<SvfState, maxChannels> sBody, sPresence, sAir;
};
} // namespace sp
