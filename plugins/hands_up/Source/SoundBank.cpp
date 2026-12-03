#include "SoundBank.h"
#include "SnareSynth.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace hu::sounds
{
namespace
{
    constexpr double twoPi = 6.283185307179586;

    const Info infos[count + 1] = {
        { "Classic Snare", snare }, { "Tight Snare", snare }, { "Fat Snare", snare },   { "Disco Snare", snare },
        { "Snappy Snare", snare },  { "Rim Snare", snare },   { "Lo-Fi Snare", snare }, { "Noise Snare", snare },
        { "Big Clap", clap },       { "Tight Clap", clap },   { "Room Clap", clap },    { "Finger Snap", clap },
        { "Group Clap", clap },     { "Low Clap", clap },     { "Hey", voice },         { "Ho", voice },
        { "Yeah", voice },          { "Woo", voice },         { "Hey Crowd", voice },   { "Uh", voice },
        { "Disco Tom Hi", tom },    { "Disco Tom Mid", tom }, { "Disco Tom Lo", tom },  { "Syn Tom Down", tom },
        { "Syn Tom Up", tom },      { "White Burst", noise }, { "Pink Burst", noise },  { "Noise Sweep", noise },
        { "Hat Burst", noise },     { "Shaker", noise },      { "User Sample", noise },
    };

    struct Rng
    {
        std::uint32_t s;
        double next() noexcept // -1..1
        {
            s ^= s << 13;
            s ^= s >> 17;
            s ^= s << 5;
            return (double) (s & 0xFFFFFF) / (double) 0xFFFFFF * 2.0 - 1.0;
        }
    };

    /** One-pole low / high pass. */
    struct OnePole
    {
        double a = 0.0, y = 0.0, x1 = 0.0;
        void lowpass (double hz, double sr) { a = std::exp (-twoPi * hz / sr); }
        double lp (double x) noexcept { return y = (1.0 - a) * x + a * y; }
        double hp (double x) noexcept
        {
            const double out = a * (y + x - x1);
            x1 = x;
            y = out;
            return out;
        }
    };

    /** RBJ band-pass (constant 0 dB peak), coefficients set per call. */
    struct BandPass
    {
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        double process (double x, double hz, double q, double sr) noexcept
        {
            const double w = twoPi * std::min (hz, 0.45 * sr) / sr, al = std::sin (w) / (2.0 * q), cw = std::cos (w);
            const double a0 = 1.0 + al;
            const double b0 = al / a0, b2 = -al / a0, a1 = -2.0 * cw / a0, a2 = (1.0 - al) / a0;
            const double y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            return y;
        }
    };

    void normalise (std::vector<float>& v, float peak = 0.89f)
    {
        float m = 0.0f;
        for (auto x : v)
            m = std::max (m, std::abs (x));
        if (m > 0.0f)
            for (auto& x : v)
                x *= peak / m;
        // last 10 ms faded (no click at the end)
        const size_t n = v.size(), f = std::min<size_t> (n, 480);
        for (size_t i = 0; i < f; ++i)
            v[n - 1 - i] *= (float) i / (float) f;
    }

    // --- drums: body partials with a pitch drop, filtered noise, click, bursts
    struct Drum
    {
        double f1 = 190, f2 = 330, mix2 = 0.6, bend = 0.5, bendTau = 0.012, bodyTau = 0.07, body = 0.55;
        double hpHz = 1200, lpHz = 8000, noiseTau = 0.11, noise = 1.6, click = 0.6;
        int bursts = 1;
        double burstGap = 0.0, burstTau = 0.004, burstJitter = 0.0;
        double drive = 1.4, length = 0.4;
        int crushBits = 0, crushHold = 1;
        std::uint32_t seed = 0x5A17C0DEu;
    };

    std::vector<float> drum (const Drum& d, double sr)
    {
        const int n = (int) std::lround (d.length * sr);
        std::vector<float> out ((size_t) n);
        Rng rng { d.seed };
        OnePole hp1, hp2, lp;
        hp1.lowpass (d.hpHz, sr);
        hp2.lowpass (d.hpHz, sr);
        lp.lowpass (d.lpHz, sr);
        // burst onsets (claps): spaced, a little irregular
        std::array<double, 12> onsets {};
        double t0 = 0.0;
        for (int b = 0; b < d.bursts && b < 12; ++b)
        {
            onsets[(size_t) b] = t0;
            t0 += d.burstGap * (1.0 + d.burstJitter * rng.next());
        }
        const double lastOnset = onsets[(size_t) std::min (d.bursts, 12) - 1];
        double ph1 = 0, ph2 = 0, held = 0;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double bend = 1.0 + d.bend * std::exp (-t / d.bendTau);
            ph1 += twoPi * d.f1 * bend / sr;
            ph2 += twoPi * d.f2 * bend / sr;
            const double body = std::sin (ph1) * std::exp (-t / d.bodyTau) + d.mix2 * std::sin (ph2) * std::exp (-t / (d.bodyTau * 0.65));
            const double white = rng.next();
            const double band = lp.lp (hp2.hp (hp1.hp (white)));
            double env;
            if (d.bursts > 1)
            {
                env = 0.0;
                for (int b = 0; b < d.bursts && b < 12; ++b)
                {
                    const double tb = t - onsets[(size_t) b];
                    if (tb >= 0.0)
                        env = std::max (env, std::exp (-tb / d.burstTau));
                }
                if (t >= lastOnset)
                    env = std::max (env, 0.55 * std::exp (-(t - lastOnset) / d.noiseTau));
            }
            else
                env = std::min (1.0, t / 0.001) * std::exp (-t / d.noiseTau);
            const double x = d.body * body + d.noise * band * env + d.click * white * std::exp (-t / 0.0008);
            double y = std::tanh (d.drive * x) / std::tanh (d.drive);
            if (d.crushBits > 0)
            {
                if (i % d.crushHold == 0)
                    held = std::round (y * (1 << d.crushBits)) / (1 << d.crushBits);
                y = held;
            }
            out[(size_t) i] = (float) y;
        }
        normalise (out);
        return out;
    }

    // --- toms: a sine with a pitch glide, a touch of noise
    std::vector<float> tomSound (double from, double to, double glideTau, double tau, double length, double sr, bool syn)
    {
        const int n = (int) std::lround (length * sr);
        std::vector<float> out ((size_t) n);
        Rng rng { 0x70A0u + (std::uint32_t) from };
        OnePole lp;
        lp.lowpass (syn ? 2500.0 : 5000.0, sr);
        double ph = 0;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double f = to + (from - to) * std::exp (-t / glideTau);
            ph += twoPi * f / sr;
            const double tone = syn ? std::sin (ph) + 0.25 * std::sin (2.0 * ph + 0.3) : std::sin (ph);
            const double env = std::min (1.0, t / 0.0015) * std::exp (-t / tau);
            const double x = 0.9 * tone * env + 0.12 * lp.lp (rng.next()) * std::exp (-t / 0.03);
            out[(size_t) i] = (float) std::tanh (1.3 * x);
        }
        normalise (out);
        return out;
    }

    // --- noise bursts
    std::vector<float> noiseBurst (double hpHz, double lpFrom, double lpTo, double attack, double tau, double length, int repeats, double sr,
                                   std::uint32_t seed)
    {
        const int n = (int) std::lround (length * sr);
        std::vector<float> out ((size_t) n);
        Rng rng { seed };
        OnePole hp, lp;
        hp.lowpass (hpHz, sr);
        double ylp = 0.0;
        const double period = length / std::max (1, repeats);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double lpHz = lpFrom * std::pow (lpTo / lpFrom, std::min (1.0, t / (length * 0.8)));
            const double a = std::exp (-twoPi * lpHz / sr);
            ylp = (1.0 - a) * hp.hp (rng.next()) + a * ylp;
            const double tr = std::fmod (t, period);
            const double env = std::min (1.0, tr / attack) * std::exp (-tr / tau) * (repeats > 1 && t >= period ? 0.7 : 1.0);
            out[(size_t) i] = (float) (ylp * env);
        }
        normalise (out);
        (void) lp;
        return out;
    }

    // --- shouted voices: a glottal saw through three formants, sung by a few people
    struct Formant
    {
        double t, f1, f2, f3, amp, pitch;
    };

    std::vector<float> shout (const std::vector<Formant>& path, double aspiration, int people, double sr, std::uint32_t seed)
    {
        const double length = path.back().t + 0.06;
        const int n = (int) std::lround (length * sr);
        std::vector<float> out ((size_t) n, 0.0f);
        Rng rng { seed };
        for (int p = 0; p < people; ++p)
        {
            // each person: own pitch, own vocal tract, a little late
            const double pitchK = people == 1 ? 1.0 : std::exp2 ((rng.next() * 2.5 + (p % 2 == 0 ? 0.0 : 7.0)) / 12.0);
            const double tractK = people == 1 ? 1.0 : 1.0 + 0.06 * rng.next() + (p % 2 == 0 ? 0.0 : 0.12);
            const int delay = people == 1 ? 0 : (int) std::lround ((0.004 + 0.022 * (0.5 + 0.5 * rng.next())) * sr);
            const double gain = people == 1 ? 1.0 : 1.0 / std::sqrt ((double) people);
            BandPass b1, b2, b3;
            OnePole asp;
            asp.lowpass (5000.0, sr);
            double ph = 0.0;
            size_t seg = 0;
            for (int i = 0; i + delay < n; ++i)
            {
                const double t = i / sr;
                while (seg + 1 < path.size() && t > path[seg + 1].t)
                    ++seg;
                Formant f = path[seg];
                if (seg + 1 < path.size())
                {
                    const auto& g = path[seg + 1];
                    const double u = std::clamp ((t - f.t) / std::max (1.0e-6, g.t - f.t), 0.0, 1.0);
                    const double s = u * u * (3.0 - 2.0 * u);
                    f = { t, f.f1 + (g.f1 - f.f1) * s, f.f2 + (g.f2 - f.f2) * s, f.f3 + (g.f3 - f.f3) * s, f.amp + (g.amp - f.amp) * u,
                          f.pitch + (g.pitch - f.pitch) * u };
                }
                else if (t > f.t)
                    f.amp *= std::max (0.0, 1.0 - (t - f.t) / 0.05);
                const double hz = f.pitch * pitchK * (1.0 + 0.008 * std::sin (twoPi * 5.5 * t + p));
                ph += hz / sr;
                ph -= std::floor (ph);
                const double saw = 2.0 * ph - 1.0;
                const double glott = saw * 0.7 + 0.3 * rng.next() * aspiration;
                const double breath = asp.lp (rng.next()) * aspiration;
                const double src = f.amp > 0.0 ? glott + breath : 0.0;
                const double y = 1.0 * b1.process (src, f.f1 * tractK, 5.0, sr) + 0.7 * b2.process (src, f.f2 * tractK, 8.0, sr)
                                 + 0.35 * b3.process (src, f.f3 * tractK, 10.0, sr);
                out[(size_t) (i + delay)] += (float) (y * f.amp * gain);
            }
        }
        for (auto& v : out)
            v = (float) std::tanh (2.0 * v);
        normalise (out);
        return out;
    }

    // the "h" at the start of a word: a breath through the next vowel
    std::vector<Formant> withH (double f1, double f2, double f3, double pitch, std::vector<Formant> rest)
    {
        std::vector<Formant> p { { 0.0, f1, f2, f3, 0.0, pitch }, { 0.035, f1, f2, f3, 0.35, pitch } };
        p.insert (p.end(), rest.begin(), rest.end());
        return p;
    }

    std::vector<float> voiceSound (int which, double sr)
    {
        switch (which)
        {
            case 0: // Hey
                return shout (withH (530, 1840, 2480, 200, { { 0.06, 560, 1850, 2500, 1.0, 215 }, { 0.22, 420, 2050, 2700, 0.9, 200 }, { 0.32, 300, 2250, 2900, 0.5, 180 } }),
                              0.35, 1, sr, 0x4E1u);
            case 1: // Ho
                return shout (withH (570, 840, 2410, 190, { { 0.06, 600, 900, 2450, 1.0, 205 }, { 0.24, 480, 820, 2350, 0.85, 190 }, { 0.32, 380, 780, 2300, 0.4, 175 } }),
                              0.35, 1, sr, 0x4F2u);
            case 2: // Yeah
                return shout ({ { 0.0, 280, 2250, 3000, 0.4, 210 }, { 0.05, 300, 2200, 2950, 0.9, 220 }, { 0.14, 540, 1840, 2480, 1.0, 225 },
                                { 0.26, 680, 1650, 2420, 1.0, 215 }, { 0.40, 720, 1250, 2440, 0.6, 190 } },
                              0.25, 1, sr, 0x7E4u);
            case 3: // Woo
                return shout ({ { 0.0, 300, 700, 2240, 0.3, 260 }, { 0.06, 320, 820, 2240, 1.0, 300 }, { 0.30, 340, 860, 2250, 1.0, 430 },
                                { 0.48, 360, 880, 2260, 0.5, 400 } },
                              0.3, 1, sr, 0x1A0u);
            case 4: // Hey Crowd
                return shout (withH (530, 1840, 2480, 200, { { 0.06, 560, 1850, 2500, 1.0, 215 }, { 0.22, 420, 2050, 2700, 0.9, 200 }, { 0.32, 300, 2250, 2900, 0.5, 180 } }),
                              0.4, 8, sr, 0xC20u);
            case 5: // Uh
            default:
                return shout ({ { 0.0, 600, 1150, 2390, 0.6, 150 }, { 0.03, 640, 1190, 2390, 1.0, 160 }, { 0.14, 620, 1170, 2380, 0.6, 140 } }, 0.3, 1,
                              sr, 0x0A5u);
        }
    }
} // namespace

