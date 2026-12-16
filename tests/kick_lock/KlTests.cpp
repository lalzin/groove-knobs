// Kick Lock tests: phase accuracy and convergence, glide, confidence, freeze,
// null, ducking, no sidechain, mono sum, crossover, latency, automation,
// block sizes, stability, state, CPU.

#include "KickLockProcessor.h"
#include "KickLockEditor.h"
#include "GkTestUtils.h"
#include "KickBass.h"
#include "KickSendProcessor.h"
#include <catch2/catch_approx.hpp>
#include <numeric>
#include <thread>

using namespace gktest;
using namespace kickbass;
using kl::KickLockDsp;
using kl::KickLockProcessor;
using kl::Status;

namespace
{
// the link's shared block: one of the tests' own (a Live running on this
// machine with Kick Lock Send must never be seen by the tests, nor disturbed)
const bool testLinkBlock = []
{
    kl::KickLink::blockName() = "gk_kl_test_" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30));
    return true;
}();

std::unique_ptr<KickLockProcessor> makeKl (double sr, float mix, bool lock, float depth = 1.0f, int block = 512)
{
    auto p = std::make_unique<KickLockProcessor>();
    p->setNonRealtime (true);
    setParam (p->getMixParameter(), mix);
    setParam (p->getLockParameter(), lock ? 1.0f : 0.0f);
    setParam (p->getDepthParameter(), depth);
    // the measured ducking assumes the exponential curve (the default is now the S-curve)
    setParam (p->getShapeParameter(), (float) KickLockDsp::exponential);
    // most tests feed the kick through the sidechain bus: TRIGGER Sidechain
    // (Auto follows Kick Lock Send, else the tempo; tested on their own)
    setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerSidechain);
    // the lock's accuracy against a fixed aim (0 deg at the kick); the aim at
    // the collision with the kick is tested on its own (KL 36)
    p->getDsp().setAimAtCollision (false);
    setParam (p->getPreciseParameter(), 0.0f); // (most tests: LIVE; PRECISE, the default, has its own)
    p->prepareToPlay (sr, block);
    return p;
}

/** Phase errors (degrees) of the output's fundamental at each kick heard after `from` seconds. */
std::vector<double> errorsAtKicks (const Buffer& out, int latency, double hz, double sr, const std::vector<double>& kicks, double from, double to = 1.0e9,
                                   double target = 0.0)
{
    std::vector<double> e;
    for (double k : kicks)
        if (k >= from && k < to)
        {
            const int at = (int) std::round (k * sr) + latency;
            if (at + (int) (2.0 * sr / hz) < out.getNumSamples())
                e.push_back (KickLockDsp::wrap180 (phaseAt (out.getReadPointer (0), out.getNumSamples(), at, hz, sr) - target));
        }
    return e;
}

double maxAbs (const std::vector<double>& v)
{
    double m = 0.0;
    for (auto x : v)
        m = juce::jmax (m, std::abs (x));
    return m;
}
} // namespace

//==============================================================================
TEST_CASE ("KL 1. Phase accuracy: every note 40-110 Hz, the kick -10..+10 ms off, error < 5 deg after convergence", "[kl][phase]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0;
    juce::String table;
    double worst = 0.0;
    for (double hz : { 40.0, 45.0, 49.0, 55.0, 61.7, 65.4, 73.4, 82.4, 98.0, 110.0 })
        for (double off : { -0.010, -0.004, 0.0, 0.003, 0.010 })
        {
            auto p = makeKl (sr, 1.0f, true, 0.0f); // depth 0: the phase is measured on the full bass
            const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr);
            const auto k = kicks (seconds, sr, bpm, 0.25 + off);
            const auto out = run (*p, b, &k, { 512 }, bpm);
            const auto e = errorsAtKicks (out, p->getLatencySamples(), hz, sr, kickTimes (seconds, bpm, 0.25 + off), 1.0, seconds - 0.2);
            const double m = maxAbs (e);
            worst = juce::jmax (worst, m);
            if (juce::exactlyEqual (off, 0.0))
                table << juce::String (hz, 1) << " Hz: " << juce::String (m, 2) << " deg; ";
            INFO (hz << " Hz, kick " << off * 1000.0 << " ms: worst error " << m << " deg over " << e.size() << " kicks");
            CHECK (e.size() >= 4);
            CHECK (m < 5.0);
        }
    WARN ("per note (kick on the grid): " << table << "worst of all: " << worst << " deg");
}

TEST_CASE ("KL 2. Convergence: after a note change, under 5 deg within 1 s", "[kl][phase]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 6.0;
    auto p = makeKl (sr, 1.0f, true, 0.0f);
    const auto b = bass ({ { 0.0, 3.0, 55.0 }, { 3.0, 3.0, 73.4 } }, seconds, sr);
    const auto k = kicks (seconds, sr, bpm, 0.1);
    const auto out = run (*p, b, &k, { 512 }, bpm);
    const auto times = kickTimes (seconds, bpm, 0.1);
    // every kick from 1 s after the change on
    const auto e = errorsAtKicks (out, p->getLatencySamples(), 73.4, sr, times, 3.0 + 1.0, seconds - 0.2);
    // and the first kick after the change (convergence time)
    double firstGood = -1.0;
    for (double t : times)
        if (t > 3.05 && t < seconds - 0.2)
        {
            const auto one = errorsAtKicks (out, p->getLatencySamples(), 73.4, sr, { t }, 0.0);
            if (! one.empty() && std::abs (one[0]) < 5.0)
            {
                firstGood = t - 3.0;
                break;
            }
        }
    INFO ("worst error from 1 s after the change: " << maxAbs (e) << " deg; first kick under 5 deg " << firstGood << " s after the change");
    CHECK (maxAbs (e) < 5.0);
    CHECK (firstGood >= 0.0);
    CHECK (firstGood < 1.0);
}

TEST_CASE ("KL 3. Glide 55 -> 110 Hz in 200 ms: no jump in the output", "[kl][phase]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    Buffer b (2, (int) (seconds * sr));
    double ph = 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr;
        const double f = t < 1.5 ? 55.0 : t < 1.7 ? 55.0 * std::pow (2.0, (t - 1.5) / 0.2) : 110.0;
        ph += f / sr;
        const float v = (float) (0.4 * std::sin (2.0 * juce::MathConstants<double>::pi * ph));
        b.setSample (0, i, v);
        b.setSample (1, i, v);
    }
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto p = makeKl (sr, 1.0f, true, 0.0f);
    const auto out = run (*p, b, &k, { 512 }, bpm);
    // largest sample-to-sample step: the input's (110 Hz, 0.4) is ~0.0058
    float step = 0.0f;
    int at = 0;
    for (int i = (int) (0.5 * sr); i + 1 < out.getNumSamples(); ++i)
        if (std::abs (out.getSample (0, i + 1) - out.getSample (0, i)) > step)
        {
            step = std::abs (out.getSample (0, i + 1) - out.getSample (0, i));
            at = i;
        }
    INFO ("largest step " << step << " at " << (at - p->getLatencySamples()) / sr << " s (input time)");
    CHECK (step < 0.012f);
}

TEST_CASE ("KL 4. Confidence: a noise or FM sub is never OK", "[kl][confidence]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0;
    for (int kind : { 0, 1 })
    {
        Buffer b (2, (int) (seconds * sr));
        if (kind == 0)
        {
            gk::testsignals::Rng rng (3);
            gk::TptSvf lp;
            const auto c = gk::TptSvf::Coeffs::make (90.0, sr, 0.7);
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float v = (float) (2.0 * lp.processLowpass (rng.bipolar(), c));
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
        }
        else
            b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr, true, 0.25); // deep FM
        const auto k = kicks (seconds, sr, bpm, 0.1);
        auto p = makeKl (sr, 1.0f, true, 0.0f);
        int ok = 0, unstable = 0, seenK = 0;
        juce::String dbg;
        run (*p, b, &k, { 512 }, bpm, [&] (int pos)
             {
                 auto& d = p->getDsp();
                 if (d.getTelemetry().kickEvents.load() != seenK)
                 {
                     seenK = d.getTelemetry().kickEvents.load();
                     dbg << " [age " << juce::String (d.lastNoteAgeMs, 0) << " conf " << juce::String (d.getTelemetry().phaseConfidence.load(), 2) << " coh "
                         << juce::String (d.lastCoherence, 2) << " ap " << juce::String (d.lastAperiodicity, 2) << " st " << d.getTelemetry().status.load() << "]";
                 }
                 if (pos < (int) (1.0 * sr))
                     return;
                 const auto st = (Status) p->getDsp().getTelemetry().status.load();
                 ok += st == Status::ok ? 1 : 0;
                 unstable += st == Status::unstable ? 1 : 0;
             });
        INFO ((kind == 0 ? "noise" : "FM") << ": OK " << ok << " blocks, unstable " << unstable << dbg);
        CHECK (ok == 0);
        CHECK (unstable > 0);
    }
}

TEST_CASE ("KL 5. Freeze: below 0.7 confidence the correction does not move (< 2 deg, 0.1 ms at 61.7 Hz)", "[kl][confidence]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 5.0;
    // a steady note (locked), then noise: the shift stays where it was
    auto steady = bass ({ { 0.0, 2.5, 61.7 } }, seconds, sr, true);
    gk::testsignals::Rng rng (8);
    gk::TptSvf lp;
    const auto c = gk::TptSvf::Coeffs::make (80.0, sr, 0.7);
    for (int i = (int) (2.5 * sr); i < steady.getNumSamples(); ++i)
    {
        const float v = (float) (2.0 * lp.processLowpass (rng.bipolar(), c));
        steady.setSample (0, i, v);
        steady.setSample (1, i, v);
    }
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto p = makeKl (sr, 1.0f, true, 0.0f);
    std::vector<double> shifts;
    run (*p, steady, &k, { 512 }, bpm, [&] (int pos)
         {
             if (pos > (int) (2.8 * sr))
                 shifts.push_back (p->getDsp().currentRotationDeg());
         });
    const auto [lo, hi] = std::minmax_element (shifts.begin(), shifts.end());
    INFO ("rotation during the noise: " << *lo << " .. " << *hi << " deg");
    CHECK (*hi - *lo < 2.0);
}

TEST_CASE ("KL 6. Null: MIX 0 is bit-exact with the input delayed by the latency, LOCK on or off", "[kl][null]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 2.0;
    for (bool lock : { false, true })
    {
        auto p = makeKl (sr, 0.0f, lock);
        const int L = p->getLatencySamples();
        const auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
        const auto k = kicks (seconds, sr, bpm);
        const auto out = run (*p, b, &k, { 512 }, bpm);
        bool exact = true;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < out.getNumSamples(); ++i)
                exact = exact && juce::exactlyEqual (out.getSample (c, i), i >= L ? b.getSample (c, i - L) : 0.0f);
        INFO ("lock " << lock);
        CHECK (exact);
    }
}

TEST_CASE ("KL 7. Ducking: the gain is lowest at the kick (+-1 ms) and comes back over the release", "[kl][duck]")
{
    // (the kicks every 2 beats, so a 1/4 release ends before the next one)
    const double sr = 48000.0, bpm = 124.0, seconds = 3.5;
    Buffer b (2, (int) (seconds * sr));
    for (int i = 0; i < b.getNumSamples(); ++i)
        for (int c = 0; c < 2; ++c)
            b.setSample (c, i, 0.25f); // DC: the gain itself (the sub filter passes DC, no shift with LOCK off)
    for (int rel : { 0, 2, 3 })
    {
        auto p = makeKl (sr, 1.0f, false, 1.0f);
        setParam (p->getReleaseParameter(), (float) rel);
        const auto k = kicks (seconds, sr, bpm / 2.0, 0.5);
        const auto out = run (*p, b, &k, { 512 }, bpm);
        const int L = p->getLatencySamples();
        const int kick = (int) std::round ((0.5 + 2.0 * 120.0 / bpm) * sr) + L; // the third kick
        int argMin = kick;
        for (int i = kick - (int) (0.01 * sr); i < kick + (int) (0.01 * sr); ++i)
            if (out.getSample (0, i) < out.getSample (0, argMin))
                argMin = i;
        const double releaseMs = KickLockDsp::releaseBeats (rel) * 60000.0 / bpm;
        const int back = kick + (int) std::round (releaseMs * 0.001 * sr);
        INFO ("release " << releaseMs << " ms: minimum at " << (argMin - kick) / sr * 1000.0 << " ms from the kick, gain " << out.getSample (0, argMin) / 0.25f
                         << ", back to " << out.getSample (0, back + 48) / 0.25f << " after the release");
        CHECK (std::abs (argMin - kick) <= (int) (0.001 * sr));
        CHECK (out.getSample (0, argMin) < 0.01f);
        CHECK (out.getSample (0, back + 48) == Catch::Approx (0.25f).margin (0.002f));
        CHECK (out.getSample (0, kick + (int) (0.5 * releaseMs * 0.001 * sr)) < 0.24f);
    }
}

TEST_CASE ("KL 8. No kick (TRIGGER Sidechain, or Auto with the host stopped): the output is the bass, status 'no kick'", "[kl][sidechain]")
{
    const double sr = 48000.0, seconds = 3.0;
    const auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    for (int pass = 0; pass < 2; ++pass)
    {
        auto p = makeKl (sr, 0.6f, false);
        const bool playing = pass == 0;
        if (playing)
        {
            setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerSidechain);
            p->prepareToPlay (sr, 512);
        }
        const int L = p->getLatencySamples();
        const auto out = run (*p, b, nullptr, { 512 }, 124.0, {}, playing);
        // (after the generic 3 ms fade-in of the engine's input at start-up)
        double err = 0.0;
        for (int i = L + (int) (0.05 * sr); i < out.getNumSamples(); ++i)
            err = juce::jmax (err, (double) std::abs (out.getSample (0, i) - b.getSample (0, i - L)));
        INFO ((playing ? "Sidechain, playing" : "Auto, stopped") << ": max difference " << err);
        CHECK (err < 1.0e-5);
        CHECK ((Status) p->getDsp().getTelemetry().status.load() == Status::noKick);
    }
    // a connected sidechain that stays silent (TRIGGER Sidechain): the same after 2 s
    Buffer silent (2, b.getNumSamples());
    silent.clear();
    auto q = makeKl (sr, 0.6f, true);
    setParam (q->getTriggerParameter(), (float) KickLockDsp::triggerSidechain);
    q->prepareToPlay (sr, 512);
    run (*q, b, &silent);
    CHECK ((Status) q->getDsp().getTelemetry().status.load() == Status::noKick);
}

TEST_CASE ("KL 9. Mono sum: with LOCK on, L + R loses less than 3 dB", "[kl][mono]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0;
    auto b = bass ({ { 0.0, 2.0, 55.0 }, { 2.0, 2.0, 82.4 } }, seconds, sr);
    // a little width in the mids (different harmonics on the right)
    for (int i = 0; i < b.getNumSamples(); ++i)
        b.setSample (1, i, b.getSample (1, i) + 0.05f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 330.0 * i / sr));
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto p = makeKl (sr, 1.0f, true, 0.6f);
    const auto out = run (*p, b, &k, { 512 }, bpm);
    double eL = 0.0, eR = 0.0, eM = 0.0;
    for (int i = (int) (0.5 * sr); i < out.getNumSamples(); ++i)
    {
        const double l = out.getSample (0, i), r = out.getSample (1, i), m = 0.5 * (l + r);
        eL += l * l;
        eR += r * r;
        eM += m * m;
    }
    const double loss = 10.0 * std::log10 (0.5 * (eL + eR) / eM);
    INFO ("mono sum loss " << loss << " dB; telemetry " << p->getDsp().getTelemetry().monoSumLossDb.load() << " dB");
    CHECK (loss < 3.0);
    CHECK (p->getDsp().getTelemetry().monoSumLossDb.load() < 3.0f);
}

TEST_CASE ("KL 10. Crossover: sub + mids rebuild the bass exactly (no shift, no ducking)", "[kl][crossover]")
{
    const double sr = 48000.0, seconds = 2.0;
    auto p = makeKl (sr, 1.0f, false, 0.0f);
    const int L = p->getLatencySamples();
    const auto b = bass ({ { 0.0, 1.0, 55.0 }, { 1.0, 1.0, 110.0 } }, seconds, sr);
    const auto k = kicks (seconds, sr, 124.0);
    const auto out = run (*p, b, &k);
    double err = 0.0, peak = 0.0;
    for (int i = L + (int) (0.05 * sr); i < out.getNumSamples(); ++i)
    {
        err = juce::jmax (err, (double) std::abs (out.getSample (0, i) - b.getSample (0, i - L)));
        peak = juce::jmax (peak, (double) std::abs (b.getSample (0, i - L)));
    }
    INFO ("max difference " << err << " (" << 20.0 * std::log10 (1.0 + err / peak) << " dB)");
    CHECK (20.0 * std::log10 (1.0 + err / peak) < 0.1);
}

TEST_CASE ("KL 11. Latency: reported = measured, constant whatever the settings", "[kl][latency]")
{
    for (double sr : sampleRates)
    {
        auto p = makeKl (sr, 1.0f, false, 0.0f);
        const int L = p->getLatencySamples();
        Buffer in (2, L + 4096);
        in.clear();
        in.setSample (0, 100, 0.5f);
        in.setSample (1, 100, 0.5f);
        const auto out = run (*p, in, nullptr);
        int first = -1;
        for (int i = 0; i < out.getNumSamples() && first < 0; ++i)
            if (std::abs (out.getSample (0, i)) > 0.25f)
                first = i;
        INFO ("sr " << sr << ": latency " << L << " samples (" << 1000.0 * L / sr << " ms), impulse at " << first);
        CHECK (first == 100 + L);
        setParam (p->getLockParameter(), 1.0f);
        setParam (p->getSubCutoffParameter(), 150.0f);
        setParam (p->getOffsetParameter(), 15.0f);
        run (*p, in, nullptr);
        CHECK (p->getLatencySamples() == L);
    }
}

