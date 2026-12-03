#pragma once
// HANDS UP - the built-in snare (step 1): synthesised by the plug-in, no
// sample from anywhere. Two detuned body partials with a short pitch drop,
// band-limited noise for the wires, a click for the stick; a soft clip
// glues them. Rendered once per sample rate (prepare), played back by the
// roll's voices.

#include <cmath>
#include <cstdint>
#include <vector>

namespace hu
{
struct SnareSynth
{
    /** The one-shot at `sampleRate`, peak 0.89, ~0.4 s. Deterministic. */
    static std::vector<float> render (double sampleRate)
    {
        const int n = (int) std::lround (0.40 * sampleRate);
        std::vector<float> out ((size_t) n, 0.0f);
        const double twoPi = 6.283185307179586;
        double ph1 = 0.0, ph2 = 0.0;
        std::uint32_t rng = 0x5A17C0DEu;
        // noise filters: two one-pole high-passes (~1.2 kHz) and a one-pole low-pass (~8 kHz)
        const double hpA = std::exp (-twoPi * 1200.0 / sampleRate), lpA = std::exp (-twoPi * 8000.0 / sampleRate);
        double hp1x = 0.0, hp1y = 0.0, hp2x = 0.0, hp2y = 0.0, lp = 0.0;
        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sampleRate;
            // body: 185 Hz and 330 Hz, both a half higher at the attack, falling in ~12 ms
            const double bend = 1.0 + 0.5 * std::exp (-t / 0.012);
            ph1 += twoPi * 185.0 * bend / sampleRate;
            ph2 += twoPi * 330.0 * bend / sampleRate;
            const double body = std::sin (ph1) * std::exp (-t / 0.070) + 0.6 * std::sin (ph2) * std::exp (-t / 0.045);

            rng ^= rng << 13;
            rng ^= rng >> 17;
            rng ^= rng << 5;
            const double white = (double) (rng & 0xFFFFFF) / (double) 0xFFFFFF * 2.0 - 1.0;
            // two high-pass stages, then the low-pass
            const double y1 = hpA * (hp1y + white - hp1x);
            hp1x = white;
            hp1y = y1;
            const double y2 = hpA * (hp2y + y1 - hp2x);
            hp2x = y1;
            hp2y = y2;
            lp = (1.0 - lpA) * y2 + lpA * lp;
            const double attack = std::min (1.0, t / 0.001);
            const double wires = 1.6 * lp * attack * std::exp (-t / 0.110);
            const double click = 0.6 * white * std::exp (-t / 0.0008);

            const double x = 0.55 * body + wires + click;
            const double y = std::tanh (1.4 * x) / std::tanh (1.4);
            // last 20 ms faded out
            const double fade = std::min (1.0, (n - 1 - i) / (0.020 * sampleRate));
            out[(size_t) i] = (float) (y * fade);
            peak = std::max (peak, std::abs (out[(size_t) i]));
        }
        if (peak > 0.0f)
            for (auto& v : out)
                v *= 0.89f / peak;
        return out;
    }
};
} // namespace hu