const Info& info (int index) noexcept { return infos[std::clamp (index, 0, count)]; }

std::vector<float> render (int index, double sr)
{
    Drum d;
    switch (index)
    {
        case 0: return SnareSynth::render (sr); // the step-1 snare, kept as is
        case 1: d = { 205, 360, 0.5, 0.45, 0.010, 0.045, 0.5, 1600, 10000, 0.075, 1.5, 0.7 }; d.length = 0.3; return drum (d, sr);
        case 2: d = { 165, 290, 0.7, 0.6, 0.014, 0.095, 0.7, 900, 7000, 0.16, 1.5, 0.5 }; d.drive = 2.0; d.length = 0.5; return drum (d, sr);
        case 3: d = { 190, 330, 0.5, 0.4, 0.012, 0.07, 0.5, 1300, 11000, 0.22, 1.4, 0.5 }; d.length = 0.55; d.seed = 0xD15C0u; return drum (d, sr);
        case 4: d = { 225, 410, 0.4, 0.5, 0.008, 0.04, 0.4, 2500, 12000, 0.12, 2.0, 0.8 }; d.length = 0.35; return drum (d, sr);
        case 5: d = { 470, 1150, 0.6, 0.2, 0.004, 0.025, 0.9, 3000, 9000, 0.03, 0.4, 1.2 }; d.length = 0.2; d.drive = 2.2; return drum (d, sr);
        case 6: d = { 180, 320, 0.6, 0.5, 0.012, 0.07, 0.6, 900, 4500, 0.12, 1.4, 0.4 }; d.crushBits = 5; d.crushHold = 4; d.length = 0.35; return drum (d, sr);
        case 7: d = { 200, 340, 0.3, 0.3, 0.010, 0.03, 0.2, 1000, 8000, 0.18, 2.0, 0.6 }; d.length = 0.45; return drum (d, sr);
        // claps: bursts of band-passed noise
        case 8: d = { 0, 0, 0, 0, 0.01, 0.01, 0.0, 900, 2600, 0.18, 2.2, 0.0 }; d.bursts = 4; d.burstGap = 0.011; d.burstTau = 0.004; d.burstJitter = 0.15; d.length = 0.5; return drum (d, sr);
        case 9: d = { 0, 0, 0, 0, 0.01, 0.01, 0.0, 1100, 3200, 0.07, 2.2, 0.0 }; d.bursts = 3; d.burstGap = 0.008; d.burstTau = 0.003; d.length = 0.25; return drum (d, sr);
        case 10: d = { 0, 0, 0, 0, 0.01, 0.01, 0.0, 800, 3000, 0.35, 2.0, 0.0 }; d.bursts = 4; d.burstGap = 0.012; d.burstTau = 0.004; d.burstJitter = 0.2; d.length = 0.8; return drum (d, sr);
        case 11: d = { 1800, 2600, 0.4, 0.0, 0.01, 0.006, 0.3, 2000, 6000, 0.025, 1.6, 0.5 }; d.length = 0.15; return drum (d, sr);
        case 12: d = { 0, 0, 0, 0, 0.01, 0.01, 0.0, 850, 2800, 0.22, 2.2, 0.0 }; d.bursts = 7; d.burstGap = 0.007; d.burstTau = 0.004; d.burstJitter = 0.6; d.length = 0.55; d.seed = 0xC1A9u; return drum (d, sr);
        case 13: d = { 0, 0, 0, 0, 0.01, 0.01, 0.0, 500, 1600, 0.15, 2.2, 0.0 }; d.bursts = 4; d.burstGap = 0.012; d.burstTau = 0.005; d.length = 0.45; return drum (d, sr);
        case 14: case 15: case 16: case 17: case 18: case 19: return voiceSound (index - 14, sr);
        case 20: return tomSound (230, 170, 0.06, 0.20, 0.5, sr, false);
        case 21: return tomSound (160, 115, 0.07, 0.26, 0.6, sr, false);
        case 22: return tomSound (110, 78, 0.08, 0.34, 0.7, sr, false);
        case 23: return tomSound (330, 75, 0.12, 0.38, 0.8, sr, true);
        case 24: return tomSound (110, 280, 0.10, 0.30, 0.6, sr, true);
        case 25: return noiseBurst (300, 14000, 14000, 0.001, 0.12, 0.35, 1, sr, 0x11u);
        case 26: return noiseBurst (150, 3000, 3000, 0.001, 0.15, 0.4, 1, sr, 0x22u);
        case 27: return noiseBurst (400, 600, 9000, 0.05, 0.25, 0.4, 1, sr, 0x33u);
        case 28: return noiseBurst (7000, 16000, 16000, 0.0005, 0.03, 0.12, 1, sr, 0x44u);
        case 29:
        default: return noiseBurst (5000, 12000, 12000, 0.012, 0.035, 0.18, 2, sr, 0x55u);
    }
}