TEST_CASE ("KL 12. Automation: MIX and LOCK swept, no click", "[kl][automation]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0;
    const auto b = bass ({ { 0.0, seconds, 61.7 } }, seconds, sr);
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto p = makeKl (sr, 0.0f, false, 0.5f);
    const auto out = run (*p, b, &k, { 64 }, bpm, [&] (int pos)
                          {
                              const double t = pos / sr;
                              setParam (p->getMixParameter(), (float) (0.5 + 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 1.3 * t)));
                              setParam (p->getLockParameter(), std::fmod (t, 1.0) < 0.5 ? 1.0f : 0.0f);
                          });
    // DECISIONS.md: "no click" = no sample step above twice the bass's own largest step (+ the kicks' ducking slope)
    float bassStep = 0.0f, step = 0.0f;
    for (int i = 1; i < b.getNumSamples(); ++i)
        bassStep = juce::jmax (bassStep, std::abs (b.getSample (0, i) - b.getSample (0, i - 1)));
    for (int i = (int) (0.3 * sr); i < out.getNumSamples(); ++i)
        step = juce::jmax (step, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));
    INFO ("largest step " << step << ", the bass's " << bassStep);
    CHECK (step < 2.0f * bassStep);
}

TEST_CASE ("KL 13. Block sizes: identical output for any partition", "[kl][blocks]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    const auto b = bass ({ { 0.0, 1.5, 55.0 }, { 1.5, 1.5, 73.4 } }, seconds, sr);
    const auto k = kicks (seconds, sr, bpm, 0.05);
    auto render = [&] (const std::vector<int>& sizes)
    {
        auto p = makeKl (sr, 0.7f, true, 0.8f, 4096);
        setParam (p->getWaveStartParameter(), 45.0f);
        return run (*p, b, &k, sizes, bpm);
    };
    const auto ref = render ({ 512 });
    juce::Random rng (4);
    std::vector<int> randomSizes;
    for (int i = 0; i < 2000; ++i)
        randomSizes.push_back (1 + rng.nextInt (1500));
    for (const auto& sizes : std::vector<std::vector<int>> { { 1 }, { 7 }, { 64 }, { 4096 }, randomSizes })
    {
        const auto out = render (sizes);
        double err = 0.0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < out.getNumSamples(); ++i)
                err = juce::jmax (err, (double) std::abs (out.getSample (c, i) - ref.getSample (c, i)));
        INFO ("block " << sizes.front() << (sizes.size() > 1 ? " (random)" : "") << ": max difference " << err);
        CHECK (err < 1.0e-6);
    }
}

TEST_CASE ("KL 14. Stability: no NaN / Inf, peak below 0 dBFS, every rate, mono or stereo sidechain", "[kl][stability]")
{
    for (double sr : sampleRates)
        for (int scCh : { 1, 2 })
        {
            const double seconds = 2.0;
            auto p = std::make_unique<KickLockProcessor>();
            auto layout = p->getBusesLayout();
            layout.inputBuses.getReference (1) = scCh == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
            REQUIRE (p->setBusesLayout (layout));
            p->setNonRealtime (true);
            setParam (p->getLockParameter(), 1.0f);
            setParam (p->getMixParameter(), 1.0f);
            p->prepareToPlay (sr, 512);
            const auto b = bass ({ { 0.0, 1.0, 41.2 }, { 1.0, 1.0, 110.0 } }, seconds, sr);
            auto k = kicks (seconds, sr, 128.0);
            k.setSize (scCh, k.getNumSamples(), true);
            const auto out = run (*p, b, &k, { 512 }, 128.0);
            bool finite = true;
            float peak = 0.0f;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < out.getNumSamples(); ++i)
                {
                    finite = finite && std::isfinite (out.getSample (c, i));
                    peak = juce::jmax (peak, std::abs (out.getSample (c, i)));
                }
            INFO ("sr " << sr << ", sidechain " << scCh << " ch: peak " << peak << ", kicks " << p->getDsp().getTelemetry().kickEvents.load());
            CHECK (finite);
            CHECK (peak < 1.0f);
            CHECK (p->getDsp().getTelemetry().kickEvents.load() > 2);
        }
}

TEST_CASE ("KL 15. State round trip, the defaults, the reset button", "[kl][state]")
{
    KickLockProcessor a;
    setParam (a.getMixParameter(), 0.3f);
    setParam (a.getLockParameter(), 1.0f);
    setParam (a.getTargetPhaseParameter(), 90.0f);
    setParam (a.getOffsetParameter(), -5.0f);
    setParam (a.getSubCutoffParameter(), 100.0f);
    setParam (a.getDepthParameter(), 0.4f);
    setParam (a.getWaveStartParameter(), 180.0f);
    setParam (a.getThresholdParameter(), -24.0f);
    setParam (a.getShapeParameter(), 3.0f);
    setParam (a.getReleaseParameter(), 4.0f);
    setParam (a.getLockModeParameter(), 1.0f);
    a.editorScale.store (1.5f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    KickLockProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    auto plain = [] (juce::RangedAudioParameter& p) { return p.convertFrom0to1 (p.getValue()); };
    CHECK (plain (b.getMixParameter()) == Catch::Approx (0.3f).margin (1.0e-4));
    CHECK (b.getLockParameter().get());
    CHECK (plain (b.getTargetPhaseParameter()) == Catch::Approx (90.0f).margin (0.01));
    CHECK (plain (b.getOffsetParameter()) == Catch::Approx (-5.0f).margin (0.01));
    CHECK (plain (b.getSubCutoffParameter()) == Catch::Approx (100.0f).margin (0.01));
    CHECK (plain (b.getDepthParameter()) == Catch::Approx (0.4f).margin (1.0e-4));
    CHECK (plain (b.getWaveStartParameter()) == Catch::Approx (180.0f).margin (0.01));
    CHECK (plain (b.getThresholdParameter()) == Catch::Approx (-24.0f).margin (0.01));
    CHECK (b.getShapeParameter().getIndex() == 3);
    CHECK (b.getReleaseParameter().getIndex() == 4);
    CHECK (b.getLockModeParameter().getIndex() == 1);
    CHECK (b.editorScale.load() == Catch::Approx (1.5f));
    // defaults: MIX 100 % first, the S-curve, LOCK off, release 1/8, 120 Hz, -18 dB
    KickLockProcessor c;
    CHECK (dynamic_cast<juce::RangedAudioParameter*> (c.getParameters()[0])->getParameterID() == "mix");
    CHECK (plain (c.getMixParameter()) == Catch::Approx (1.0f));
    CHECK (c.getShapeParameter().getIndex() == KickLockDsp::sCurve);
    CHECK_FALSE (c.getLockParameter().get());
    CHECK (c.getReleaseParameter().getCurrentChoiceName() == "1/8");
    CHECK (c.getLockModeParameter().getCurrentChoiceName() == "Hold");
    CHECK (plain (c.getSubCutoffParameter()) == Catch::Approx (120.0f));
    CHECK (plain (c.getThresholdParameter()) == Catch::Approx (-18.0f));
    // the reset button
    b.resetAllToDefaults();
    CHECK (plain (b.getMixParameter()) == Catch::Approx (1.0f).margin (1.0e-4)); // (100 % wet, S-curve: the defaults)
    CHECK_FALSE (b.getLockParameter().get());
    CHECK (b.getShapeParameter().getIndex() == KickLockDsp::sCurve);
    // the sidechain bus exists and is called so (hosts route a track to it)
    CHECK (c.getBusCount (true) == 2);
    CHECK (c.getBus (true, 1)->getName() == "Sidechain");
}

TEST_CASE ("KL 18. Level: whatever MIX and the shift, the fundamental keeps its level (< 0.5 dB)", "[kl][level]")
{
    // the dry sub crossfaded with the shifted one would comb (up to -14 dB
    // half a cycle apart): MIX scales the ducking, never the sub's phase
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0, hz = 55.0, T = 1.0 / hz;
    // magnitude at f0 over 2-period windows, averaged: insensitive to the
    // phase moving between kicks (the rotation glides back to 0)
    auto amplitude2 = [&] (const float* x, int from, int to)
    {
        double I = 0.0, Q = 0.0, wsum = 0.0;
        const int W = to - from;
        for (int k = 0; k < W; ++k)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * k / W);
            const double ph = 2.0 * juce::MathConstants<double>::pi * hz * k / sr;
            I += w * x[from + k] * std::cos (ph);
            Q += w * x[from + k] * std::sin (ph);
            wsum += w;
        }
        return 2.0 * std::hypot (I, Q) / wsum;
    };
    auto amplitude = [&] (const float* x, int from, int to)
    {
        const int W = (int) std::round (2.0 * sr / hz);
        double sum = 0.0;
        int n = 0;
        for (int at = from; at + W <= to; at += W / 2, ++n)
            sum += amplitude2 (x, at, at + W);
        return sum / juce::jmax (1, n);
    };
    const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr);
    double worst = 0.0;
    for (float mix : { 0.1f, 0.3f, 0.6f, 1.0f })
        for (double frac : { 0.0, 0.25, 0.5, 0.75 })
        {
            auto p = makeKl (sr, mix, true, 0.0f); // depth 0: the level of the bass itself
            const auto k = kicks (seconds, sr, bpm, 0.25 + frac * T);
            const auto out = run (*p, b, &k, { 512 }, bpm);
            const int L = p->getLatencySamples();
            // between two kicks (the phase moves at each kick: a window across one would blur it)
            const auto kt = kickTimes (seconds, bpm, 0.25 + frac * T);
            for (size_t n = 3; n + 1 < kt.size(); ++n)
            {
                const int from = (int) ((kt[n] + 0.02) * sr), to = (int) ((kt[n + 1] - 0.02) * sr);
                const double a = amplitude (out.getReadPointer (0), from + L, to + L);
                const double r = amplitude (b.getReadPointer (0), from, to);
                const double db = juce::Decibels::gainToDecibels (a / r);
                worst = juce::jmax (worst, std::abs (db));
                INFO ("MIX " << mix << ", kick " << frac << " cycle off, kick " << n << ": " << db << " dB");
                CHECK (std::abs (db) < 0.5);
            }
        }
    WARN ("worst level change of the fundamental: " << worst << " dB");
}

TEST_CASE ("KL 19. MODE is gone (Alan): an old session's Transition plays as Hold - the correction held to the next kick", "[kl][mode]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0, hz = 55.0;
    const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr);
    const double off = 0.25 + 0.4 / hz; // the kick 0.4 cycle off: a large correction
    const auto k = kicks (seconds, sr, bpm, off);
    auto p = makeKl (sr, 1.0f, true, 0.0f);
    setParam (p->getLockModeParameter(), 1.0f); // Transition, saved by an old session
    p->prepareToPlay (sr, 512);
    const auto out = run (*p, b, &k, { 512 }, bpm);
    const int L = p->getLatencySamples();
    const auto kt = kickTimes (seconds, bpm, off);
    double worst = 0.0;
    for (size_t n = 2; n + 1 < kt.size(); ++n)
    {
        // at the kick and just before the next one: locked (held)
        for (double t : { kt[n], kt[n + 1] - 0.05 })
        {
            const int at = (int) std::round (t * sr);
            const double expected = 360.0 * hz * (t - kt[n]);
            worst = juce::jmax (worst, std::abs (kl::KickLockDsp::wrap180 (phaseAt (out.getReadPointer (0), out.getNumSamples(), at + L, hz, sr) - expected)));
        }
    }
    INFO ("held: within " << worst << " deg from the kick to the next one");
    CHECK (worst < 5.0);
}

TEST_CASE ("KL 20. Custom curve (LFOTool style): the gain follows the points, saved with the session", "[kl][curve]")
{
    // the exponential preset is exactly the old curve: 1 - exp(-3x), normalised
    for (float x : { 0.0f, 0.1f, 0.37f, 0.8f, 1.0f })
        CHECK (KickLockDsp::evalCurve (KickLockDsp::presetCurve (KickLockDsp::exponential), x)
               == Catch::Approx ((1.0f - std::exp (-3.0f * x)) / (1.0f - std::exp (-3.0f))).margin (1.0e-5));

    // a step: 0 for the first half of the release, then 0.5, held after
    const double sr = 48000.0, bpm = 120.0, seconds = 2.0;
    auto p = makeKl (sr, 1.0f, false, 1.0f);
    setParam (p->getShapeParameter(), (float) KickLockDsp::custom);
    setParam (p->getReleaseParameter(), 3.0f); // 1/4 = 0.5 s at 120 BPM
    p->setCustomCurve ({ { 0.0f, 0.0f, 0.0f }, { 0.5f, 0.0f, 0.0f }, { 0.52f, 0.5f, 0.0f }, { 1.0f, 0.5f, 0.0f } });
    Buffer dc (2, (int) (seconds * sr));
    for (int c = 0; c < 2; ++c)
        juce::FloatVectorOperations::fill (dc.getWritePointer (c), 0.5f, dc.getNumSamples());
    Buffer k (2, dc.getNumSamples());
    k.clear();
    for (int i = (int) (0.5 * sr); i < (int) (0.52 * sr); ++i)
        for (int c = 0; c < 2; ++c)
            k.setSample (c, i, 0.8f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 60.0 * (i / sr)));
    const auto out = run (*p, dc, &k, { 512 }, bpm);
    const int L = p->getLatencySamples();
    auto gainAt = [&] (double t) { return out.getSample (0, (int) (t * sr) + L) / 0.5f; };
    INFO ("gain at +0.1 s " << gainAt (0.6) << ", +0.4 s " << gainAt (0.9) << ", +1 s " << gainAt (1.5));
    CHECK (gainAt (0.6) == Catch::Approx (0.0f).margin (0.02));  // first half of the release
    CHECK (gainAt (0.9) == Catch::Approx (0.5f).margin (0.02));  // second half
    CHECK (gainAt (1.5) == Catch::Approx (0.5f).margin (0.02));  // the last value held after the release

    // saved and restored with the session; the reset button brings the default (S-curve) back
    juce::MemoryBlock state;
    p->getStateInformation (state);
    KickLockProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    REQUIRE (b.getCustomCurve().size() == 4);
    CHECK (b.getCustomCurve()[2].x == Catch::Approx (0.52f).margin (1.0e-3));
    CHECK (b.getCustomCurve()[2].y == Catch::Approx (0.5f).margin (1.0e-3));
    CHECK (b.getShapeParameter().getIndex() == KickLockDsp::custom);
    b.resetAllToDefaults();
    CHECK (b.getCustomCurve().size() == KickLockDsp::presetCurve (KickLockDsp::sCurve).size()); // (the custom curve starts from the S-curve)
    CHECK (b.getShapeParameter().getIndex() == KickLockDsp::sCurve);
}

TEST_CASE ("KL 21. No kick, the host playing: ducking on the beats (TRIGGER Auto / Beat), no phase analysis; a kick takes over", "[kl][trigger]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0, hz = 55.0;
    const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr);
    const auto beats = kickTimes (seconds, bpm, 0.0);
    // the ducking's lowest point on each beat (beat 0, at the very start, is not a transition)
    auto lowestNear = [&] (const Buffer& out, int L, double t)
    {
        int at = 0;
        float lo = 1.0e9f;
        for (int i = (int) ((t - 0.02) * sr); i < (int) ((t + 0.03) * sr); ++i)
        {
            // the envelope: the bass is a 55 Hz wave, its own peaks over a cycle
            float pk = 0.0f;
            for (int j = 0; j < (int) (sr / hz); j += 8)
                pk = juce::jmax (pk, std::abs (out.getSample (0, i + L + j - (int) (sr / hz / 2))));
            if (pk < lo)
            {
                lo = pk;
                at = i;
            }
        }
        return at / sr;
    };
    for (int trig : { (int) KickLockDsp::triggerAuto, (int) KickLockDsp::triggerBeat })
    {
        auto p = makeKl (sr, 1.0f, true, 1.0f);
        setParam (p->getTriggerParameter(), (float) trig);
        p->prepareToPlay (sr, 512);
        const auto out = run (*p, b, nullptr, { 512 }, bpm);
        const int L = p->getLatencySamples();
        for (size_t n = 2; n + 1 < beats.size(); ++n)
        {
            const double at = lowestNear (out, L, beats[n]);
            INFO ("trigger " << trig << ", beat " << n << " at " << beats[n] << " s: ducking lowest at " << at << " s");
            CHECK (std::abs (at - beats[n]) < 0.012);
        }
        // and no phase analysis on them (Alan: no kick heard, nothing to put in
        // phase with): the bass left as it is (depth 0), the ducking alone
        auto q = makeKl (sr, 1.0f, true, 0.0f);
        setParam (q->getTriggerParameter(), (float) trig);
        q->prepareToPlay (sr, 512);
        const auto o2 = run (*q, b, nullptr, { 512 }, bpm);
        const int L2 = q->getLatencySamples();
        float worst = 0.0f;
        for (int i = (int) (0.5 * sr); i + L2 < o2.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (o2.getSample (0, i + L2) - b.getSample (0, i)));
        INFO ("the bass changed by " << worst << " on the beats");
        CHECK (worst < 1.0e-5f);
        CHECK ((Status) q->getDsp().getTelemetry().status.load() == Status::ducking);
        CHECK (q->getDsp().getTelemetry().analysisReason.load() == 2);
        CHECK (q->getDsp().getTelemetry().triggerSource.load() == 2);
    }
    // play from the top: the first beat (the downbeat, where play starts) triggers at once
    {
        auto p = makeKl (sr, 1.0f, true, 1.0f);
        setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerBeat);
        p->prepareToPlay (sr, 512);
        Buffer shortBass (2, (int) (0.2 * sr));
        shortBass.clear();
        run (*p, shortBass, nullptr, { 512 }, bpm);
        CHECK (p->getDsp().getTelemetry().kickEvents.load() == 1);
        CHECK (p->getDsp().getTelemetry().lastKickSample.load() == 0);
    }
    // a kick on the sidechain (off the beat by 0.1 s): Sidechain follows it;
    // Auto does not (the host's sidechain only when chosen): the beats lead
    for (int trig : { (int) KickLockDsp::triggerSidechain, (int) KickLockDsp::triggerAuto })
    {
        auto p = makeKl (sr, 1.0f, false, 1.0f);
        setParam (p->getTriggerParameter(), (float) trig);
        p->prepareToPlay (sr, 512);
        const auto k = kicks (seconds, sr, bpm, 0.1);
        const auto out = run (*p, b, &k, { 512 }, bpm);
        const int L = p->getLatencySamples();
        const double offset = trig == (int) KickLockDsp::triggerSidechain ? 0.1 : 0.0;
        for (double t : kickTimes (seconds, bpm, offset))
            if (t > 1.0 && t < seconds - 0.3)
            {
                INFO ("trigger " << trig << ", expected at " << t << " s");
                CHECK (std::abs (lowestNear (out, L, t) - t) < 0.012);
            }
        CHECK (p->getDsp().getTelemetry().triggerSource.load() == (trig == (int) KickLockDsp::triggerSidechain ? 1 : 2));
    }
}

TEST_CASE ("KL 22. Link: Kick Lock Send drives Kick Lock, on time or a buffer late; a removed kick triggers nothing", "[kl][link]")
{
    kl::KickLink::removeBlock(); // a fresh block
    const double sr = 48000.0, bpm = 124.0, seconds = 6.0, hz = 55.0;
    const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr);
    auto kickTrack = kicks (seconds, sr, bpm, 0.0);
    auto times = kickTimes (seconds, bpm, 0.0);
    // the end of bar 2: its last kick removed (a fill, a break)
    const double removed = times[7];
    kickTrack.clear ((int) std::round (removed * sr), (int) (0.3 * sr));
    times.erase (times.begin() + 7);
    for (int order : { 0, 1 }) // 0: the kick's track first, 512; 1: the bass first, 1024-sample buffers (its kicks a buffer late)
    {
        const int block = order == 0 ? 512 : 1024;
        kls::KickSendProcessor send;
        send.setNonRealtime (true);
        send.prepareToPlay (sr, block);
        auto p = makeKl (sr, 1.0f, true, 0.0f, block); // depth 0: the phase of the bass itself
        setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerLink);
        p->prepareToPlay (sr, block);
        REQUIRE (send.getLatencySamples() == p->getLatencySamples()); // the host treats both tracks alike
        INFO ("latency " << p->getLatencySamples() << " samples at " << block);
        gk::OfflinePlayHead ph;
        ph.bpm = bpm;
        ph.sampleRate = sr;
        ph.playing = true;
        send.setPlayHead (&ph);
        p->setPlayHead (&ph);
        Buffer kickIo (kickTrack), bassIo (b);
        juce::MidiBuffer midi;
        std::vector<std::int64_t> triggers;
        for (int pos = 0; pos < b.getNumSamples(); pos += block)
        {
            const int len = juce::jmin (block, b.getNumSamples() - pos);
            ph.samplePosition = pos;
            Buffer kv (kickIo.getArrayOfWritePointers(), 2, pos, len), bv (bassIo.getArrayOfWritePointers(), 2, pos, len);
            if (order == 0)
            {
                send.processBlock (kv, midi);
                p->processBlock (bv, midi);
            }
            else
            {
                p->processBlock (bv, midi);
                send.processBlock (kv, midi);
            }
            const auto last = p->getDsp().getTelemetry().lastKickSample.load();
            if (triggers.empty() || triggers.back() != last)
                triggers.push_back (last);
        }
        send.setPlayHead (nullptr);
        p->setPlayHead (nullptr);
        const auto e = errorsAtKicks (bassIo, p->getLatencySamples(), hz, sr, times, 0.7, seconds - 0.2);
        INFO ((order == 0 ? "on time" : "a buffer late") << ": phase at the kicks, worst " << maxAbs (e) << " deg over " << e.size() << " kicks");
        CHECK (! e.empty());
        CHECK (maxAbs (e) < 5.0);
        CHECK (p->getDsp().linkLateKicks() == 0);
        CHECK (p->getDsp().getTelemetry().triggerSource.load() == 3);
        CHECK (p->getDsp().linkName().isNotEmpty());
        // nothing where the kick was removed
        for (auto t : triggers)
        {
            INFO ("trigger at " << t / sr << " s, the removed kick was at " << removed << " s");
            CHECK (std::abs ((double) t / sr - removed) > 0.05);
        }
        // and every other kick placed within 2 ms
        for (double t : times)
            if (t > 0.3 && t < seconds - 0.3)
            {
                bool found = false;
                for (auto tr : triggers)
                    found = found || std::abs ((double) tr / sr - t) < 0.002;
                INFO ("kick at " << t << " s");
                CHECK (found);
            }
    }
    // Auto with Kick Lock Send connected but no kick (an intro, a break): no
    // ducking on the beats (that looked like "the link drops")
    {
        kls::KickSendProcessor send;
        send.setNonRealtime (true);
        send.prepareToPlay (sr, 512);
        auto p = makeKl (sr, 1.0f, true, 1.0f);
        setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerAuto);
        p->prepareToPlay (sr, 512);
        gk::OfflinePlayHead ph;
        ph.bpm = bpm;
        ph.sampleRate = sr;
        ph.playing = true;
        send.setPlayHead (&ph);
        p->setPlayHead (&ph);
        Buffer silent (2, (int) (3.0 * sr)), bassIo (2, silent.getNumSamples());
        silent.clear();
        for (int c = 0; c < 2; ++c)
            bassIo.copyFrom (c, 0, b, c, 0, bassIo.getNumSamples());
        juce::MidiBuffer midi;
        for (int pos = 0; pos < silent.getNumSamples(); pos += 512)
        {
            ph.samplePosition = pos;
            Buffer kv (silent.getArrayOfWritePointers(), 2, pos, 512), bv (bassIo.getArrayOfWritePointers(), 2, pos, 512);
            send.processBlock (kv, midi);
            p->processBlock (bv, midi);
        }
        send.setPlayHead (nullptr);
        p->setPlayHead (nullptr);
        CHECK (p->getDsp().getTelemetry().linkSlot.load() >= 0);
        CHECK (p->getDsp().getTelemetry().kickEvents.load() == 0);
    }
    kl::KickLink::removeBlock();
}

TEST_CASE ("KL 24. A bass note starting on each kick: in place, not 'unstable'", "[kl][status]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    const auto beat = 60.0 / bpm;
    std::vector<kickbass::Note> notes;
    for (double t = 0.1; t < seconds; t += beat)
        notes.push_back ({ t, beat * 0.8, 55.0 }); // retriggered with every kick
    const auto b = bass (notes, seconds, sr);
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto p = makeKl (sr, 1.0f, true);
    int blocks = 0, unstable = 0;
    run (*p, b, &k, { 512 }, bpm, [&] (int pos)
         {
             if (pos > (int) (0.8 * sr))
             {
                 ++blocks;
                 unstable += (Status) p->getDsp().getTelemetry().status.load() == Status::unstable ? 1 : 0;
             }
         });
    INFO ("unstable in " << unstable << " of " << blocks << " blocks");
    CHECK (unstable == 0);
}

TEST_CASE ("KL 25. The ducking never moves the phase: LOCK with any curve = LOCK without ducking", "[kl][curve][phase]")
{
    // the lock rotates the fundamental at the kick; the curve only multiplies
    // the bass by a gain: once the bass is back, the sub's phase must be the
    // same whatever the curve (presets, a hand-drawn one, either MODE)
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0, hz = 55.0;
    const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr);
    const auto k = kicks (seconds, sr, bpm, 0.25 + 0.4 / hz); // 0.4 cycle off: a big correction
    const auto kt = kickTimes (seconds, bpm, 0.25 + 0.4 / hz);
    for (int mode : { 0, 1 })
    {
        auto runWith = [&] (float depth, int shape, bool custom)
        {
            auto p = makeKl (sr, 1.0f, true, depth);
            setParam (p->getLockModeParameter(), (float) mode);
            setParam (p->getReleaseParameter(), 0.0f); // 1/16: the bass is back well before the next kick
            if (custom)
            {
                p->setCustomCurve ({ { 0.0f, 0.0f, 0.0f }, { 0.4f, 0.05f, -4.0f }, { 0.8f, 0.9f, 3.0f }, { 1.0f, 1.0f, 0.0f } });
                setParam (p->getShapeParameter(), (float) KickLockDsp::custom);
            }
            else
                setParam (p->getShapeParameter(), (float) shape);
            p->prepareToPlay (sr, 512);
            auto out = run (*p, b, &k, { 512 }, bpm);
            return std::make_pair (std::move (out), p->getLatencySamples());
        };
        const auto [ref, L] = runWith (0.0f, 0, false); // the lock alone
        for (int variant = 0; variant < 5; ++variant)
        {
            const auto [out, L2] = runWith (1.0f, juce::jmin (variant, 3), variant == 4);
            double worst = 0.0;
            for (size_t n = 2; n + 1 < kt.size(); ++n)
            {
                // just after the release (1/16 = 121 ms), before the next kick
                const int at = (int) std::round ((kt[n] + 0.14) * sr) + L;
                const double a = phaseAt (ref.getReadPointer (0), ref.getNumSamples(), at, hz, sr);
                const double c = phaseAt (out.getReadPointer (0), out.getNumSamples(), at, hz, sr);
                worst = juce::jmax (worst, std::abs (KickLockDsp::wrap180 (c - a)));
            }
            INFO ("MODE " << mode << ", curve " << (variant == 4 ? "custom" : juce::String (variant)) << ": phase difference with / without ducking " << worst << " deg");
            CHECK (worst < 1.0);
        }
    }
}

TEST_CASE ("KL 26. A bass note starting between two kicks starts untouched (no rotated attack: no click)", "[kl][notes]")
{
    // a raw saw bass (all the highs), notes starting 90 ms after each kick,
    // held over the next one; LOCK on, MODE Hold: the rotation of the last
    // kick must be back to 0 when a note starts (Alan: a click in the highs)
    const double sr = 48000.0, bpm = 145.0, seconds = 4.0, beat = 60.0 / bpm;
    Buffer b (2, (int) (seconds * sr));
    b.clear();
    std::vector<double> starts;
    for (double t0 = 0.09 + 0.1; t0 < seconds - beat; t0 += beat)
    {
        starts.push_back (t0);
        const double hz = 55.0 * (starts.size() % 2 == 0 ? 1.0 : 1.189);
        double ph = 0.0;
        for (int i = (int) (t0 * sr); i < (int) ((t0 + beat * 0.8) * sr); ++i)
        {
            ph += hz / sr;
            const float v = (float) (0.4 * (2.0 * (ph - std::floor (ph)) - 1.0));
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
    }
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto p = makeKl (sr, 1.0f, true, 0.0f); // depth 0: only the lock touches the bass
    const auto out = run (*p, b, &k, { 512 }, bpm);
    const int L = p->getLatencySamples();
    double worst = 0.0;
    for (size_t n = 2; n < starts.size(); ++n)
    {
        const int s0 = (int) std::round (starts[n] * sr);
        for (int i = s0 - (int) (0.002 * sr); i < s0 + (int) (0.002 * sr); ++i)
            worst = juce::jmax (worst, (double) std::abs (out.getSample (0, i + L) - b.getSample (0, i)));
    }
    INFO ("largest difference from the bass around the note starts: " << worst << "; starts seen " << p->getDsp().noteStartsSeen()
          << ", rotation now " << p->getDsp().currentRotationDeg());
    CHECK (worst < 1.0e-3);
    CHECK (p->getDsp().noteStartsSeen() >= (int) starts.size() - 1);
}

TEST_CASE ("KL 27. LINK channels: each Kick Lock follows its own Send; two Sends on one channel are a conflict", "[kl][link]")
{
    kl::KickLink::removeBlock();
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    const auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    // two kick tracks: on the beats, and off them by 1/8
    const auto kickA = kicks (seconds, sr, bpm, 0.0), kickB = kicks (seconds, sr, bpm, 30.0 / bpm);
    kls::KickSendProcessor sendA, sendB;
    for (auto* sp : { &sendA, &sendB })
    {
        sp->setNonRealtime (true);
        sp->prepareToPlay (sr, 512);
    }
    setParam (sendA.getLinkChannelParameter(), 1.0f); // LINK 1
    setParam (sendB.getLinkChannelParameter(), 2.0f); // LINK 2
    auto lockA = makeKl (sr, 1.0f, true), lockB = makeKl (sr, 1.0f, true);
    setParam (lockA->getLinkChannelParameter(), 1.0f);
    setParam (lockB->getLinkChannelParameter(), 2.0f);
    for (auto* lp : { lockA.get(), lockB.get() })
    {
        setParam (lp->getTriggerParameter(), (float) KickLockDsp::triggerLink);
        lp->prepareToPlay (sr, 512);
    }
    gk::OfflinePlayHead ph;
    ph.bpm = bpm;
    ph.sampleRate = sr;
    ph.playing = true;
    for (juce::AudioProcessor* ap : { (juce::AudioProcessor*) &sendA, (juce::AudioProcessor*) &sendB, (juce::AudioProcessor*) lockA.get(), (juce::AudioProcessor*) lockB.get() })
        ap->setPlayHead (&ph);
    Buffer ka (kickA), kb (kickB), ba (b), bb (b);
    juce::MidiBuffer midi;
    std::vector<std::int64_t> trigA, trigB;
    for (int pos = 0; pos < b.getNumSamples(); pos += 512)
    {
        ph.samplePosition = pos;
        Buffer v1 (ka.getArrayOfWritePointers(), 2, pos, 512), v2 (kb.getArrayOfWritePointers(), 2, pos, 512), v3 (ba.getArrayOfWritePointers(), 2, pos, 512),
            v4 (bb.getArrayOfWritePointers(), 2, pos, 512);
        sendA.processBlock (v1, midi);
        sendB.processBlock (v2, midi);
        lockA->processBlock (v3, midi);
        lockB->processBlock (v4, midi);
        for (auto [lp, tr] : { std::pair { lockA.get(), &trigA }, std::pair { lockB.get(), &trigB } })
        {
            const auto last = lp->getDsp().getTelemetry().lastKickSample.load();
            if (last >= 0 && (tr->empty() || tr->back() != last))
                tr->push_back (last);
        }
    }
    auto onGrid = [&] (const std::vector<std::int64_t>& tr, double offset)
    {
        int ok = 0;
        for (auto t : tr)
            for (double k : kickTimes (seconds, bpm, offset))
                ok += std::abs ((double) t / sr - k) < 0.002 ? 1 : 0;
        return ok;
    };
    INFO ("Kick Lock 1: " << trigA.size() << " kicks, Kick Lock 2: " << trigB.size());
    CHECK (trigA.size() >= 5);
    CHECK (trigB.size() >= 5);
    CHECK (onGrid (trigA, 0.0) == (int) trigA.size());          // only Send 1's kicks
    CHECK (onGrid (trigB, 30.0 / bpm) == (int) trigB.size());  // only Send 2's
    CHECK (lockA->getDsp().linkSendersOnChannel() == 1);
    // Send 2 moved to LINK 1 as well: a conflict, seen on both sides
    setParam (sendB.getLinkChannelParameter(), 1.0f);
    for (int pos = b.getNumSamples(); pos < b.getNumSamples() + 48000; pos += 512)
    {
        ph.samplePosition = pos;
        Buffer silent (2, 512);
        silent.clear();
        Buffer s2 (2, 512), s3 (2, 512);
        s2.clear();
        s3.clear();
        sendA.processBlock (silent, midi);
        sendB.processBlock (s2, midi);
        lockA->processBlock (s3, midi);
        juce::Thread::sleep (1);
    }
    CHECK (lockA->getDsp().linkSendersOnChannel() == 2);
    CHECK (sendA.getDsp().getSender().getSharedWith() == 1);
    for (juce::AudioProcessor* ap : { (juce::AudioProcessor*) &sendA, (juce::AudioProcessor*) &sendB, (juce::AudioProcessor*) lockA.get(), (juce::AudioProcessor*) lockB.get() })
        ap->setPlayHead (nullptr);
    kl::KickLink::removeBlock();
}

TEST_CASE ("KL 28. A host's reset at play: the kick on the very first sample is ducked (no warm-up)", "[kl][start]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 1.0;
    const auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    const auto k = kicks (seconds, sr, bpm, 0.0); // a kick at sample 0
    auto p = makeKl (sr, 1.0f, false, 1.0f);
    p->reset(); // what some hosts do at play
    const auto out = run (*p, b, &k, { 512 }, bpm);
    const int L = p->getLatencySamples();
    // at the kick the bass is ducked to (almost) nothing, like on every other kick
    float atFirst = 0.0f;
    for (int i = L; i < L + (int) (0.003 * sr); ++i)
        atFirst = juce::jmax (atFirst, std::abs (out.getSample (0, i)));
    INFO ("bass level at the first kick: " << atFirst);
    CHECK (atFirst < 0.05f);
}

TEST_CASE ("KL 29. Kick Lock Send's shaper: untouched at rest, PUNCH and SUSTAIN shape the kick", "[kl][send]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 2.0;
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto render = [&] (float punch, float sustain)
    {
        kls::KickSendProcessor send;
        send.setNonRealtime (true);
        setParam (send.getPunchParameter(), 0.5f + 0.5f * punch); // the knob: 0 .. 1, its centre at rest
        setParam (send.getSustainParameter(), sustain);
        send.prepareToPlay (sr, 512);
        auto out = run (send, k, nullptr, { 512 }, bpm);
        return std::make_pair (std::move (out), send.getLatencySamples());
    };
    // at rest: the kick, delayed, bit for bit
    {
        const auto [out, L] = render (0.0f, 0.0f);
        bool exact = true;
        int first = -1;
        for (int i = L + (int) (0.01 * sr); i < out.getNumSamples(); ++i)
            if (! juce::exactlyEqual (out.getSample (0, i), k.getSample (0, i - L)))
            {
                if (first < 0)
                    first = i;
                exact = false;
            }
        INFO ("first difference at " << first << ": " << (first >= 0 ? out.getSample (0, first) : 0.0f) << " vs " << (first >= 0 ? k.getSample (0, first - L) : 0.0f));
        CHECK (exact);
    }
    // the attack (first 8 ms of each kick) and the tail (120..250 ms) against the original
    auto energy = [&] (const Buffer& x, int L, double from, double to)
    {
        double e = 0.0;
        for (double t : kickTimes (seconds, bpm, 0.1))
            if (t + to < seconds)
                for (int i = (int) ((t + from) * sr); i < (int) ((t + to) * sr); ++i)
                    e += (double) x.getSample (0, i + L) * x.getSample (0, i + L);
        return e;
    };
    const auto attackRef = energy (k, 0, 0.0, 0.008), tailRef = energy (k, 0, 0.12, 0.25);
    auto db = [] (double a, double b) { return 10.0 * std::log10 (a / b); };
    {
        const auto [up, L] = render (1.0f, 0.0f);
        const auto [down, L2] = render (-1.0f, 0.0f);
        INFO ("PUNCH +1: attack " << db (energy (up, L, 0.0, 0.008), attackRef) << " dB; -1: " << db (energy (down, L2, 0.0, 0.008), attackRef) << " dB");
        CHECK (db (energy (up, L, 0.0, 0.008), attackRef) > 3.0);
        CHECK (db (energy (down, L2, 0.0, 0.008), attackRef) < -3.0);
    }
    {
        const auto [longer, L] = render (0.0f, 1.0f);
        const auto [shorter, L2] = render (0.0f, -1.0f);
        INFO ("SUSTAIN +1: tail " << db (energy (longer, L, 0.12, 0.25), tailRef) << " dB; -1: " << db (energy (shorter, L2, 0.12, 0.25), tailRef) << " dB");
        CHECK (db (energy (longer, L, 0.12, 0.25), tailRef) > 3.0);
        CHECK (db (energy (shorter, L2, 0.12, 0.25), tailRef) < -3.0);
    }
}

TEST_CASE ("KL 30. Link in Auto over 10 s: kicks to the end, Send's kick in Kick Lock's scope", "[kl][link]")
{
    kl::KickLink::removeBlock();
    const double sr = 48000.0, bpm = 124.0, seconds = 10.0;
    const auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    const auto kickTrack = kicks (seconds, sr, bpm, 0.0);
    kls::KickSendProcessor send;
    send.setNonRealtime (true);
    send.prepareToPlay (sr, 512);
    auto p = makeKl (sr, 1.0f, true, 1.0f);
    setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerAuto);
    p->prepareToPlay (sr, 512);
    gk::OfflinePlayHead ph;
    ph.bpm = bpm;
    ph.sampleRate = sr;
    ph.playing = true;
    send.setPlayHead (&ph);
    p->setPlayHead (&ph);
    Buffer kickIo (kickTrack), bassIo (b);
    juce::MidiBuffer midi;
    float scopeKickPeak = 0.0f;
    for (int pos = 0; pos + 512 <= b.getNumSamples(); pos += 512)
    {
        ph.samplePosition = pos;
        Buffer kv (kickIo.getArrayOfWritePointers(), 2, pos, 512), bv (bassIo.getArrayOfWritePointers(), 2, pos, 512);
        send.processBlock (kv, midi);
        p->processBlock (bv, midi);
    }
    auto& tel = p->getDsp().getTelemetry();
    for (int i = 0; i < tel.scopeSize; ++i)
        scopeKickPeak = juce::jmax (scopeKickPeak, std::abs (tel.scopeKick[(size_t) i].load()));
    send.setPlayHead (nullptr);
    p->setPlayHead (nullptr);
    const int expected = (int) kickTimes (seconds - 0.05, bpm, 0.0).size();
    INFO ("kicks followed " << tel.kickEvents.load() << " of " << expected << ", received " << tel.linkKicks.load() << ", status " << tel.status.load()
          << ", last at " << tel.lastKickSample.load() / sr << " s; the kick in the scope peaks at " << scopeKickPeak);
    CHECK (tel.kickEvents.load() >= expected - 1);
    CHECK (tel.lastKickSample.load() / sr > seconds - 0.6);
    CHECK (tel.triggerSource.load() == 3);
    CHECK ((Status) tel.status.load() != Status::noKick);
    CHECK (scopeKickPeak > 0.3f); // Send's kick (0.8 peak), not a flat line
    kl::KickLink::removeBlock();
}