std::vector<float> renderImpact (int impact, double sr)
{
    switch (impact)
    {
        case impactCrash:
        {
            const int n = (int) std::lround (2.6 * sr);
            std::vector<float> out ((size_t) n);
            Rng rng { 0xC4A5u };
            std::array<double, 48> f {}, ph {}, a {};
            for (size_t k = 0; k < f.size(); ++k)
            {
                f[k] = 320.0 * std::pow (28.0, 0.5 + 0.5 * rng.next());
                ph[k] = 3.14159 * rng.next();
                a[k] = 0.5 + 0.5 * std::abs (rng.next());
            }
            OnePole hp;
            hp.lowpass (3000.0, sr);
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                double s = 0.0;
                for (size_t k = 0; k < f.size(); ++k)
                    s += a[k] * std::sin (twoPi * f[k] * t + ph[k] + 2.0 * std::sin (twoPi * f[k] * 1.41 * t));
                const double x = 0.05 * s * std::exp (-t / 0.9) + 0.6 * hp.hp (rng.next()) * std::exp (-t / 0.6);
                out[(size_t) i] = (float) (std::tanh (1.5 * x) * std::min (1.0, t / 0.0008));
            }
            normalise (out, 0.7f);
            return out;
        }
        case impactSubKick:
        {
            const int n = (int) std::lround (1.4 * sr);
            std::vector<float> out ((size_t) n);
            double ph = 0;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                ph += twoPi * (42.0 + 120.0 * std::exp (-t / 0.035)) / sr;
                const double x = std::sin (ph) * std::exp (-t / 0.55) * std::min (1.0, t / 0.001);
                out[(size_t) i] = (float) std::tanh (1.8 * x);
            }
            normalise (out, 0.85f);
            return out;
        }
        case impactReverse:
        {
            // a swell that rises and stops dead on the drop (its last sample)
            const int n = (int) std::lround (1.0 * sr);
            std::vector<float> out ((size_t) n);
            Rng rng { 0x5E11u };
            double y = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double u = (double) i / (n - 1);
                const double hz = 300.0 * std::pow (30.0, u);
                const double a = std::exp (-twoPi * hz / sr);
                y = (1.0 - a) * rng.next() + a * y;
                out[(size_t) i] = (float) (y * std::pow (u, 3.0) * (i > n - 48 ? (n - 1 - i) / 48.0 : 1.0));
            }
            float m = 0.0f;
            for (auto v : out)
                m = std::max (m, std::abs (v));
            for (auto& v : out)
                v *= 0.6f / std::max (1.0e-6f, m);
            return out;
        }
        case impactVocal:
        {
            // "hands up!" shouted by a small crowd: hae-n(dz) ... uh-p
            std::vector<Formant> p { { 0.0, 660, 1720, 2410, 0.0, 210 },   { 0.03, 660, 1720, 2410, 0.35, 210 }, { 0.06, 700, 1750, 2450, 1.0, 230 },
                                     { 0.20, 650, 1700, 2400, 1.0, 225 },  { 0.24, 280, 1500, 2500, 0.5, 215 },  { 0.30, 280, 1500, 2500, 0.0, 200 },
                                     { 0.36, 600, 1150, 2390, 0.0, 240 },  { 0.38, 640, 1190, 2390, 1.0, 250 },  { 0.56, 620, 1170, 2380, 0.9, 230 },
                                     { 0.60, 620, 1170, 2380, 0.0, 220 } };
            return shout (p, 0.4, 6, sr, 0x4A2Du);
        }
        default:
            return {};
    }
}
} // namespace hu::sounds