TEST_CASE ("KL 31. A low bass (44 Hz, many harmonics) held over the kicks locks; one cut before each kick is never 'unstable'", "[kl][status]")
{
    const double sr = 48000.0, bpm = 145.0, seconds = 4.0, beat = 60.0 / bpm, hz = 44.0;
    auto saw = [&] (std::vector<std::pair<double, double>> notes)
    {
        Buffer b (2, (int) (seconds * sr));
        b.clear();
        for (auto [t0, len] : notes)
        {
            double ph = 0.0;
            for (int i = (int) (t0 * sr); i < juce::jmin (b.getNumSamples(), (int) ((t0 + len) * sr)); ++i)
            {
                const double t = i / sr - t0;
                ph += hz * (1.0 + 0.003 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.0 * t)) / sr; // a little drift
                const double env = juce::jmin (1.0, t / 0.004) * juce::jmin (1.0, (t0 + len - i / sr) / 0.01);
                const float v = (float) (0.35 * env * (2.0 * (ph - std::floor (ph)) - 1.0));
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
        }
        return b;
    };
    const auto k = kicks (seconds, sr, bpm, 0.1);
    const auto kt = kickTimes (seconds, bpm, 0.1);
    // held: one long note over every kick
    {
        const auto b = saw ({ { 0.0, seconds } });
        auto p = makeKl (sr, 1.0f, true, 0.0f);
        int blocks = 0, unstable = 0;
        const auto out = run (*p, b, &k, { 512 }, bpm, [&] (int pos)
        {
            if (pos > (int) (1.0 * sr))
            {
                ++blocks;
                unstable += (Status) p->getDsp().getTelemetry().status.load() == Status::unstable ? 1 : 0;
            }
        });
        const auto e = errorsAtKicks (out, p->getLatencySamples(), hz, sr, kt, 1.0, seconds - 0.3);
        INFO ("held: unstable in " << unstable << " of " << blocks << " blocks; phase worst " << maxAbs (e) << " deg");
        CHECK (unstable == 0);
        CHECK (maxAbs (e) < 5.0);
    }
    // short notes: each ends 50 ms before a kick and starts 80 ms after it
    {
        std::vector<std::pair<double, double>> notes;
        for (double t : kt)
            notes.push_back ({ t + 0.08, beat - 0.13 });
        const auto b = saw (notes);
        auto p = makeKl (sr, 1.0f, true, 0.0f);
        int blocks = 0, unstable = 0;
        run (*p, b, &k, { 512 }, bpm, [&] (int pos)
        {
            if (pos > (int) (1.0 * sr))
            {
                ++blocks;
                unstable += (Status) p->getDsp().getTelemetry().status.load() == Status::unstable ? 1 : 0;
            }
        });
        INFO ("short notes: unstable in " << unstable << " of " << blocks << " blocks");
        CHECK (unstable == 0);
    }
}

TEST_CASE ("KL 32. The same note every time: locked every time, wherever it starts against the kick", "[kl][phase]")
{
    // a synth restarting its wave on every note, the same note before each
    // kick; the note starts 120 ms .. 10 ms before the kick, on it, or 10 ms
    // after (Alan: "parfois parfait, parfois non" — only notes started 150 ms
    // before were locked: the phase was read on the 8 cycles before the kick)
    const double sr = 48000.0, bpm = 124.0, beat = 60.0 / bpm, hz = 55.0, seconds = 8.0;
    for (double lead : { 0.12, 0.06, 0.03, 0.01, 0.0, -0.01 })
    {
        Buffer b (2, (int) (seconds * sr));
        b.clear();
        std::vector<double> kt;
        for (double t = 0.5; t < seconds - 1.0; t += 2.0 * beat)
        {
            kt.push_back (t);
            const double t0 = t - lead;
            for (int i = (int) (t0 * sr); i < (int) ((t0 + 1.5 * beat) * sr); ++i)
            {
                const double tt = i / sr - t0, ph = hz * tt;
                const double env = juce::jmin (1.0, tt / 0.003) * juce::jmin (1.0, (t0 + 1.5 * beat - i / sr) / 0.01);
                const double y = 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * ph) + 0.2 * std::sin (2.0 * juce::MathConstants<double>::pi * 2.0 * ph);
                b.setSample (0, i, (float) (env * y));
                b.setSample (1, i, (float) (env * y));
            }
        }
        Buffer k (2, b.getNumSamples());
        k.clear();
        for (double t : kt)
            for (int i = (int) (t * sr); i < juce::jmin (k.getNumSamples(), (int) ((t + 0.25) * sr)); ++i)
            {
                const double tt = i / sr - t;
                const float v = (float) (0.8 * std::exp (-tt / 0.18) * std::sin (2.0 * juce::MathConstants<double>::pi * (50.0 * tt + 3.0 * (1.0 - std::exp (-tt / 0.03)))));
                k.setSample (0, i, v);
                k.setSample (1, i, v);
            }
        auto p = makeKl (sr, 1.0f, true, 0.0f);
        const auto out = run (*p, b, &k, { 512 }, bpm);
        auto e = errorsAtKicks (out, p->getLatencySamples(), hz, sr, kt, 0.0, seconds);
        e.erase (e.begin()); // the very first note: too little of it to measure
        const auto [lo, hi] = std::minmax_element (e.begin(), e.end());
        INFO ("note " << lead * 1000.0 << " ms before the kick: phase from " << *lo << " to " << *hi << " deg");
        // locked; a note starting on the kick or after it is left as it is
        // (it starts in place: no click), the same each time
        if (lead >= 0.0)
            CHECK (maxAbs (e) < 12.0);
        CHECK (*hi - *lo < 8.0); // and the same each time
    }
}

TEST_CASE ("KL 33. A sub melody: each note locked, wherever it starts against the kick", "[kl][phase]")
{
    // a different note before each kick (36.7-73.4 Hz), the synth restarting
    // its wave on every note (Alan: "ça change le résultat d'une mélodie ?");
    // a young note's period is measured on the note itself and its fundamental
    // re-extracted at it — the detector still held the note before
    const double sr = 48000.0, bpm = 124.0, beat = 60.0 / bpm, seconds = 12.0;
    const double notes[] { 41.2, 55.0, 49.0, 61.7, 36.7, 73.4, 46.2, 65.4 };
    for (double lead : { 0.12, 0.06, 0.03, 0.01, 0.0, -0.01 })
    {
        Buffer b (2, (int) (seconds * sr));
        b.clear();
        std::vector<double> kt, hzs;
        int n = 0;
        for (double t = 0.5; t < seconds - 1.0; t += 2.0 * beat, ++n)
        {
            const double hz = notes[n % 8];
            kt.push_back (t);
            hzs.push_back (hz);
            const double t0 = t - lead;
            for (int i = (int) (t0 * sr); i < (int) ((t0 + 1.5 * beat) * sr); ++i)
            {
                const double tt = i / sr - t0, ph = hz * tt;
                const double env = juce::jmin (1.0, tt / 0.003) * juce::jmin (1.0, (t0 + 1.5 * beat - i / sr) / 0.01);
                const double y = 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * ph) + 0.2 * std::sin (2.0 * juce::MathConstants<double>::pi * 2.0 * ph);
                b.setSample (0, i, (float) (env * y));
                b.setSample (1, i, (float) (env * y));
            }
        }
        Buffer k (2, b.getNumSamples());
        k.clear();
        for (double t : kt)
            for (int i = (int) (t * sr); i < juce::jmin (k.getNumSamples(), (int) ((t + 0.25) * sr)); ++i)
            {
                const double tt = i / sr - t;
                const float v = (float) (0.8 * std::exp (-tt / 0.18) * std::sin (2.0 * juce::MathConstants<double>::pi * (50.0 * tt + 3.0 * (1.0 - std::exp (-tt / 0.03)))));
                k.setSample (0, i, v);
                k.setSample (1, i, v);
            }
        auto p = makeKl (sr, 1.0f, true, 0.0f);
        const auto out = run (*p, b, &k, { 512 }, bpm);
        const int latency = p->getLatencySamples();
        double worst = 0.0, worstIntact = 0.0;
        for (size_t j = 1; j < kt.size(); ++j)
        {
            const bool tooYoung = false; // (36.7 Hz 10 ms before the kick: Kick Lock waits for more of it now)
            if (lead >= 0.0 && ! tooYoung)
            {
                // read 35 ms after the kick, brought back to it: a young note is
                // turned up to ~25 ms after the kick, while the sub is ducked
                const double later = 0.035;
                const double e = KickLockDsp::wrap180 (phaseAt (out.getReadPointer (0), out.getNumSamples(), (int) std::round (kt[j] * sr) + latency + (int) (later * sr), hzs[j], sr) - 360.0 * hzs[j] * later);
                worst = juce::jmax (worst, std::abs (e));
            }
            // a note started on / after the kick (or too young to measure):
            // left as it is, from its start
            if (lead <= 0.01)
            {
                const int from = (int) ((kt[j] - lead) * sr);
                for (int i = from; i < from + (int) (0.03 * sr) && i + latency < out.getNumSamples(); ++i)
                    if (lead <= 0.0 || tooYoung)
                        worstIntact = juce::jmax (worstIntact, (double) std::abs (out.getSample (0, i + latency) - b.getSample (0, i)));
            }
        }
        INFO ("note " << lead * 1000.0 << " ms before the kick: worst phase " << worst << " deg, worst change of a note left in place " << worstIntact);
        CHECK (worst < 5.0);
        CHECK (worstIntact < 0.01);
    }
}

namespace
{
/** A host looping `loopBeats` (the position jumps back to 0); `shift`: this
    track wraps that many samples early (late if < 0) — the same timeline, a
    host compensating its tracks' delays may not jump them at the same block. */
struct LoopPlayHead final : public juce::AudioPlayHead
{
    double bpm = 124.0, sampleRate = 48000.0, loopBeats = 8.0;
    juce::int64 samplePosition = 0, shift = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (true);
        const double beats = (double) samplePosition / sampleRate * bpm / 60.0, early = (double) shift / sampleRate * bpm / 60.0;
        info.setPpqPosition (beats - loopBeats * std::floor ((beats + early) / loopBeats + 1.0e-9));
        info.setTimeInSamples (samplePosition);
        info.setIsLooping (true);
        info.setLoopPoints (juce::AudioPlayHead::LoopPoints { 0.0, loopBeats });
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return info;
    }
};
} // namespace

TEST_CASE ("KL 34. Link in a host loop: every kick followed after each loop restart", "[kl][link]")
{
    // Alan: in an Ableton loop, after the restart "the plug-in forgets the
    // link". A 2-bar loop with a kick on each beat; both orders of the
    // tracks; the kick's track wrapping a block before / after the bass's
    const double sr = 48000.0, bpm = 124.0, seconds = 12.0, hz = 55.0;
    const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr);
    const auto kickTrack = kicks (seconds, sr, bpm, 0.0);
    const auto times = kickTimes (seconds, bpm, 0.0);
    for (int order : { 0, 1 })
        for (int shiftBlocks : { 0, 1, -1 })
        {
            kl::KickLink::removeBlock();
            const int block = 512;
            kls::KickSendProcessor send;
            send.setNonRealtime (true);
            send.prepareToPlay (sr, block);
            auto p = makeKl (sr, 1.0f, true, 0.0f, block);
            setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerAuto);
            p->prepareToPlay (sr, block);
            LoopPlayHead kickHead, bassHead;
            kickHead.bpm = bassHead.bpm = bpm;
            kickHead.sampleRate = bassHead.sampleRate = sr;
            kickHead.shift = shiftBlocks * block;
            send.setPlayHead (&kickHead);
            p->setPlayHead (&bassHead);
            Buffer kickIo (kickTrack), bassIo (b);
            juce::MidiBuffer midi;
            std::vector<std::int64_t> triggers;
            int seenEvents = 0;
            for (int pos = 0; pos < b.getNumSamples(); pos += block)
            {
                const int len = juce::jmin (block, b.getNumSamples() - pos);
                kickHead.samplePosition = bassHead.samplePosition = pos;
                Buffer kv (kickIo.getArrayOfWritePointers(), 2, pos, len), bv (bassIo.getArrayOfWritePointers(), 2, pos, len);
                if (order == 0)
                {
                    send.processBlock (kv, midi);
                    p->processBlock (bv, midi);
                }
                else
                {
                    p->processBlock (bv, midi);
                    send.processBlock (kv, midi);
                }
                auto& tel = p->getDsp().getTelemetry();
                const int events = tel.kickEvents.load();
                for (int n = juce::jmax (seenEvents + 1, events - 3); n <= events; ++n)
                    triggers.push_back (tel.recentKicks[(size_t) (n % 4)].load());
                seenEvents = events;
            }
            send.setPlayHead (nullptr);
            p->setPlayHead (nullptr);
            INFO ("order " << order << ", the kick's track wraps " << shiftBlocks << " block(s) early");
            int missing = 0, extra = 0;
            for (double t : times)
                if (t > 0.3 && t < seconds - 0.3)
                {
                    bool found = false;
                    for (auto tr : triggers)
                        found = found || std::abs ((double) tr / sr - t) < 0.002;
                    missing += found ? 0 : 1;
                }
            for (auto tr : triggers)
            {
                bool onKick = false;
                for (double t : times)
                    onKick = onKick || std::abs ((double) tr / sr - t) < 0.002;
                extra += onKick ? 0 : 1;
            }
            INFO (missing << " kicks missed, " << extra << " triggers off the kicks, of " << times.size());
            CHECK (missing == 0);
            CHECK (extra == 0);
            // and locked on every kick, the ones after a restart too
            const auto e = errorsAtKicks (bassIo, p->getLatencySamples(), hz, sr, times, 0.7, seconds - 0.2);
            INFO ("phase at the kicks, worst " << maxAbs (e) << " deg");
            CHECK (maxAbs (e) < 5.0);
        }
}

TEST_CASE ("KL 36. Aim: in phase with the kick where the sub comes back under it (the collision), not a fixed phase at its start", "[kl][phase]")
{
    // Alan: a kick is not a sine (its pitch falls): what matters is the phase
    // where the two collide, under the ducking curve. Sum of kick + bass over
    // the release: the collision aim must give the most (the two adding up)
    const double sr = 48000.0, bpm = 124.0, seconds = 6.0;
    for (double hz : { 41.2, 55.0, 65.4 })
    {
        const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr, true);
        const auto k = kicks (seconds, sr, bpm, 0.1);
        const auto times = kickTimes (seconds, bpm, 0.1);
        auto overlap = [&] (int aim) // 0: LOCK off, 1: 0 deg at the kick, 2: the collision
        {
            auto p = makeKl (sr, 1.0f, aim > 0, 1.0f);
            p->getDsp().setAimAtCollision (aim == 2);
            p->prepareToPlay (sr, 512);
            const auto out = run (*p, b, &k, { 512 }, bpm);
            const int L = p->getLatencySamples();
            double sum = 0.0;
            for (double t : times)
                if (t > 1.5 && t < seconds - 0.5)
                    for (int u = 0; u < (int) (0.25 * sr); ++u)
                    {
                        const int i = (int) (t * sr) + u;
                        const double v = k.getSample (0, i) + out.getSample (0, i + L);
                        sum += v * v;
                    }
            return sum;
        };
        const double off = overlap (0), fixedAim = overlap (1), collision = overlap (2);
        INFO (hz << " Hz: kick + bass energy over the release: LOCK off " << off << ", 0 deg at the kick " << fixedAim << ", in phase where they collide " << collision);
        CHECK (collision >= fixedAim * 0.999);
        CHECK (collision >= off * 0.999);
        // and the most that any phase of the sub could give (within 1 %)
        double best = 0.0;
        for (int deg = 0; deg < 360; deg += 10)
        {
            auto p = makeKl (sr, 1.0f, true, 1.0f);
            setParam (p->getTargetPhaseParameter(), (float) (deg > 180 ? deg - 360 : deg));
            p->prepareToPlay (sr, 512);
            const auto out = run (*p, b, &k, { 512 }, bpm);
            const int L = p->getLatencySamples();
            double sum = 0.0;
            for (double t : times)
                if (t > 1.5 && t < seconds - 0.5)
                    for (int u = 0; u < (int) (0.25 * sr); ++u)
                    {
                        const int i = (int) (t * sr) + u;
                        const double v = k.getSample (0, i) + out.getSample (0, i + L);
                        sum += v * v;
                    }
            best = juce::jmax (best, sum);
        }
        INFO ("best of every fixed phase (10 deg steps): " << best);
        CHECK (collision >= best * 0.99);
    }
}

TEST_CASE ("KL 39. MONO BELOW: the low end mono under the setting, the stereo above untouched, Off bit-exact", "[kl][mono]")
{
    // a wide bass: its 55 Hz half out of phase between L and R (a stereo
    // detune / chorus), and a 400 Hz part wide as well
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    Buffer b (2, (int) (seconds * sr));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr, w = juce::MathConstants<double>::twoPi;
        b.setSample (0, i, (float) (0.4 * std::sin (w * 55.0 * t) + 0.1 * std::sin (w * 400.0 * t)));
        b.setSample (1, i, (float) (0.4 * std::sin (w * 55.0 * t + 1.6) + 0.1 * std::sin (w * 400.0 * t + 2.0)));
    }
    auto level = [&] (const Buffer& x, bool side, double hz, int from, int len)
    {
        double I = 0.0, Q = 0.0;
        for (int k = 0; k < len; ++k)
        {
            const double v = side ? 0.5 * (x.getSample (0, from + k) - x.getSample (1, from + k)) : 0.5 * (x.getSample (0, from + k) + x.getSample (1, from + k));
            I += v * std::cos (juce::MathConstants<double>::twoPi * hz * k / sr);
            Q += v * std::sin (juce::MathConstants<double>::twoPi * hz * k / sr);
        }
        return 2.0 * std::hypot (I, Q) / len;
    };
    for (int setting : { 0, 1, 4, 6 })
    {
        auto p = makeKl (sr, 1.0f, false, 0.0f); // no ducking (DEPTH 0), no LOCK: only MONO BELOW at work
        setParam (p->getMonoBelowParameter(), (float) setting);
        p->prepareToPlay (sr, 512);
        const auto out = run (*p, b, nullptr, { 512 }, bpm);
        const int L = p->getLatencySamples(), from = (int) (1.0 * sr), len = (int) (1.0 * sr);
        const double side55 = level (out, true, 55.0, from + L, len) / level (b, true, 55.0, from, len);
        const double side400 = level (out, true, 400.0, from + L, len) / level (b, true, 400.0, from, len);
        const double mid55 = level (out, false, 55.0, from + L, len) / level (b, false, 55.0, from, len);
        INFO ("MONO BELOW " << KickLockDsp::monoHz (setting) << " Hz: side at 55 Hz x" << side55 << ", side at 400 Hz x" << side400 << ", mid at 55 Hz x" << mid55);
        if (setting == 0)
        {
            float worst = 0.0f;
            for (int i = 0; i < b.getNumSamples() - L; ++i)
                for (int c = 0; c < 2; ++c)
                    worst = juce::jmax (worst, std::abs (out.getSample (c, i + L) - b.getSample (c, i)));
            CHECK (worst < 1.0e-6f); // Off: the bass as it was
        }
        else
        {
            CHECK (side55 < 0.01);                      // mono at 55 Hz (-40 dB of side)
            CHECK (std::abs (side400 - 1.0) < 0.06);    // the stereo above, untouched (0.5 dB)
        }
        CHECK (std::abs (mid55 - 1.0) < 0.01);          // the mono part never touched
    }
}

TEST_CASE ("KL 17. CPU: stereo bass + stereo sidechain, LOCK on, 48 kHz", "[kl][cpu]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 8.0;
    auto p = makeKl (sr, 1.0f, true, 0.8f);
    const auto b = bass ({ { 0.0, 4.0, 55.0 }, { 4.0, 4.0, 73.4 } }, seconds, sr);
    const auto k = kicks (seconds, sr, bpm);
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    run (*p, b, &k, { 512 }, bpm);
    const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
    const double pct = 100.0 * ms / (seconds * 1000.0);
    WARN ("Kick Lock: " << pct << " % of one core");
    if (timingChecksEnforced())
        CHECK (pct < 10.0);
}

TEST_CASE ("KL 40. CPU: the worst block (a kick's analysis must not spike): legato saw melody, MONO BELOW, 128-sample blocks", "[kl][cpu]")
{
    // Alan: clicks with just the kick and the bass — the analysis at each
    // kick ran in one sample. The worst block against its real-time budget
    const double sr = 48000.0, bpm = 124.0, beat = 60.0 / bpm, seconds = 8.0;
    const double notes[] { 55.0, 55.0, 65.4, 49.0, 41.2, 41.2, 61.7, 46.2 };
    Buffer b (2, (int) (seconds * sr));
    double ph = 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double pos = (i / sr - 0.5) / beat;
        const double hz = notes[(size_t) ((((int) std::floor (pos)) % 8 + 8) % 8)];
        ph += hz / sr;
        double y = 0.0;
        for (int h = 1; h * hz < 12000.0; ++h)
            y += std::sin (juce::MathConstants<double>::twoPi * h * ph) / h;
        b.setSample (0, i, (float) (0.3 * y));
        b.setSample (1, i, (float) (0.3 * y * 0.9));
    }
    const auto k = kicks (seconds, sr, bpm, 0.5);
    for (int engine : { 0, 1 })
    for (int block : { 128, 512 })
    {
        auto p = makeKl (sr, 1.0f, true, 1.0f, block);
        setParam (p->getPreciseParameter(), (float) engine);
        p->getDsp().setAimAtCollision (true);
        setParam (p->getMonoBelowParameter(), 4.0f); // 120 Hz
        p->prepareToPlay (sr, block);
        double last = juce::Time::getMillisecondCounterHiRes(), total = 0.0;
        std::vector<double> times;
        run (*p, b, &k, { block }, bpm, [&] (int)
        {
            const double now = juce::Time::getMillisecondCounterHiRes();
            times.push_back (now - last);
            total += now - last;
            last = now;
        });
        // the worst but 3 (the system's own hiccups — a kick comes every beat:
        // its cost is in all the worst ones)
        std::sort (times.begin(), times.end());
        const double worst = times[times.size() - 4];
        const int blocks = (int) times.size();
        const double budget = 1000.0 * block / sr;
        WARN ((engine ? "PRECISE, " : "LIVE, ") << block << "-sample blocks: worst " << worst << " ms (" << 100.0 * worst / budget << " % of its " << budget << " ms), average " << 100.0 * total / blocks / budget << " %");
        if (timingChecksEnforced())
            CHECK (worst < (engine ? 0.15 : 0.35) * budget); // (LIVE ~0.5 ms per kick's analysis, once a beat; PRECISE ~0.2 ms)
    }
}

TEST_CASE ("KL 23. One detection per kick, whatever the threshold (Kick Lock and Kick Lock Send)", "[kl][kick]")
{
    // (the re-arming used to fire again at the end of the dead time when the
    // threshold was low: the slow envelope had not risen yet at the kick's start)
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    const auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    const auto k = kicks (seconds, sr, bpm, 0.1);
    const auto n = (int) kickTimes (seconds, bpm, 0.1).size();
    for (float db : { -40.0f, -30.0f, -24.0f, -18.0f, -9.0f })
    {
        auto p = makeKl (sr, 1.0f, false);
        setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerSidechain);
        setParam (p->getThresholdParameter(), db);
        p->prepareToPlay (sr, 512);
        run (*p, b, &k, { 512 }, bpm);
        INFO ("Kick Lock, threshold " << db << " dB");
        CHECK (p->getDsp().getTelemetry().kickEvents.load() == n);
    }
    for (float sens : { 0.0f, 0.5f, 0.9f })
    {
        kls::KickSendDsp d;
        d.prepare (sr, 512, 2);
        Buffer io (k);
        std::vector<float> amount (512, sens);
        gk::BlockTiming t;
        for (int pos = 0; pos < io.getNumSamples(); pos += 512)
        {
            const int len = juce::jmin (512, io.getNumSamples() - pos);
            Buffer v (io.getArrayOfWritePointers(), 2, pos, len);
            d.processWet (v, len, amount.data(), t);
        }
        INFO ("Kick Lock Send, sensitivity " << sens);
        CHECK (d.getTelemetry().kicks.load() == n);
    }
}

TEST_CASE ("KL 41. No click: a sine sub melody (legato / detached), the lock at work, nothing above 1 kHz that the bass did not have", "[kl][click]")
{
    // Alan: clicks with just the kick and the bass, in playback and in the
    // render too (not the CPU then: a step in the sound). A pure sine sub: any
    // energy above ~1 kHz in the output is a click
    const double sr = 48000.0, bpm = 124.0, beat = 60.0 / bpm, seconds = 10.0;
    const double notes[] { 55.0, 55.0, 65.4, 49.0, 41.2, 41.2, 61.7, 46.2 };
    int worstAt = 0;
    auto highs = [&] (const Buffer& x, int ch, int from, int to)
    {
        // 4 differences: a sine at 60 Hz all but vanishes, a step does not
        double worst = 0.0;
        for (int i = juce::jmax (from, 4); i < to; ++i)
        {
            const float* d = x.getReadPointer (ch);
            const double h = d[i] - 4.0 * d[i - 1] + 6.0 * d[i - 2] - 4.0 * d[i - 3] + d[i - 4];
            if (std::abs (h) > worst)
            {
                worst = std::abs (h);
                worstAt = i;
            }
        }
        return worst;
    };
    for (int legato : { 1, 0 })
        for (double noteOffset : { 0.0, -0.02, 0.5 })
        {
            Buffer b (2, (int) (seconds * sr));
            double ph = 0.0;
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const double pos = (i / sr - 0.5) / beat - noteOffset;
                const double hz = notes[(size_t) ((((int) std::floor (pos)) % 8 + 8) % 8)];
                const double inNote = (pos - std::floor (pos)) * beat;
                double env = 1.0;
                if (! legato)
                    env = juce::jlimit (0.0, 1.0, juce::jmin (inNote / 0.01, (0.8 * beat - inNote) / 0.02));
                ph += hz / sr;
                const float v = (float) (0.5 * env * std::sin (juce::MathConstants<double>::twoPi * ph));
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
            const auto k = kicks (seconds, sr, bpm, 0.5);
            for (int mode : { 0, 1, 2 }) // Hold, Transition, PRECISE (Hold)
            {
                auto p = makeKl (sr, 1.0f, true, 0.0f); // no ducking: the lock alone
                setParam (p->getPreciseParameter(), mode == 2 ? 1.0f : 0.0f);
                p->getDsp().setAimAtCollision (true);
                setParam (p->getLockModeParameter(), (float) (mode == 1 ? 1 : 0));
                p->prepareToPlay (sr, 512);
                const auto out = run (*p, b, &k, { 512 }, bpm);
                const int L = p->getLatencySamples();
                const double in = highs (b, 0, (int) (0.5 * sr), b.getNumSamples() - L);
                const double o = highs (out, 0, (int) (0.5 * sr) + L, out.getNumSamples());
                INFO ((legato ? "legato" : "detached") << ", notes " << noteOffset << " beat off, " << (mode == 2 ? "PRECISE" : mode ? "Transition" : "Hold") << ": the bass's own highs " << in << ", the output's " << o << " at " << (worstAt - L) / sr << " s (input time; kicks every " << beat << " s from 0.5)");
                CHECK (o < juce::jmax (2.0 * in, 2.0e-4));
            }
        }
}

TEST_CASE ("KL 42. The ducking alone: PHASE off, or no bass on the track (a pad sidechained) - nothing turned, no analysis", "[kl][phase]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0;
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto unchanged = [&] (KickLockProcessor& p, const Buffer& b)
    {
        const auto out = run (p, b, &k, { 512 }, bpm);
        const int L = p.getLatencySamples();
        float worst = 0.0f;
        for (int i = (int) (0.5 * sr); i + L < out.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (out.getSample (0, i + L) - b.getSample (0, i)));
        return worst;
    };
    {
        // a sub, LOCK on, but PHASE off: the bass as it was (DEPTH 0)
        auto p = makeKl (sr, 1.0f, true, 0.0f);
        setParam (p->getPhaseParameter(), 0.0f);
        p->prepareToPlay (sr, 512);
        const auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
        const float w = unchanged (*p, b);
        INFO ("PHASE off: the bass changed by " << w);
        CHECK (w < 1.0e-5f);
        CHECK ((Status) p->getDsp().getTelemetry().status.load() == Status::ducking);
        CHECK (p->getDsp().getTelemetry().analysisReason.load() == 1);
    }
    {
        // a pad (300-600 Hz, nothing under SUB CUT) on the sidechain: not turned
        auto p = makeKl (sr, 1.0f, true, 0.0f);
        p->prepareToPlay (sr, 512);
        Buffer b (2, (int) (seconds * sr));
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr, w2 = juce::MathConstants<double>::twoPi;
            const float v = (float) (0.2 * std::sin (w2 * 330.0 * t) + 0.15 * std::sin (w2 * 440.0 * t) + 0.1 * std::sin (w2 * 554.0 * t));
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        const float w = unchanged (*p, b);
        INFO ("a pad: changed by " << w);
        CHECK (w < 1.0e-5f);
        // and the scope shows it whole (its sub is next to nothing: a pad)
        float scopePeak = 0.0f;
        auto& tel = p->getDsp().getTelemetry();
        for (int i = 0; i < tel.scopeSize; ++i)
            scopePeak = juce::jmax (scopePeak, std::abs (tel.scopeBass[(size_t) i].load()));
        INFO ("the scope's wave peaks at " << scopePeak);
        CHECK (scopePeak > 0.1f);
        CHECK ((Status) p->getDsp().getTelemetry().status.load() == Status::ducking);
        CHECK (p->getDsp().getTelemetry().analysisReason.load() == 3);
    }
    {
        // and a bass on the same settings: analysed (not "ducking")
        auto p = makeKl (sr, 1.0f, true, 0.0f);
        p->prepareToPlay (sr, 512);
        run (*p, bass ({ { 0.0, seconds, 55.0 } }, seconds, sr), &k, { 512 }, bpm);
        CHECK (p->getDsp().getTelemetry().analysisReason.load() == 0);
        CHECK ((Status) p->getDsp().getTelemetry().status.load() != Status::ducking);
    }
}

TEST_CASE ("KL 43. Hold on a real-ish bass melody: filtered saw, eighth notes, some glides - every kick on a held note locked, none left off", "[kl][phase]")
{
    const double sr = 48000.0, bpm = 124.0, beat = 60.0 / bpm, seconds = 12.0, eighth = beat / 2.0;
    const double notes[] { 55.0, 55.0, 65.4, 49.0, 41.2, 61.7, 46.2, 55.0, 73.4, 61.7, 49.0, 41.2, 55.0, 65.4, 46.2, 49.0 };
    Buffer b (2, (int) (seconds * sr));
    double ph = 0.0, lp = 0.0;
    auto noteAt = [&] (double t) { const int n = (int) std::floor ((t - 0.5) / eighth); return n < 0 ? notes[0] : notes[(size_t) (n % 16)]; };
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr, pos = (t - 0.5) / eighth;
        const int n = (int) std::floor (pos);
        const double inNote = (pos - std::floor (pos)) * eighth;
        double hz = noteAt (t);
        // every third note glides 25 ms into the next one
        if (n % 3 == 2 && inNote > eighth - 0.025)
            hz = hz + (noteAt (t + 0.03) - hz) * (inNote - (eighth - 0.025)) / 0.025;
        ph += hz / sr;
        const double saw = 2.0 * (ph - std::floor (ph)) - 1.0;
        // a filter closing over each note (300 -> 120 Hz)
        const double fc = 120.0 + 180.0 * std::exp (-inNote / 0.06), a = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * fc / sr);
        lp += a * (saw - lp);
        b.setSample (0, i, (float) (0.5 * lp));
        b.setSample (1, i, (float) (0.5 * lp));
    }
    const auto k = kicks (seconds, sr, bpm, 0.5);
    const auto kt = kickTimes (seconds, bpm, 0.5);
    auto p = makeKl (sr, 1.0f, true, 0.0f);
    p->prepareToPlay (sr, 512);
    const auto out = run (*p, b, &k, { 512 }, bpm);
    const int L = p->getLatencySamples();
    juce::String line;
    double worst = 0.0;
    int counted = 0;
    for (double tk : kt)
        if (tk > 1.5 && tk < seconds - 0.5)
        {
            const double hz = noteAt (tk + 0.004), later = 0.035;
            const int w = (int) std::round (tk * sr);
            const double e = KickLockDsp::wrap180 (phaseAt (out.getReadPointer (0), out.getNumSamples(), w + L + (int) (later * sr), hz, sr) - 360.0 * hz * later);
            line << juce::String (e, 0) << " ";
            worst = juce::jmax (worst, std::abs (e));
            ++counted;
        }
    INFO ("phase 35 ms after each kick, brought back to it: " << line);
    CHECK (counted > 15);
    CHECK (worst < 10.0);
}

TEST_CASE ("KL 44. PRECISE: no note detection, the collision seen ahead (25 ms, the rest predicted; 50 ms of latency) - the kick and the bass add up the most, on a held note, a legato melody, a filtered saw", "[kl][precise]")
{
    const double sr = 48000.0, seconds = 10.0;
  for (double bpm : { 124.0, 145.0 })
  {
    const double beat = 60.0 / bpm;
    const auto k = kicks (seconds, sr, bpm, 0.5);
    const auto kt = kickTimes (seconds, bpm, 0.5);
    const double notes[] { 55.0, 55.0, 65.4, 49.0, 41.2, 41.2, 61.7, 46.2 };
    auto melody = [&] (int kind)
    {
        Buffer b (2, (int) (seconds * sr));
        double ph = 0.0, lp = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const double t = i / sr, pos = (t - 0.5) / (kind == 2 ? beat / 2.0 : beat);
            const double hz = kind == 0 ? 55.0 : notes[(size_t) ((((int) std::floor (pos)) % 8 + 8) % 8)];
            ph += hz / sr;
            double y;
            if (kind == 2)
            {
                const double inNote = (pos - std::floor (pos)) * beat / 2.0;
                const double fc = 120.0 + 180.0 * std::exp (-inNote / 0.06), a = 1.0 - std::exp (-juce::MathConstants<double>::twoPi * fc / sr);
                lp += a * ((2.0 * (ph - std::floor (ph)) - 1.0) - lp);
                y = 0.5 * lp;
            }
            else
                y = 0.5 * std::sin (juce::MathConstants<double>::twoPi * ph);
            b.setSample (0, i, (float) y);
            b.setSample (1, i, (float) y);
        }
        return b;
    };
    for (int kind : { 0, 1, 2 }) // a held 55 Hz, a legato sine melody, a filtered saw in eighths
    {
        const auto b = melody (kind);
        auto energy = [&] (int engine) // 0 LOCK off, 1 LIVE, 2 PRECISE
        {
            auto p = makeKl (sr, 1.0f, engine > 0, 1.0f);
            p->getDsp().setAimAtCollision (true);
            setParam (p->getPreciseParameter(), engine == 2 ? 1.0f : 0.0f);
            p->prepareToPlay (sr, 512);
            const auto out = run (*p, b, &k, { 512 }, bpm);
            const int L = p->getLatencySamples();
            if (engine == 2)
            {
                CHECK (L == KickLockDsp::preciseLatencyFor (sr, 512));
                CHECK (L < (int) (0.055 * sr)); // ~50 ms (was ~360 when the whole collision was seen)
            }
            double sum = 0.0;
            for (double t : kt)
                if (t > 1.0 && t < seconds - 0.5)
                    for (int u = 0; u < (int) (juce::jmin (0.3, 60.0 / bpm) * sr); ++u) // (the kick's whole tail, to the next kick)
                    {
                        const int i = (int) (t * sr) + u;
                        const double v = k.getSample (0, i) + out.getSample (0, i + L);
                        sum += v * v;
                    }
            return sum;
        };
        const double off = energy (0), live = energy (1), precise = energy (2);
        INFO (bpm << " BPM, " << (kind == 0 ? "held 55 Hz" : kind == 1 ? "legato sine melody" : "filtered saw, eighths") << ": kick + bass over the releases - LOCK off " << off << ", LIVE " << live << ", PRECISE " << precise);
        CHECK (precise >= off);
        CHECK (precise >= 0.98 * live);
    }
  }
}

TEST_CASE ("KL 45. PRECISION: each level reports its latency (35 / 50 / 65 / 340 ms), locks the held note as well, and switching it while playing changes the latency with no jump", "[kl][precise]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 6.0;
    const auto k = kicks (seconds, sr, bpm, 0.5);
    const auto kt = kickTimes (seconds, bpm, 0.5);
    const auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    const double expectMs[] { 35.0, 50.0, 65.0, 340.0 };
    double reference = 0.0;
    for (int level = KickLockDsp::precisionLevels - 1; level >= 0; --level)
    {
        auto p = makeKl (sr, 1.0f, true, 1.0f);
        p->getDsp().setAimAtCollision (true);
        setParam (p->getPreciseParameter(), 1.0f);
        setParam (p->getPrecisionParameter(), (float) level);
        p->prepareToPlay (sr, 512);
        const int L = p->getLatencySamples();
        INFO ("level " << level << ": " << 1000.0 * L / sr << " ms");
        CHECK (L == KickLockDsp::preciseLatencyFor (sr, 512, level));
        CHECK (std::abs (1000.0 * L / sr - expectMs[level]) < 3.0);
        const auto out = run (*p, b, &k, { 512 }, bpm);
        double sum = 0.0;
        for (double t : kt)
            if (t > 1.0 && t < seconds - 0.5)
                for (int u = 0; u < (int) (0.3 * sr); ++u)
                {
                    const int i = (int) (t * sr) + u;
                    const double v = k.getSample (0, i) + out.getSample (0, i + L);
                    sum += v * v;
                }
        if (level == KickLockDsp::precisionLevels - 1)
            reference = sum;
        // a held note: as well locked at every level (35 ms: the rotation reached ~25 ms after the kick, -1.2 %)
        CHECK (sum > (level == 0 ? 0.985 : 0.995) * reference);
    }
    {
        // switched while playing: 50 -> 340 -> 35 ms; the latency follows, the output stays finite and bounded
        auto p = makeKl (sr, 1.0f, true, 1.0f);
        setParam (p->getPreciseParameter(), 1.0f);
        p->prepareToPlay (sr, 512);
        CHECK (p->getLatencySamples() == KickLockDsp::preciseLatencyFor (sr, 512, KickLockDsp::defaultPrecision));
        const auto out = run (*p, b, &k, { 512 }, bpm, [&] (int pos)
        {
            if (pos == (int) (2.0 * sr) / 512 * 512)
                setParam (p->getPrecisionParameter(), 3.0f);
            if (pos == (int) (4.0 * sr) / 512 * 512)
                setParam (p->getPrecisionParameter(), 0.0f);
        });
        CHECK (p->getDsp().getLatencySamples() == KickLockDsp::preciseLatencyFor (sr, 512, 0)); // (the host is told on the message thread)
        float peak = 0.0f;
        for (int i = 0; i < out.getNumSamples(); ++i)
            peak = juce::jmax (peak, std::abs (out.getSample (0, i)));
        CHECK (std::isfinite (peak));
        CHECK (peak < 1.0f);
    }
}

TEST_CASE ("diag: Alan's bass and kick files (GK_KL_BASS, GK_KL_KICK, GK_KL_BPM): LOCK off / LIVE / PRECISE", "[.kldiag15]")
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    auto load = [&] (const char* env)
    {
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (std::getenv (env))));
        Buffer one (2, (int) r->lengthInSamples);
        r->read (&one, 0, (int) r->lengthInSamples, 0, true, true);
        // looped 4 times (the plug-in settles on the first pass)
        Buffer b (2, one.getNumSamples() * 4);
        for (int n = 0; n < 4; ++n)
            for (int c = 0; c < 2; ++c)
                b.copyFrom (c, n * one.getNumSamples(), one, c, 0, one.getNumSamples());
        return b;
    };
    const auto b = load ("GK_KL_BASS"), k = load ("GK_KL_KICK");
    const double sr = 48000.0, bpm = std::atof (std::getenv ("GK_KL_BPM"));
    const int from = b.getNumSamples() / 4; // the passes after the first
    juce::String line;
    for (int engine : { 0, 1, 2 })
        for (int mode : { 0, 1 })
        {
            if (engine == 0 && mode == 1)
                continue;
            auto p = makeKl (sr, 1.0f, engine > 0, 1.0f);
            p->getDsp().setAimAtCollision (true);
            setParam (p->getPreciseParameter(), engine == 2 ? 1.0f : 0.0f);
            setParam (p->getLockModeParameter(), (float) mode);
            if (const char* e = std::getenv ("GK_KL_PRECISION")) // (0..3, else the default)
                setParam (p->getPrecisionParameter(), (float) std::atof (e));
            p->prepareToPlay (sr, 512);
            int seen = 0;
            juce::String kicksLog;
            const auto out = run (*p, b, &k, { 512 }, bpm, [&] (int)
            {
                auto& d = p->getDsp();
                if (engine == 1 && mode == 0 && d.getTelemetry().kickEvents.load() != seen)
                {
                    seen = d.getTelemetry().kickEvents.load();
                    kicksLog << " [" << juce::String (d.getTelemetry().lastKickSample.load() / sr, 3) << " T " << juce::String (d.lastTm, 0) << " src " << d.lastSource
                             << " age " << juce::String (d.lastNoteAgeMs, 0) << " conf " << juce::String (d.getTelemetry().phaseConfidence.load(), 2) << " err " << juce::String (d.getTelemetry().phaseErrorDeg.load(), 0) << "]";
                }
            });
            if (kicksLog.isNotEmpty())
                WARN (kicksLog);
            const int L = p->getLatencySamples();
            double sum = 0.0, cross = 0.0;
            for (int i = from; i + L < out.getNumSamples(); ++i)
            {
                const double kick = 0.5 * (k.getSample (0, i) + k.getSample (1, i)), bassOut = 0.5 * (out.getSample (0, i + L) + out.getSample (1, i + L));
                sum += (kick + bassOut) * (kick + bassOut);
                cross += kick * bassOut;
            }
            line << (engine == 0 ? "LOCK off" : engine == 1 ? (mode ? " | LIVE Transition" : " | LIVE Hold") : (mode ? " | PRECISE Transition" : " | PRECISE Hold"))
                 << ": sum " << juce::String (sum, 0) << ", kick x bass " << juce::String (cross, 1)
                 << " (status " << p->getDsp().getTelemetry().status.load() << ", reason " << p->getDsp().getTelemetry().analysisReason.load() << ")";
        }
    WARN (line);
}

TEST_CASE ("diag: a bass file against a kick: LOCK off / LIVE / PRECISE (GK_KL_FILE, GK_KL_BPM)", "[.kldiag14]")
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (std::getenv ("GK_KL_FILE"))));
    REQUIRE (r != nullptr);
    Buffer b (2, (int) r->lengthInSamples);
    r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
    const double sr = r->sampleRate, bpm = std::atof (std::getenv ("GK_KL_BPM")), seconds = b.getNumSamples() / sr;
    const auto k = kicks (seconds, sr, bpm, 0.0);
    const auto kt = kickTimes (seconds, bpm, 0.0);
    juce::String line;
    const float target = std::getenv ("GK_KL_TARGET") ? (float) std::atof (std::getenv ("GK_KL_TARGET")) : 0.0f;
    for (int engine : { 0, 1, 2 })
    {
        auto p = makeKl (sr, 1.0f, engine > 0, 1.0f);
        setParam (p->getTargetPhaseParameter(), target);
        p->getDsp().setAimAtCollision (true);
        setParam (p->getPreciseParameter(), engine == 2 ? 1.0f : 0.0f);
        if (const char* e = std::getenv ("GK_KL_PRECISION"))
            setParam (p->getPrecisionParameter(), (float) std::atof (e));
        p->prepareToPlay (sr, 512);
        const auto out = run (*p, b, &k, { 512 }, bpm);
        const int L = p->getLatencySamples();
        double sum = 0.0;
        for (double t : kt)
            if (t > 0.5 && t < seconds - 0.5)
                for (int u = 0; u < (int) (juce::jmin (0.3, 60.0 / bpm) * sr); ++u) // (the kick's whole tail, to the next kick)
                {
                    const int i = (int) (t * sr) + u;
                    const double v = k.getSample (0, i) + 0.5 * (out.getSample (0, i + L) + out.getSample (1, i + L)); // (mono: what a club plays)
                    sum += v * v;
                }
        double bassIn = 0.0, bassOut = 0.0, lowIn = 0.0, lowOut = 0.0;
        double a1 = 0.0, a2 = 0.0;
        for (int i = (int) (0.5 * sr); i + L < out.getNumSamples(); ++i)
        {
            bassIn += (double) b.getSample (0, i) * b.getSample (0, i);
            bassOut += (double) out.getSample (0, i + L) * out.getSample (0, i + L);
            a1 += 0.01 * (b.getSample (0, i) - a1);
            a2 += 0.01 * (out.getSample (0, i + L) - a2);
            lowIn += a1 * a1;
            lowOut += a2 * a2;
        }
        line << (engine == 0 ? "LOCK off " : engine == 1 ? " LIVE " : " PRECISE ") << sum << " (bass out/in " << bassOut / bassIn << ", lows " << lowOut / lowIn << ")";
    }
    WARN (line);
}

TEST_CASE ("diag: a bass file (GK_KL_FILE, GK_KL_BPM)", "[.kldiag8]")
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (std::getenv ("GK_KL_FILE"))));
    REQUIRE (r != nullptr);
    Buffer b ((int) r->numChannels, (int) r->lengthInSamples);
    r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
    const double sr = r->sampleRate, bpm = std::atof (std::getenv ("GK_KL_BPM"));
    auto p = makeKl (sr, 1.0f, true, 0.0f);
    setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerSidechain);
    p->prepareToPlay (sr, 512);
    std::unique_ptr<juce::AudioFormatReader> kr (std::getenv ("GK_KL_KICK") ? fm.createReaderFor (juce::File (std::getenv ("GK_KL_KICK"))) : nullptr);
    Buffer kb (2, b.getNumSamples());
    kb.clear();
    if (kr != nullptr)
        kr->read (&kb, 0, juce::jmin (b.getNumSamples(), (int) kr->lengthInSamples), 0, true, true);
    int seen = 0;
    juce::String log;
    std::vector<std::pair<std::int64_t, double>> kicksSeen;
    const auto out = run (*p, b, nullptr, { 512 }, bpm, [&] (int)
    {
        auto& d = p->getDsp();
        auto& t = d.getTelemetry();
        if (t.kickEvents.load() != seen)
        {
            seen = t.kickEvents.load();
            kicksSeen.push_back ({ t.lastKickSample.load(), d.lastTm });
            log << "\n kick " << seen << ": status " << t.status.load() << " conf " << juce::String (t.phaseConfidence.load(), 2) << " coherence "
                << juce::String (d.lastCoherence, 2) << " aperiodic " << juce::String (d.lastAperiodicity, 2)
                << " f0 " << juce::String (t.f0Hz.load(), 1) << " err " << juce::String (t.phaseErrorDeg.load(), 1)
                << " age " << juce::String (d.lastNoteAgeMs, 0) << " Tm " << juce::String (d.lastTm, 1) << " src " << d.lastSource << " ph " << juce::String (d.lastMeasuredPhase(), 0);
        }
    });
    juce::String errs;
    for (auto [when, T] : kicksSeen)
        if (T > 1.0 && when + p->getLatencySamples() + (int) (2.0 * T) < out.getNumSamples())
            errs << juce::String (KickLockDsp::wrap180 (phaseAt (out.getReadPointer (0), out.getNumSamples(), (int) when + p->getLatencySamples(), sr / T, sr)), 0) << " ";
    WARN (log << "\n output phase at the kicks: " << errs);
}

TEST_CASE ("KL 35. A raw saw bass (every harmonic to 18 kHz): held, repeated, a melody - locked, measured on its low band", "[kl][phase]")
{
    const double sr = 48000.0, bpm = 124.0, beat = 60.0 / bpm, seconds = 12.0;
    auto sawAt = [&] (double ph, double hz)
    {
        double y = 0.0; // band-limited saw (every harmonic to 18 kHz, 1/n)
        for (int h = 1; h * hz < 18000.0; ++h)
            y += std::sin (juce::MathConstants<double>::twoPi * h * ph) / h;
        return 0.35 * y;
    };
    for (int mode : { 0, 1, 2 }) // 0 held note, 1 the same note repeated, 2 a melody
        for (double lead : { 0.12, 0.03, 0.0 })
        {
            if (mode == 0 && lead < 0.1)
                continue;
            const double notes[] { 41.2, 55.0, 49.0, 61.7, 36.7, 73.4, 46.2, 65.4 };
            Buffer b (2, (int) (seconds * sr));
            b.clear();
            std::vector<double> kt, hzs;
            int n = 0;
            for (double t = 0.5; t < seconds - 1.0; t += 2.0 * beat, ++n)
            {
                kt.push_back (t);
                hzs.push_back (mode == 2 ? notes[n % 8] : 55.0);
            }
            if (mode == 0)
            {
                for (int i = 0; i < b.getNumSamples(); ++i)
                {
                    const float v = (float) (juce::jmin (1.0, i / sr / 0.005) * sawAt (55.0 * i / sr, 55.0));
                    b.setSample (0, i, v);
                    b.setSample (1, i, v);
                }
            }
            else
                for (size_t j = 0; j < kt.size(); ++j)
                {
                    const double t0 = kt[j] - lead, hz = hzs[j];
                    for (int i = (int) (t0 * sr); i < (int) ((t0 + 1.5 * beat) * sr); ++i)
                    {
                        const double tt = i / sr - t0;
                        const double env = juce::jmin (1.0, tt / 0.003) * juce::jmin (1.0, (t0 + 1.5 * beat - i / sr) / 0.01);
                        const float v = (float) (env * sawAt (hz * tt, hz));
                        b.setSample (0, i, v);
                        b.setSample (1, i, v);
                    }
                }
            Buffer k (2, b.getNumSamples());
            k.clear();
            for (double t : kt)
                for (int i = (int) (t * sr); i < juce::jmin (k.getNumSamples(), (int) ((t + 0.25) * sr)); ++i)
                {
                    const double tt = i / sr - t;
                    const float v = (float) (0.8 * std::exp (-tt / 0.18) * std::sin (2.0 * juce::MathConstants<double>::pi * (50.0 * tt + 3.0 * (1.0 - std::exp (-tt / 0.03)))));
                    k.setSample (0, i, v);
                    k.setSample (1, i, v);
                }
            auto p = makeKl (sr, 1.0f, true, 0.0f);
            int seen = 0, unstable = 0, blocks = 0;
            juce::String dbg;
            const auto out = run (*p, b, &k, { 512 }, bpm, [&] (int)
            {
                auto& d = p->getDsp();
                ++blocks;
                unstable += d.getTelemetry().status.load() == (int) Status::unstable ? 1 : 0;
                if (d.getTelemetry().kickEvents.load() != seen)
                {
                    seen = d.getTelemetry().kickEvents.load();
                    dbg << " [T " << juce::String (d.lastTm, 1) << " ph " << juce::String (d.lastMeasuredPhase(), 0) << " c " << juce::String (d.getTelemetry().phaseConfidence.load(), 2) << "]";
                }
            });
            std::string line;
            double worst = 0.0;
            for (size_t j = 1; j < kt.size(); ++j)
            {
                const auto e = errorsAtKicks (out, p->getLatencySamples(), hzs[j], sr, { kt[j] }, 0.0, seconds);
                if (! e.empty())
                {
                    line += juce::String (e[0], 0).toStdString() + " ";
                    worst = juce::jmax (worst, std::abs (e[0]));
                }
            }
            INFO ("mode " << mode << " lead " << lead * 1000.0 << " ms: worst " << worst << " | unstable " << unstable << "/" << blocks << " | " << line << "\n" << dbg.substring (0, 600));
            CHECK (worst < 6.0);
            CHECK (unstable < 10); // (the very start only)
        }
}

TEST_CASE ("KL 38. A plain sub melody under a four-on-the-floor kick (legato / detached, notes on / off the beat / 20 ms before): every kick locked", "[kl][phase]")
{
    const double sr = 48000.0, bpm = 124.0, beat = 60.0 / bpm, seconds = 16.0;
    const double notes[] { 55.0, 55.0, 65.4, 49.0, 41.2, 41.2, 61.7, 46.2 };
    for (int legato : { 1, 0 })
        for (double noteOffset : { 0.0, 0.5, -0.02 }) // note changes on the beat, on the off-beat, 20 ms before the beat
        {
            Buffer b (2, (int) (seconds * sr));
            b.clear();
            double ph = 0.0;
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const double t = i / sr;
                const double pos = (t - 0.5) / beat - noteOffset; // in beats
                const int n = (int) std::floor (pos);
                const double hz = notes[(size_t) (((n % 8) + 8) % 8)];
                const double inNote = (pos - std::floor (pos)) * beat; // seconds into the note
                double env = 1.0;
                if (! legato)
                {
                    env = juce::jmin (1.0, inNote / 0.004) * juce::jmin (1.0, (0.8 * beat - inNote) / 0.01);
                    if (inNote > 0.8 * beat)
                        env = 0.0;
                    if (inNote < 1.0 / sr)
                        ph = 0.0; // the synth restarts its wave
                }
                ph += hz / sr;
                const float v = (float) (0.5 * juce::jmax (0.0, env) * std::sin (juce::MathConstants<double>::twoPi * ph));
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
            const auto k = kicks (seconds, sr, bpm, 0.5);
            const auto kt = kickTimes (seconds, bpm, 0.5);
            auto p = makeKl (sr, 1.0f, true, 1.0f);
            int seen = 0;
            juce::String shown;
            std::vector<std::pair<std::int64_t, double>> at;
            const auto out = run (*p, b, &k, { 512 }, bpm, [&] (int)
            {
                auto& d = p->getDsp();
                auto& tel = d.getTelemetry();
                if (tel.kickEvents.load() != seen)
                {
                    seen = tel.kickEvents.load();
                    shown << juce::String (tel.phaseErrorDeg.load(), 0) << "/" << juce::String (tel.phaseConfidence.load(), 1) << " ";
                    at.push_back ({ tel.lastKickSample.load(), d.lastTm });
                }
            });
            juce::String heard;
            double worst = 0.0;
            int counted = 0;
            for (double tk : kt)
                if (tk > 1.0 && tk < seconds - 0.5)
                {
                    // read 30 ms after the kick, brought back to it: a note changed on
                    // the kick is turned a few ms after it, while the sub is ducked
                    const double later = 0.035, posk = (tk + 0.004 - 0.5) / beat - noteOffset; // the note sounding just after the kick
                    const double hz = notes[(size_t) ((((int) std::floor (posk)) % 8 + 8) % 8)];
                    const int w = (int) std::round (tk * sr);
                    const double e = KickLockDsp::wrap180 (phaseAt (out.getReadPointer (0), out.getNumSamples(), w + p->getLatencySamples() + (int) (later * sr), hz, sr) - 360.0 * hz * later);
                    heard << juce::String (e, 0) << " ";
                    worst = juce::jmax (worst, std::abs (e));
                    ++counted;
                }
            INFO ((legato ? "legato" : "detached") << ", notes " << noteOffset << " beat off: shown error/conf " << shown.substring (0, 300) << "\n heard " << heard.substring (0, 300));
            CHECK (counted > 20);
            CHECK (worst < 5.0);
        }
}

TEST_CASE ("KL 37. Aim at the collision with Kick Lock Send: the kick's shape from the link gives the same aim as the sidechain", "[kl][link]")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0, hz = 55.0;
    const auto b = bass ({ { 0.0, seconds, hz } }, seconds, sr, true);
    const auto kickTrack = kicks (seconds, sr, bpm, 0.1);
    double aim[2] {};
    for (int viaLink : { 0, 1 })
    {
        kl::KickLink::removeBlock();
        kls::KickSendProcessor send;
        send.setNonRealtime (true);
        send.prepareToPlay (sr, 512);
        auto p = makeKl (sr, 1.0f, true, 1.0f);
        p->getDsp().setAimAtCollision (true);
        setParam (p->getTriggerParameter(), (float) (viaLink ? KickLockDsp::triggerLink : KickLockDsp::triggerSidechain));
        p->prepareToPlay (sr, 512);
        gk::OfflinePlayHead ph;
        ph.bpm = bpm;
        ph.sampleRate = sr;
        ph.playing = true;
        send.setPlayHead (&ph);
        p->setPlayHead (&ph);
        Buffer kickIo (kickTrack), bassIo (b);
        Buffer sc (2, 512);
        juce::MidiBuffer midi;
        for (int pos = 0; pos + 512 <= b.getNumSamples(); pos += 512)
        {
            ph.samplePosition = pos;
            Buffer kv (kickIo.getArrayOfWritePointers(), 2, pos, 512);
            if (viaLink)
            {
                send.processBlock (kv, midi);
                Buffer bv (bassIo.getArrayOfWritePointers(), 2, pos, 512);
                p->processBlock (bv, midi);
            }
            else
            {
                // bass + the kick on the sidechain bus (4 channels)
                Buffer io (4, 512);
                for (int c = 0; c < 2; ++c)
                {
                    io.copyFrom (c, 0, bassIo, c, pos, 512);
                    io.copyFrom (c + 2, 0, kickTrack, c, pos, 512);
                }
                p->processBlock (io, midi);
                for (int c = 0; c < 2; ++c)
                    bassIo.copyFrom (c, pos, io, c, 0, 512);
            }
        }
        send.setPlayHead (nullptr);
        p->setPlayHead (nullptr);
        aim[viaLink] = p->getDsp().getTelemetry().kickPhaseDeg.load();
    }
    INFO ("the kick at the collision: sidechain " << aim[0] << " deg, link " << aim[1] << " deg");
    CHECK (std::abs (aim[0]) > 1.0); // an aim was found
    CHECK (std::abs (KickLockDsp::wrap180 (aim[0] - aim[1])) < 10.0);
}


TEST_CASE ("KL 39. As a VST3 validator does it: 22.05 to 384 kHz, the defaults (PRECISE), every precision, odd block sizes, silence / noise, with and without the sidechain", "[kl][stability]")
{
    // Windows: Steinberg's validator and pluginval crashed Kick Lock (access
    // violation) after "Process Format" (its rates up to 384 kHz)
    for (double sr : { 22050.0, 32000.0, 44100.0, 48000.0, 88200.0, 96000.0, 192000.0, 384000.0 })
        for (int precision = 0; precision < KickLockDsp::precisionLevels; ++precision)
            for (bool side : { true, false })
            {
                auto p = std::make_unique<KickLockProcessor>();
                p->setNonRealtime (true);
                setParam (p->getPrecisionParameter(), (float) precision);
                p->prepareToPlay (sr, 1024);
                const double seconds = 1.5;
                auto b = bass ({ { 0.0, 1.0, 41.2 }, { 0.75, 1.0, 110.0 } }, seconds, sr);
                juce::Random r (7);
                for (int i = 0; i < b.getNumSamples() / 3; ++i) // a stretch of noise, then the bass
                    for (int c = 0; c < b.getNumChannels(); ++c)
                        b.setSample (c, i, r.nextFloat() * 2.0f - 1.0f);
                auto k = kicks (seconds, sr, 128.0);
                k.setSize (2, k.getNumSamples(), true);
                const auto out = run (*p, b, side ? &k : nullptr, { 1024, 1, 333, 7, 1024, 64, 2, 1000 }, 128.0);
                bool finite = true;
                for (int c = 0; c < out.getNumChannels(); ++c)
                    for (int i = 0; i < out.getNumSamples(); ++i)
                        finite = finite && std::isfinite (out.getSample (c, i));
                INFO ("sr " << sr << ", precision " << precision << ", sidechain " << side);
                CHECK (finite);
                p->releaseResources();
            }
}

TEST_CASE ("KL 40. One instance through every rate, up then down (as a host or a validator re-prepares it): no write past the scope's rings", "[kl][stability]")
{
    // the scope's write position stayed where the 384 kHz rings had taken it:
    // past the end of the smaller rings at the next, lower rate (a crash on
    // Windows in Steinberg's validator and pluginval)
    auto p = std::make_unique<KickLockProcessor>();
    p->setNonRealtime (true);
    for (double sr : { 44100.0, 384000.0, 22050.0, 192000.0, 32000.0, 96000.0, 48000.0 })
    {
        p->prepareToPlay (sr, 512);
        const double seconds = 2.2; // past one scope ring (2 s)
        const auto b = bass ({ { 0.0, 1.0, 41.2 } }, seconds, sr);
        auto k = kicks (seconds, sr, 128.0);
        k.setSize (2, k.getNumSamples(), true);
        (void) run (*p, b, &k, { 512 }, 128.0);
        const auto& tel = p->getDsp().getTelemetry();
        INFO ("sr " << sr);
        CHECK (tel.scopeSize == (int) (2.0 * sr) / kl::KickTelemetry::scopeDecimation);
        CHECK (tel.scopeWrite.load() < tel.scopeSize);
        CHECK (tel.scopeCapacity >= tel.scopeSize);
        p->releaseResources();
    }
}

//==============================================================================
TEST_CASE ("KL 46. Reset keeps the routing (TRIGGER, LINK); Undo reset brings back every setting and the custom curve", "[kl][state]")
{
    KickLockProcessor p;
    auto plain = [] (juce::RangedAudioParameter& q) { return q.convertFrom0to1 (q.getValue()); };
    setParam (p.getTriggerParameter(), (float) KickLockDsp::triggerLink);
    setParam (p.getLinkChannelParameter(), 7.0f);
    setParam (p.getMixParameter(), 0.4f);
    setParam (p.getLockParameter(), 1.0f);
    setParam (p.getTargetPhaseParameter(), 45.0f);
    setParam (p.getShapeParameter(), (float) KickLockDsp::custom);
    const std::vector<KickLockDsp::CurveNode> mine { { 0.0f, 0.1f, 0.0f }, { 0.3f, 0.2f, 1.0f }, { 0.6f, 0.9f, -1.0f }, { 1.0f, 0.8f, 0.0f } };
    p.setCustomCurve (mine);
    CHECK_FALSE (p.canUndoReset());

    p.resetAllToDefaults();
    // the sound settings back to their defaults...
    CHECK (plain (p.getMixParameter()) == Catch::Approx (1.0f).margin (1.0e-4));
    CHECK_FALSE (p.getLockParameter().get());
    CHECK (plain (p.getTargetPhaseParameter()) == Catch::Approx (0.0f).margin (0.01));
    CHECK (p.getShapeParameter().getIndex() == KickLockDsp::sCurve);
    CHECK (p.getCustomCurve().size() == KickLockDsp::presetCurve (KickLockDsp::sCurve).size());
    // ... but how it is wired stays
    CHECK (p.getTriggerParameter().getIndex() == KickLockDsp::triggerLink);
    CHECK (p.getLinkChannelParameter().getIndex() == 7);
    REQUIRE (p.canUndoReset());

    p.undoReset();
    CHECK_FALSE (p.canUndoReset());
    CHECK (plain (p.getMixParameter()) == Catch::Approx (0.4f).margin (1.0e-4));
    CHECK (p.getLockParameter().get());
    CHECK (plain (p.getTargetPhaseParameter()) == Catch::Approx (45.0f).margin (0.01));
    CHECK (p.getShapeParameter().getIndex() == KickLockDsp::custom);
    REQUIRE (p.getCustomCurve().size() == mine.size());
    for (size_t i = 0; i < mine.size(); ++i)
    {
        CHECK (p.getCustomCurve()[i].x == Catch::Approx (mine[i].x));
        CHECK (p.getCustomCurve()[i].y == Catch::Approx (mine[i].y));
        CHECK (p.getCustomCurve()[i].tension == Catch::Approx (mine[i].tension));
    }
    // a session loaded meanwhile: nothing to undo
    p.resetAllToDefaults();
    juce::MemoryBlock state;
    p.getStateInformation (state);
    p.setStateInformation (state.getData(), (int) state.getSize());
    CHECK_FALSE (p.canUndoReset());
}

TEST_CASE ("KL 47. The custom curve: a NaN from a corrupt session is dropped; saved and loaded as a JSON file", "[kl][curve]")
{
    KickLockProcessor p;
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    p.setCustomCurve ({ { 0.0f, 0.0f, 0.0f }, { nan, 0.5f, 0.0f }, { 0.5f, inf, 0.0f }, { 0.7f, 0.7f, nan }, { 1.0f, 1.0f, 0.0f } });
    REQUIRE (p.getCustomCurve().size() == 2); // (the three broken points gone)
    for (const auto& n : p.getCustomCurve())
        CHECK ((std::isfinite (n.x) && std::isfinite (n.y) && std::isfinite (n.tension)));
    // all broken: the S-curve
    p.setCustomCurve ({ { nan, nan, nan }, { nan, 0.0f, 0.0f } });
    CHECK (p.getCustomCurve().size() == KickLockDsp::presetCurve (KickLockDsp::sCurve).size());
    // a session's curve with a NaN in it
    {
        juce::MemoryBlock state;
        p.getStateInformation (state);
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        REQUIRE (xml != nullptr);
        auto tree = juce::ValueTree::fromXml (*xml);
        std::function<void (juce::ValueTree)> corrupt = [&] (juce::ValueTree t)
        {
            if (t.hasProperty ("curve"))
                t.setProperty ("curve", "0,0,0;nan,0.5,0;0.4,0.3,nan;1,1,0", nullptr);
            for (auto child : t)
                corrupt (child);
        };
        corrupt (tree);
        juce::MemoryBlock bad;
        juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), bad);
        KickLockProcessor q;
        q.setStateInformation (bad.getData(), (int) bad.getSize());
        REQUIRE (q.getCustomCurve().size() == 2);
        CHECK (q.getCustomCurve().front().x == 0.0f);
        CHECK (q.getCustomCurve().back().x == 1.0f);
    }

    // the file: a round trip
    const std::vector<KickLockDsp::CurveNode> mine { { 0.0f, 0.0f, 2.0f }, { 0.25f, 0.6f, -1.5f }, { 1.0f, 0.9f, 0.0f } };
    const auto json = KickLockProcessor::curveToJson (mine);
    std::vector<KickLockDsp::CurveNode> back;
    REQUIRE (KickLockProcessor::curveFromJson (json, back));
    REQUIRE (back.size() == mine.size());
    for (size_t i = 0; i < mine.size(); ++i)
    {
        CHECK (back[i].x == Catch::Approx (mine[i].x));
        CHECK (back[i].y == Catch::Approx (mine[i].y));
        CHECK (back[i].tension == Catch::Approx (mine[i].tension));
    }
    setParam (p.getShapeParameter(), (float) KickLockDsp::exponential);
    REQUIRE (p.loadCurve (json));
    CHECK (p.getShapeParameter().getIndex() == KickLockDsp::custom);
    CHECK (p.getCustomCurve().size() == mine.size());
    // not a curve: refused, nothing changed
    const auto before = p.getCurveVersion();
    for (const char* bad : { "", "{}", "not json", "{\"kickLockCurve\": 1, \"points\": [ { \"x\": 0, \"gain\": 0 } ]}",
                             "{\"kickLockCurve\": 1, \"points\": [ { \"x\": 0 }, { \"x\": 1, \"gain\": 1 } ]}", "{\"points\": [ { \"x\": 0, \"gain\": 0 }, { \"x\": 1, \"gain\": 1 } ]}" })
    {
        INFO (bad);
        CHECK_FALSE (p.loadCurve (bad));
    }
    CHECK (p.getCurveVersion() == before);
}

TEST_CASE ("KL 48. The link: heartbeats on a monotonic clock shared by every process; the Send's name never torn while the track is renamed", "[kl][link]")
{
    // the same clock as juce's millisecond counter (the time since boot: the
    // same in every process), not the wall clock
    const auto a = kl::KickLink::nowMs();
    const auto hi = (std::int64_t) juce::Time::getMillisecondCounterHiRes();
    CHECK (std::abs (hi - a) <= 2);
    CHECK (std::abs ((std::int64_t) juce::Time::currentTimeMillis() - a) > 1000000); // (not the wall clock)

    kl::KickLink::removeBlock();
    kl::KickLinkSender sender;
    kl::KickLinkReceiver receiver;
    sender.heartbeat();
    REQUIRE (sender.isConnected());
    // the name from the message thread, published by the audio thread only
    sender.setName ("Kick 909");
    CHECK (receiver.poll (1, [] (double, float) {}) >= 0);
    CHECK (receiver.followedName() == "Kick"); // (not yet: the Send's next block)
    sender.heartbeat();
    CHECK (receiver.followedName() == "Kick 909");
    // a name longer than the slot: cut on a whole character
    sender.setName (juce::String::fromUTF8 ("\xc3\xa9") + juce::String::repeatedString ("x", 60) + juce::String::fromUTF8 ("\xc3\xa9\xc3\xa9")); // (66 bytes)
    sender.heartbeat();
    const auto cut = receiver.followedName();
    CHECK (cut.isNotEmpty());
    CHECK (cut == juce::String::fromUTF8 ("\xc3\xa9") + juce::String::repeatedString ("x", 60)); // (62 bytes: the next character did not fit whole)
    CHECK (cut.startsWith (juce::String::fromUTF8 ("\xc3\xa9")));

    // renamed over and over (message thread) while the Send's audio thread
    // runs and a Kick Lock reads it: always one of the two names, whole
    const juce::String nameA = juce::String().paddedRight ('A', 63), nameB = juce::String().paddedRight ('B', 40);
    std::atomic<bool> stop { false };
    std::thread audio ([&]
    {
        while (! stop.load())
            sender.heartbeat();
    });
    std::thread ui ([&]
    {
        for (int i = 0; ! stop.load(); ++i)
            sender.setName ((i & 1) != 0 ? nameA : nameB);
    });
    int torn = 0, reads = 0;
    const auto until = juce::Time::getMillisecondCounterHiRes() + 400.0;
    while (juce::Time::getMillisecondCounterHiRes() < until)
    {
        (void) receiver.poll (1, [] (double, float) {});
        const auto n = receiver.followedName();
        ++reads;
        if (n != nameA && n != nameB && n != "Kick 909" && ! n.startsWith (juce::String::fromUTF8 ("\xc3\xa9")))
            ++torn;
    }
    stop = true;
    audio.join();
    ui.join();
    INFO (reads << " reads");
    CHECK (torn == 0);
    kl::KickLink::removeBlock();
}

TEST_CASE ("KL 49. The scope's rings are never reallocated (prepare may run while the window reads them); above 384 kHz they hold less", "[kl][stability]")
{
    auto p = std::make_unique<KickLockProcessor>();
    p->setNonRealtime (true);
    const auto& tel = p->getDsp().getTelemetry();
    const auto* sub = tel.scopeSub.get();
    const auto* kick = tel.scopeKick.get();
    const auto* bassRing = tel.scopeBass.get();
    for (double sr : { 44100.0, 384000.0, 22050.0, 768000.0, 48000.0 })
    {
        p->prepareToPlay (sr, 512);
        INFO ("sr " << sr);
        CHECK (tel.scopeSub.get() == sub);
        CHECK (tel.scopeKick.get() == kick);
        CHECK (tel.scopeBass.get() == bassRing);
        CHECK (tel.scopeSize.load() == juce::jmin ((int) (2.0 * sr) / kl::KickTelemetry::scopeDecimation, kl::KickTelemetry::scopeCapacity));
        CHECK (tel.sampleRate.load() == sr);
        const auto b = bass ({ { 0.0, 1.0, 41.2 } }, 0.3, sr);
        auto k = kicks (0.3, sr, 128.0);
        (void) run (*p, b, &k, { 512 }, 128.0);
        CHECK (tel.scopeWrite.load() < tel.scopeSize.load());
        p->releaseResources();
    }
}

TEST_CASE ("KL 50. A reset after a reset or right after prepare does not clear the rings again; after audio it still does (the same output)", "[kl][stability]")
{
    const double sr = 48000.0;
    const auto b = bass ({ { 0.0, 2.0, 55.0 } }, 2.0, sr);
    const auto k = kicks (2.0, sr, 124.0);
    auto fresh = makeKl (sr, 1.0f, true);
    const auto ref = run (*fresh, b, &k, { 512 }, 124.0);
    // the same instance: played, reset (as a state restore or a latency change does), played again: the same
    auto p = makeKl (sr, 1.0f, true);
    (void) run (*p, b, &k, { 512 }, 124.0);
    p->reset();
    p->reset(); // (the second one skips the clear)
    const auto again = run (*p, b, &k, { 512 }, 124.0);
    float worst = 0.0f;
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < ref.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (ref.getSample (c, i) - again.getSample (c, i)));
    INFO ("largest difference " << worst);
    CHECK (worst < 1.0e-6f);
}

TEST_CASE ("KL 51. The window: the scope redraws only on a change (not with the host stopped), ~30 a second at most, and after a rate change", "[kl][ui]")
{
    const double sr = 48000.0;
    auto p = makeKl (sr, 1.0f, false);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto* editor = dynamic_cast<kl::KickLockEditor*> (ed.get());
    REQUIRE (editor != nullptr);
    // the host stopped but processing (as Live does): silence through, the
    // scope's write position moving, nothing new to show
    gk::OfflinePlayHead ph;
    ph.bpm = 124.0;
    ph.sampleRate = sr;
    ph.playing = false;
    p->setPlayHead (&ph);
    juce::MidiBuffer midi;
    auto block = [&]
    {
        Buffer io (4, 512);
        io.clear();
        p->processBlock (io, midi);
    };
    for (int i = 0; i < 4; ++i)
    {
        block();
        editor->tickForTests (1.0 / 60.0);
        juce::Thread::sleep (40);
    }
    const int settled = editor->scopePaintCount();
    const int writeBefore = p->getDsp().getTelemetry().scopeWrite.load();
    for (int i = 0; i < 12; ++i)
    {
        block();
        editor->tickForTests (1.0 / 60.0);
        juce::Thread::sleep (40);
    }
    CHECK (p->getDsp().getTelemetry().scopeWrite.load() != writeBefore);
    CHECK (editor->scopePaintCount() == settled);
    // the curve edited at every frame, 60 frames in ~0.3 s: ~30 a second at most
    const int beforeEdits = editor->scopePaintCount();
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 60; ++i)
    {
        p->setCustomCurve ({ { 0.0f, 0.0f, 0.0f }, { 0.5f, (float) (i % 10) / 10.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } });
        editor->tickForTests (1.0 / 60.0);
        juce::Thread::sleep (5);
    }
    const double seconds = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0;
    const int redraws = editor->scopePaintCount() - beforeEdits;
    INFO (redraws << " redraws in " << seconds << " s");
    CHECK (redraws >= 2);
    CHECK (redraws <= (int) std::ceil (seconds * 30.0) + 1);
    // the host's rate changed with the window open: the scope follows (it stopped for good)
    p->prepareToPlay (96000.0, 512);
    juce::Thread::sleep (40);
    const int beforeRate = editor->scopePaintCount();
    editor->tickForTests (1.0 / 60.0);
    CHECK (editor->scopePaintCount() == beforeRate + 1);
    p->setPlayHead (nullptr);
}

TEST_CASE ("KL 52. The window says why PRECISE / PRECISION are greyed out, PRECISE shows its latency; the kick light; the followed Send named by LINK", "[kl][ui][link]")
{
    kl::KickLink::removeBlock();
    const double sr = 48000.0, bpm = 124.0;
    auto p = makeKl (sr, 1.0f, true);
    setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerLink);
    setParam (p->getPreciseParameter(), 1.0f);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto* editor = dynamic_cast<kl::KickLockEditor*> (ed.get());
    REQUIRE (editor != nullptr);
    editor->tickForTests (1.0 / 60.0);
    // (the tooltips follow the Mac's language: French or English)
    const auto greyed = gk::tr ("Gris\xc3\xa9", "Greyed out");
    const auto phaseOff = gk::tr ("Gris\xc3\xa9 : PHASE est coup\xc3\xa9" "e", "Greyed out: PHASE is off");
    CHECK_FALSE (editor->engineTooltip().contains (greyed));
    CHECK_FALSE (editor->precisionTooltip().contains (greyed));
    setParam (p->getPhaseParameter(), 0.0f);
    editor->tickForTests (1.0 / 60.0);
    CHECK (editor->engineTooltip().contains (phaseOff));
    CHECK (editor->precisionTooltip().contains (phaseOff));
    setParam (p->getPhaseParameter(), 1.0f);
    setParam (p->getPreciseParameter(), 0.0f);
    editor->tickForTests (1.0 / 60.0);
    CHECK_FALSE (editor->engineTooltip().contains (greyed));
    CHECK (editor->precisionTooltip().contains (gk::tr ("Gris\xc3\xa9 : LIVE est actif", "Greyed out: LIVE is on")));

    // Kick Lock Send on LINK 1, named after its track
    kls::KickSendProcessor send;
    send.setNonRealtime (true);
    send.prepareToPlay (sr, 512);
    juce::AudioProcessor::TrackProperties props;
    props.name = juce::String ("Big Kick");
    send.updateTrackProperties (props);
    p->prepareToPlay (sr, 512);
    CHECK (editor->linkSelectorText() == "1");
    gk::OfflinePlayHead ph;
    ph.bpm = bpm;
    ph.sampleRate = sr;
    ph.playing = true;
    send.setPlayHead (&ph);
    p->setPlayHead (&ph);
    const double seconds = 2.0;
    auto kickTrack = kicks (seconds, sr, bpm, 0.1);
    auto bassIo = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    juce::MidiBuffer midi;
    bool litSeen = false;
    for (int pos = 0; pos + 512 <= kickTrack.getNumSamples(); pos += 512)
    {
        ph.samplePosition = pos;
        Buffer kv (kickTrack.getArrayOfWritePointers(), 2, pos, 512), bv (bassIo.getArrayOfWritePointers(), 2, pos, 512);
        send.processBlock (kv, midi);
        p->processBlock (bv, midi);
        litSeen = litSeen || editor->kickLightOn();
    }
    CHECK (litSeen);
    CHECK (p->getDsp().getTelemetry().lastHeardKick.load() > 0);
    editor->tickForTests (1.0 / 60.0);
    CHECK (editor->linkSelectorText() == juce::String ("1") + juce::String::fromUTF8 (" \xc2\xb7 ") + "Big Kick");
    send.setPlayHead (nullptr);
    p->setPlayHead (nullptr);

    // the tempo's beats alone: no kick heard, the light stays off
    auto q = makeKl (sr, 1.0f, false);
    setParam (q->getTriggerParameter(), (float) KickLockDsp::triggerBeat);
    q->prepareToPlay (sr, 512);
    (void) run (*q, bass ({ { 0.0, 1.0, 55.0 } }, 1.0, sr), nullptr, { 512 }, bpm);
    CHECK (q->getDsp().getTelemetry().kickEvents.load() > 0);
    CHECK (q->getDsp().getTelemetry().lastHeardKick.load() == kl::KickTelemetry::never);
    kl::KickLink::removeBlock();
}

TEST_CASE ("KL 53. FOLLOW: the release is the kick's own length, measured on the kicks heard")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 4.0;
    const double beatSamples = 60.0 / bpm * sr;
    auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    // a short kick (falls 24 dB in 50 ms x ln 15.8 = 138 ms) and a long one (cut at 300 ms, still -14.5 dB there)
    struct Kind { double decay, length, expectMs; };
    for (const auto kind : { Kind { 0.05, 0.6, 138.0 }, Kind { 0.18, 0.3, 300.0 } })
    {
        auto p = makeKl (sr, 1.0f, false);
        setParam (p->getFollowParameter(), 1.0f);
        p->prepareToPlay (sr, 512);
        const auto k = kicks (seconds, sr, bpm, 0.1, 0.8, kind.decay, kind.length);
        run (*p, b, &k, { 512 }, bpm);
        const auto& tel = p->getDsp().getTelemetry();
        INFO ("decay " << kind.decay << " s: measured " << p->getDsp().followLengthMs() << " ms, release " << tel.releaseMs.load() << " ms");
        CHECK (p->getDsp().followLengthMs() == Catch::Approx (kind.expectMs).margin (15.0));
        CHECK (tel.releaseMs.load() == Catch::Approx (p->getDsp().followLengthMs()).margin (0.5));
        CHECK (tel.kickLengthMs.load() == Catch::Approx (p->getDsp().followLengthMs()).margin (0.5));
    }

    // the ducking itself: back up where the short kick ends (FOLLOW), still down there with RELEASE 1/4
    auto duckAfter = [&] (bool follow, double afterKickSeconds)
    {
        auto p = makeKl (sr, 1.0f, false);
        setParam (p->getFollowParameter(), follow ? 1.0f : 0.0f);
        setParam (p->getReleaseParameter(), 3.0f); // 1/4
        p->prepareToPlay (sr, 512);
        // a steady tone (no phase work), the kicks on the sidechain
        Buffer tone (2, (int) (seconds * sr));
        for (int i = 0; i < tone.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c)
                tone.setSample (c, i, 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 300.0 * i / sr));
        const auto k = kicks (seconds, sr, bpm, 0.1, 0.8, 0.05, 0.6);
        const auto out = run (*p, tone, &k, { 512 }, bpm);
        const int L = p->getLatencySamples();
        // the 4th kick (the length known by then), RMS over 5 ms at that point after it
        const int at = (int) std::round (0.1 * sr + 3.0 * beatSamples + afterKickSeconds * sr) + L;
        double e = 0.0;
        for (int i = at; i < at + 240; ++i)
            e += (double) out.getSample (0, i) * out.getSample (0, i);
        return std::sqrt (e / 240.0) / (0.3 / std::sqrt (2.0));
    };
    const double followEnd = duckAfter (true, 0.16), plainEnd = duckAfter (false, 0.16);
    INFO ("gain 160 ms after the kick: FOLLOW " << followEnd << ", RELEASE 1/4 " << plainEnd);
    CHECK (followEnd > 0.9);
    CHECK (plainEnd < 0.8);
}

TEST_CASE ("KL 54. FOLLOW with no kick heard (TRIGGER Beat): RELEASE stays")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    auto p = makeKl (sr, 1.0f, false);
    setParam (p->getTriggerParameter(), (float) KickLockDsp::triggerBeat);
    setParam (p->getFollowParameter(), 1.0f);
    setParam (p->getReleaseParameter(), 2.0f); // 1/8
    p->prepareToPlay (sr, 512);
    auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    run (*p, b, nullptr, { 512 }, bpm);
    CHECK (p->getDsp().followLengthMs() == 0.0);
    CHECK (p->getDsp().getTelemetry().releaseMs.load() == Catch::Approx (0.5 * 60.0 / bpm * 1000.0).margin (0.5));
}

TEST_CASE ("KL 55. The kick's tail note is measured (to tune it to the bass)")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    auto p = makeKl (sr, 1.0f, true);
    p->prepareToPlay (sr, 512);
    auto b = bass ({ { 0.0, seconds, 55.0 } }, seconds, sr);
    // kicks() sweeps 150 -> 50 Hz (50 + 100 e^(-t / 30 ms)): ~50.5 Hz over the end of the kick
    const auto k = kicks (seconds, sr, bpm, 0.1);
    run (*p, b, &k, { 512 }, bpm);
    INFO ("kick tail " << p->getDsp().kickTailHz() << " Hz");
    CHECK (p->getDsp().kickTailHz() == Catch::Approx (50.5).margin (1.5));
    CHECK (p->getDsp().getTelemetry().kickHz.load() == Catch::Approx (p->getDsp().kickTailHz()).margin (0.01));
}

TEST_CASE ("KL 56. DUCK BELOW: only the low band ducks, the mids stay")
{
    const double sr = 48000.0, bpm = 124.0, seconds = 3.0;
    // a 55 Hz sub and a 440 Hz part, the kicks on the sidechain
    Buffer tone (2, (int) (seconds * sr));
    for (int i = 0; i < tone.getNumSamples(); ++i)
    {
        const double t = i / sr;
        const float v = (float) (0.3 * std::sin (juce::MathConstants<double>::twoPi * 55.0 * t) + 0.2 * std::sin (juce::MathConstants<double>::twoPi * 440.0 * t));
        tone.setSample (0, i, v);
        tone.setSample (1, i, v);
    }
    const auto k = kicks (seconds, sr, bpm, 0.1);
    auto levels = [&] (int option, double& sub, double& mid)
    {
        auto p = makeKl (sr, 1.0f, false);
        setParam (p->getPhaseParameter(), 0.0f); // the ducking alone
        setParam (p->getDuckBelowParameter(), (float) option);
        p->prepareToPlay (sr, 512);
        const auto out = run (*p, tone, &k, { 512 }, bpm);
        // 4 periods of 55 Hz from 10 ms after the 4th kick (deep in the dip)
        const int at = (int) std::round ((0.1 + 3.0 * 60.0 / bpm + 0.01) * sr) + p->getLatencySamples();
        const int n = (int) std::round (4.0 * sr / 55.0);
        auto amp = [&] (double hz)
        {
            double c = 0.0, s = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double w = juce::MathConstants<double>::twoPi * hz * (at + i) / sr;
                c += out.getSample (0, at + i) * std::cos (w);
                s += out.getSample (0, at + i) * std::sin (w);
            }
            return 2.0 * std::hypot (c, s) / n;
        };
        sub = amp (55.0);
        mid = amp (440.0);
    };
    double fullSub = 0.0, fullMid = 0.0, lowSub = 0.0, lowMid = 0.0;
    levels (0, fullSub, fullMid);
    levels (3, lowSub, lowMid); // 100 Hz
    INFO ("Full: sub " << fullSub << ", mids " << fullMid << " | 100 Hz: sub " << lowSub << ", mids " << lowMid);
    CHECK (fullSub < 0.5 * 0.3);                            // (the window runs into the release: not at the very bottom)
    CHECK (fullMid < 0.5 * 0.2);                            // Full: the mids ducked as much
    CHECK (lowSub == Catch::Approx (fullSub).epsilon (0.03)); // 100 Hz: the sub ducked as before
    CHECK (lowMid == Catch::Approx (0.2).epsilon (0.05));     // and the mids untouched
}
