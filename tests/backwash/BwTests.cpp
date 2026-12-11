// Backwash tests: convolver, null test, alignment, latency, swell length,
// stability, clicks, block sizes, state, focus, UI data, CPU.

#include "BackwashProcessor.h"
#include "BackwashBounce.h"
#include "BackwashEditor.h"
#include "GkTestUtils.h"
#include <catch2/catch_approx.hpp>
#include <cstring>

using namespace gktest;
using bw::BackwashProcessor;
namespace ts = gk::testsignals;

namespace
{
constexpr int numPresets = 8;

std::unique_ptr<BackwashProcessor> makeProc (int nch, double sr, int preset, float amount, int lg = -1, int sh = -1, int block = 512)
{
    auto p = std::make_unique<BackwashProcessor>();
    setLayout (*p, nch);
    p->setNonRealtime (true);
    setParam (p->getPresetParameter(), (float) preset);
    if (lg >= 0)
        setParam (p->getLongParameter(), (float) lg);
    if (sh >= 0)
        setParam (p->getShimmerParameter(), (float) sh);
    setParam (p->getAmountParameter(), amount);
    setParam (p->getLiveParameter(), 0.0f); // the 2 s mode (LIVE is on by default)
    setParam (p->getLockParameter(), 0.0f);
    p->prepareToPlay (sr, block);
    return p;
}

/** Processes with a play head at `bpm` (or none), fixed block size. */
Buffer runAt (BackwashProcessor& p, const Buffer& in, double sr, double bpm, int block, std::function<void (int)> before = {})
{
    gk::OfflinePlayHead ph;
    ph.bpm = bpm;
    ph.sampleRate = sr;
    ph.playing = true;
    if (bpm > 0.0)
        p.setPlayHead (&ph);
    Buffer out (in);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < out.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, out.getNumSamples() - pos);
        if (before)
            before (pos);
        ph.samplePosition = pos;
        Buffer view (out.getArrayOfWritePointers(), out.getNumChannels(), pos, n);
        p.processBlock (view, midi);
    }
    p.setPlayHead (nullptr);
    return out;
}

Buffer withSilence (const Buffer& b, int before, int after)
{
    Buffer out (b.getNumChannels(), before + b.getNumSamples() + after);
    out.clear();
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        out.copyFrom (ch, before, b, ch, 0, b.getNumSamples());
    return out;
}

/** wet = out - delayed dry, channel 0 */
std::vector<float> wetOf (const Buffer& out, const Buffer& in, int L)
{
    std::vector<float> w ((size_t) out.getNumSamples(), 0.0f);
    for (int i = 0; i < out.getNumSamples(); ++i)
        w[(size_t) i] = out.getSample (0, i) - (i >= L ? in.getSample (0, i - L) : 0.0f);
    return w;
}
} // namespace

//==============================================================================
TEST_CASE ("BW 0. Partitioned convolver matches direct convolution", "[bw][dsp]")
{
    const int P = 64, len = 1000;
    std::vector<float> irL ((size_t) len, 0.0f), irR ((size_t) len, 0.0f);
    ts::Rng rng (5);
    for (int i = 300; i < len; ++i)
    {
        irL[(size_t) i] = rng.bipolar();
        irR[(size_t) i] = rng.bipolar() * 0.5f;
    }
    auto k = gk::PartitionedConvolver::Kernel::build (irL.data(), irR.data(), len, P);
    gk::PartitionedConvolver conv;
    conv.prepare (P, len / P + 2);
    conv.setKernel (k.get());
    const int n = 3000;
    std::vector<float> x ((size_t) n), yl ((size_t) n), yr ((size_t) n);
    for (auto& v : x)
        v = rng.bipolar();
    for (int i = 0; i < n; ++i)
        conv.process (x[(size_t) i], yl[(size_t) i], yr[(size_t) i]);
    double maxErr = 0.0;
    for (int i = P; i < n; ++i)
    {
        double refL = 0.0, refR = 0.0;
        const int t = i - P; // latency P
        for (int j = 0; j < len && j <= t; ++j)
        {
            refL += (double) irL[(size_t) j] * x[(size_t) (t - j)];
            refR += (double) irR[(size_t) j] * x[(size_t) (t - j)];
        }
        maxErr = juce::jmax (maxErr, std::abs (refL - yl[(size_t) i]), std::abs (refR - yr[(size_t) i]));
    }
    INFO ("max error " << maxErr);
    CHECK (maxErr < 1.0e-3);
}

//==============================================================================
TEST_CASE ("BW 1. Null test: amount 0 is bit-exact with the input delayed by L", "[bw][null]")
{
    for (double sr : sampleRates)
        for (int nch : { 1, 2 })
            for (int preset = 0; preset < numPresets; ++preset)
                for (int combo : { 0, 1, 2, 3 })
                {
                    if (sr > 100000.0 && combo != 3 && preset != 0)
                        continue; // keep the 192 / 96 kHz runs short: one full set per rate
                    CAPTURE (sr, nch, preset, combo);
                    auto p = makeProc (nch, sr, preset, 0.0f, combo & 1, combo >> 1);
                    const int L = p->getLatencySamples();
                    REQUIRE (L == (int) std::round (2.0 * sr));
                    const auto in = ts::whiteNoise (nch, L + (int) (0.3 * sr), 0.5f, 7u);
                    const auto out = runAt (*p, in, sr, 0.0, 512);
                    for (int ch = 0; ch < nch; ++ch)
                        REQUIRE (std::memcmp (out.getReadPointer (ch, L), in.getReadPointer (ch), sizeof (float) * (size_t) (in.getNumSamples() - L)) == 0);
                }
}

//==============================================================================
TEST_CASE ("BW 2. Alignment: the swell stops at the hit (at most 1 ms after), never later", "[bw][align]")
{
    const double sr = 48000.0;
    for (double bpm : { 90.0, 124.0, 170.0 })
        for (int preset = 0; preset < numPresets; ++preset)
        {
            CAPTURE (bpm, preset);
            auto p = makeProc (2, sr, preset, 1.0f, 0, 0);
            const int L = p->getLatencySamples();
            const int at = (int) std::round (6.0 * 60.0 / bpm * sr); // on the beat (the chop is on the grid)
            Buffer in (2, at + L + (int) (1.0 * sr));
            in.clear();
            in.setSample (0, at, 0.8f);
            in.setSample (1, at, 0.8f);
            const auto out = runAt (*p, in, sr, bpm, 512);
            const auto wet = wetOf (out, in, L);
            float peak = 0.0f;
            for (auto v : wet)
                peak = juce::jmax (peak, std::abs (v));
            REQUIRE (peak > 1.0e-4f);
            // Energy right before the hit, nothing after hit + 1 ms
            const int hit = at + L, after = hit + (int) (0.001 * sr);
            float before = 0.0f, late = 0.0f;
            // the last 20 ms; with the echo texture, the last repeat is one
            // division before the hit
            const auto& pd = p->getBackwashDsp().getPresetData (preset);
            const int window = (int) (0.02 * sr) + (pd.echo ? (int) (pd.echoDivision * 60.0 / bpm * sr) : 0);
            for (int i = hit - window; i < hit; ++i)
                before = juce::jmax (before, std::abs (wet[(size_t) i]));
            for (int i = after; i < (int) wet.size(); ++i)
                late = juce::jmax (late, std::abs (wet[(size_t) i]));
            INFO ("peak " << peak << ", last 20 ms " << before << ", after hit+1ms " << late);
            CHECK (before > 0.1f * peak);   // the swell is at its loudest just before the hit
            // and stops by hit + 1 ms: below -40 dB of the peak (what remains is
            // the few-ms ringing of the 2nd-order wash high-pass, DECISIONS.md)
            CHECK (late < 1.0e-2f * peak);
        }
}

//==============================================================================
TEST_CASE ("BW 3. Latency is exactly L and never changes", "[bw][latency]")
{
    for (double sr : sampleRates)
    {
        auto p = makeProc (2, sr, 0, 0.5f);
        const int L = (int) std::round (2.0 * sr);
        CHECK (p->getLatencySamples() == L);
        const auto in = ts::backbeatLoop (sr, 124.0, 2);
        runAt (*p, in, sr, 97.0, 256, [&] (int pos)
               {
                   setParam (p->getPresetParameter(), (float) ((pos / 20000) % numPresets));
                   setParam (p->getLongParameter(), (float) ((pos / 30000) % 2));
                   setParam (p->getShimmerParameter(), (float) ((pos / 25000) % 2));
               });
        CHECK (p->getLatencySamples() == L);
        p->prepareToPlay (sr, 64);
        CHECK (p->getLatencySamples() == L);
    }
}

//==============================================================================
TEST_CASE ("BW 4. Swell length follows the tempo, and is clamped at slow tempos", "[bw][length]")
{
    const double sr = 48000.0;
    for (int preset = 0; preset < numPresets; ++preset)
        for (int lg : { 0, 1 })
        {
            CAPTURE (preset, lg);
            auto p = makeProc (1, sr, preset, 1.0f, lg, 0);
            const int L = p->getLatencySamples();
            const int at = (int) (3.0 * sr);
            Buffer in (1, at + L + (int) (0.5 * sr));
            in.clear();
            in.setSample (0, at, 0.8f);
            const auto out = runAt (*p, in, sr, 124.0, 512);
            const auto wet = wetOf (out, in, L);
            float peak = 0.0f;
            for (auto v : wet)
                peak = juce::jmax (peak, std::abs (v));
            // The swell is exactly silent before it starts (the IR is zero there),
            // so its true length is from the first sample above -100 dB of the
            // peak to the last one above -40 dB. A -40 dB onset would miss the
            // start: with the spec's exponential rise, the first 11 % (k = 4) to
            // 22 % (k = 6) of the swell is below -40 dB by design (DECISIONS.md).
            int first = -1, last = -1;
            for (int i = 0; i < (int) wet.size(); ++i)
            {
                const float v = std::abs (wet[(size_t) i]);
                if (first < 0 && v > 1.0e-5f * peak)
                    first = i;
                if (v > 1.0e-2f * peak)
                    last = i;
            }
            const auto& pd = p->getBackwashDsp().getPresetData (preset);
            const double expected = pd.beats * (lg ? 2.0 : 1.0) * 60.0 / 124.0 * sr;
            const double measured = last - first;
            INFO ("measured " << measured / sr << " s, expected " << expected / sr << " s");
            if (pd.chopDivision > 0.0f) // the chop can close the very start or end: check the IR itself
                CHECK (p->getBackwashDsp().getTelemetry().swellSamples.load() == Catch::Approx (expected).margin (2.0));
            else
                CHECK (measured == Catch::Approx (expected).epsilon (0.05));
            CHECK_FALSE (p->getBackwashDsp().getTelemetry().swellClamped.load());
        }

    // 40 BPM, Ghost Pad + LONG = 4 beats = 6 s > 2 s lookahead: clamped
    auto p = makeProc (1, sr, 3, 1.0f, 1, 0);
    const auto in = ts::sine (1, (int) (0.5 * sr), sr, 440.0, 0.1f);
    runAt (*p, in, sr, 40.0, 512);
    CHECK (p->getBackwashDsp().getTelemetry().swellClamped.load());
    CHECK (p->getBackwashDsp().getTelemetry().swellSamples.load() < p->getLatencySamples());
}

//==============================================================================
TEST_CASE ("BW 5. Stability: no NaN/Inf, output peak below 0 dBFS", "[bw][stability]")
{
    for (double sr : { 44100.0, 96000.0 })
        for (int preset = 0; preset < numPresets; ++preset)
        {
            CAPTURE (sr, preset);
            const int L = (int) std::round (2.0 * sr);
            const int n = L + (int) (2.5 * sr);
            std::vector<std::pair<const char*, Buffer>> signals;
            signals.push_back ({ "noise +6 dBFS", ts::whiteNoise (2, n, 2.0f, 3u) });
            signals.push_back ({ "impulses", ts::impulses (2, n, (int) (0.1 * sr), 1.0f) });
            signals.push_back ({ "sweep", ts::sineSweep (2, n, sr, 20.0, 20000.0, 0.89f) });
            auto loop = ts::backbeatLoop (sr, 124.0, 6, 0.0f);
            loop.setSize (2, n, true, true);
            signals.push_back ({ "drums 0 dBFS", loop });
            for (const auto& [name, in] : signals)
            {
                CAPTURE (name);
                auto p = makeProc (2, sr, preset, 0.0f, 1, 1);
                const auto out = runAt (*p, in, sr, 124.0, 256, [&] (int pos)
                                        {
                                            const double u = std::fmod ((double) pos / sr, 1.5) / 1.5;
                                            setParam (p->getAmountParameter(), (float) (1.0 - std::abs (1.0 - 2.0 * u)));
                                        });
                REQUIRE (allFinite (out));
                REQUIRE (out.getMagnitude (0, out.getNumSamples()) < 1.0f);
            }
        }
}

//==============================================================================
TEST_CASE ("BW 6. No clicks when changing preset, LONG, SHIMMER or tempo while playing", "[bw][zipper]")
{
    // Ghost Pad (focus 0) on a sustained sine: the wet is a steady sine, so any
    // discontinuity in an IR change would show up as a burst.
    const double sr = 48000.0;
    const int L = (int) std::round (2.0 * sr);
    const auto in = ts::sine (1, L + (int) (4.0 * sr), sr, 440.0, 0.25f);
    struct Change { const char* name; std::function<void (BackwashProcessor&, int)> apply; double bpm; };
    const std::vector<Change> changes {
        { "preset", [] (BackwashProcessor& p, int step) { setParam (p.getPresetParameter(), step % 2 ? 1.0f : 3.0f); }, 124.0 },
        { "long", [] (BackwashProcessor& p, int step) { setParam (p.getLongParameter(), (float) (step % 2)); }, 124.0 },
        { "shimmer", [] (BackwashProcessor& p, int step) { setParam (p.getShimmerParameter(), (float) (step % 2)); }, 124.0 },
    };
    for (const auto& c : changes)
    {
        CAPTURE (c.name);
        auto p = makeProc (1, sr, 3, 1.0f, 0, 0, 256);
        const auto out = runAt (*p, in, sr, c.bpm, 256, [&] (int pos) { if (pos > L + (int) (0.5 * sr)) c.apply (*p, (pos - L) / (int) (0.6 * sr)); });
        const double burst = zipperBurstDb (out.getReadPointer (0), L + (int) (0.6 * sr), out.getNumSamples(), sr);
        INFO ("burst " << burst << " dB");
        CHECK (burst < -80.0);
    }

    // Tempo changes (play head tempo moves every 0.6 s)
    auto p = makeProc (1, sr, 3, 1.0f, 0, 0, 256);
    gk::OfflinePlayHead ph;
    ph.sampleRate = sr;
    p->setPlayHead (&ph);
    Buffer out (in);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < out.getNumSamples(); pos += 256)
    {
        ph.bpm = pos > L ? (((pos - L) / (int) (0.6 * sr)) % 2 ? 128.0 : 118.0) : 118.0;
        ph.samplePosition = pos;
        Buffer view (out.getArrayOfWritePointers(), 1, pos, juce::jmin (256, out.getNumSamples() - pos));
        p->processBlock (view, midi);
    }
    p->setPlayHead (nullptr);
    const double burst = zipperBurstDb (out.getReadPointer (0), L + (int) (0.6 * sr), out.getNumSamples(), sr);
    INFO ("tempo burst " << burst << " dB");
    CHECK (burst < -80.0);
}

//==============================================================================
TEST_CASE ("BW 7. Block sizes: identical output for any block partition", "[bw][blocks]")
{
    const double sr = 48000.0;
    auto in = ts::backbeatLoop (sr, 124.0, 3);
    in.setSize (2, in.getNumSamples() + (int) (2.2 * sr), true, true);
    for (int preset : { 0, 4 })
    {
        CAPTURE (preset);
        auto ref = makeProc (2, sr, preset, 1.0f, 1, 1, 512);
        const auto r = runAt (*ref, in, sr, 0.0, 512);
        juce::Random rng (3);
        std::vector<int> sizes;
        for (int i = 0; i < 4000; ++i)
            sizes.push_back (1 + rng.nextInt (1000));
        const std::vector<std::pair<std::vector<int>, int>> partitions {
            { { 1 }, 1 }, { { 7 }, 7 }, { { 64 }, 64 }, { { 4096 }, 4096 }, { sizes, 1024 }, { { 4096 }, 512 }
        };
        for (const auto& [blocks, prepared] : partitions)
        {
            CAPTURE (blocks.front(), prepared);
            auto p = makeProc (2, sr, preset, 1.0f, 1, 1, prepared);
            const auto out = processBlocks (*p, in, blocks);
            float maxDiff = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < out.getNumSamples(); ++i)
                    maxDiff = juce::jmax (maxDiff, std::abs (out.getSample (ch, i) - r.getSample (ch, i)));
            INFO ("max difference " << maxDiff);
            CHECK (maxDiff <= 1.0e-6f);
        }
    }
}

//==============================================================================
TEST_CASE ("BW 8. State round trip, preset chip defaults", "[bw][state]")
{
    BackwashProcessor a;
    setParam (a.getAmountParameter(), 0.66f);
    setParam (a.getPresetParameter(), 2.0f);
    setParam (a.getShimmerParameter(), 1.0f); // user override (Clap Rewind: shimmer off by default)
    setParam (a.getBypassParameterObject(), 1.0f);
    a.editorScale.store (1.5f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    BackwashProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (b.getAmountParameter().getValue() == Catch::Approx (0.66f).margin (1.0e-6));
    CHECK (b.getPresetParameter().getIndex() == 2);
    CHECK (b.getShimmerParameter().get());
    CHECK_FALSE (b.getLongParameter().get());
    CHECK (b.getBypassParameterObject().get());
    CHECK (b.editorScale.load() == Catch::Approx (1.5f));

    BackwashProcessor c;
    c.setCurrentProgram (3); // Ghost Pad: long on
    CHECK (c.getLongParameter().get());
    CHECK_FALSE (c.getShimmerParameter().get());
    c.setCurrentProgram (4); // Big Inhale: shimmer on
    CHECK_FALSE (c.getLongParameter().get());
    CHECK (c.getShimmerParameter().get());
    CHECK (c.getPresetParameter().isMetaParameter());
    const char* ids[] { "amount", "preset", "long", "shimmer", "live", "lock", "swell", "hits", "bypass" };
    for (int i = 0; i < 9; ++i)
        CHECK (dynamic_cast<juce::RangedAudioParameter*> (c.getParameters()[i])->getParameterID() == ids[i]);
}

//==============================================================================
TEST_CASE ("BW 9. Focus 1: a held note without attack makes almost no swell", "[bw][focus]")
{
    // A held note (already sounding: we measure the swell its sustain makes,
    // not its onset — any onset from silence looks like an attack) against a
    // snare, both through Clap Rewind (focus 1).
    const double sr = 48000.0;
    const int L = (int) std::round (2.0 * sr), pre = (int) (2.5 * sr);
    auto wetEnergy = [&] (const Buffer& sig, double fromS, double toS)
    {
        auto p = makeProc (1, sr, 2, 1.0f, 0, 0);
        const auto padded = withSilence (sig, pre, L + (int) (0.5 * sr));
        const auto out = runAt (*p, padded, sr, 124.0, 512);
        const auto wet = wetOf (out, padded, L);
        double e = 0.0;
        for (int i = pre + L + (int) (fromS * sr); i < juce::jmin ((int) wet.size(), pre + L + (int) (toS * sr)); ++i)
            e += (double) wet[(size_t) i] * wet[(size_t) i];
        return e;
    };
    // Held note: 600 ms fade-in, then sustained; the swells of its sustain
    // land in [1.2 s, 3.0 s] (input time + L)
    auto held = ts::sine (1, (int) (3.0 * sr), sr, 330.0, 0.5f);
    for (int i = 0; i < (int) (0.6 * sr); ++i)
        held.setSample (0, i, held.getSample (0, i) * (float) i / (float) (0.6 * sr));
    // Snare (from the drum loop, beat 2): its whole swell
    const auto loop = ts::backbeatLoop (sr, 124.0, 1);
    Buffer snare (1, (int) (0.3 * sr));
    snare.copyFrom (0, 0, loop, 0, (int) (60.0 / 124.0 * sr), snare.getNumSamples());
    const double ratioDb = 10.0 * std::log10 (wetEnergy (held, 1.2, 3.0) / wetEnergy (snare, -1.0, 0.3));
    INFO ("held note (sustain) vs snare: " << ratioDb << " dB");
    CHECK (ratioDb < -30.0);
}

//==============================================================================
TEST_CASE ("BW 10. UI data: samplesToNextHit announces the hits (< 5 ms error)", "[bw][ui]")
{
    const double sr = 48000.0, bpm = 124.0;
    auto p = makeProc (2, sr, 0, 0.8f);
    const int L = p->getLatencySamples();
    const auto in = ts::backbeatLoop (sr, bpm, 4);
    const int beat = (int) std::round (60.0 / bpm * sr);
    gk::OfflinePlayHead ph;
    ph.sampleRate = sr;
    ph.bpm = bpm;
    p->setPlayHead (&ph);
    Buffer io (in);
    io.setSize (2, in.getNumSamples() + L, true, true);
    juce::MidiBuffer midi;
    int checked = 0;
    double worstMs = 0.0;
    for (int pos = 0; pos < io.getNumSamples(); pos += 256)
    {
        const int n = juce::jmin (256, io.getNumSamples() - pos);
        ph.samplePosition = pos;
        Buffer view (io.getArrayOfWritePointers(), 2, pos, n);
        p->processBlock (view, midi);
        const int toNext = p->getBackwashDsp().getTelemetry().samplesToNextHit.load();
        if (toNext < 0)
            continue;
        // The kicks are on every beat: input hit k at k·beat is heard at k·beat + L
        const int heardAt = pos + n + toNext;
        const int k = (int) std::round ((double) (heardAt - L) / beat);
        if (k >= 0 && k < 16)
        {
            worstMs = juce::jmax (worstMs, std::abs ((double) (heardAt - (k * beat + L))) / sr * 1000.0);
            ++checked;
        }
    }
    p->setPlayHead (nullptr);
    INFO ("checked " << checked << ", worst error " << worstMs << " ms");
    CHECK (checked > 100);
    CHECK (worstMs < 5.0);
}

//==============================================================================
namespace
{
/** One bar of the backbeat loop, repeated: a perfectly periodic loop. */
Buffer tiledLoop (double sr, double bpm, int bars)
{
    const auto bar = ts::backbeatLoop (sr, bpm, 1);
    const int len = (int) std::round (4 * 60.0 / bpm * sr);
    Buffer out (2, len * bars);
    for (int k = 0; k < bars; ++k)
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, k * len, bar, ch, 0, juce::jmin (len, bar.getNumSamples()));
    return out;
}

double energy (const std::vector<float>& x, int from, int to)
{
    double e = 0.0;
    for (int i = juce::jmax (0, from); i < juce::jmin ((int) x.size(), to); ++i)
        e += (double) x[(size_t) i] * x[(size_t) i];
    return e;
}

std::unique_ptr<BackwashProcessor> makeLive (double sr, int preset, float amount, bool live, bool lock = false)
{
    auto p = std::make_unique<BackwashProcessor>();
    setLayout (*p, 2);
    p->setNonRealtime (true);
    setParam (p->getPresetParameter(), (float) preset);
    setParam (p->getAmountParameter(), amount);
    setParam (p->getLiveParameter(), live ? 1.0f : 0.0f);
    setParam (p->getLockParameter(), lock ? 1.0f : 0.0f);
    p->prepareToPlay (sr, 512);
    return p;
}
} // namespace

TEST_CASE ("BW 14. LIVE: zero latency, same swells as the 2 s mode on a loop", "[bw][live]")
{
    const double sr = 44100.0;
    for (double bpm : { 120.0, 124.0, 92.0 })
        for (int preset : { 0, 2, 4 })
        {
            const auto in = tiledLoop (sr, bpm, 7);
            const int L = (int) std::round (2.0 * sr);
            auto normal = makeLive (sr, preset, 0.8f, false);
            auto live = makeLive (sr, preset, 0.8f, true);
            CHECK (normal->getLatencySamples() == L);
            CHECK (live->getLatencySamples() == 0);
            CHECK (live->getBackwashDsp().getLatencySamples() == 0);
            const auto outN = runAt (*normal, in, sr, bpm, 512);
            const auto outL = runAt (*live, in, sr, bpm, 512);

            // wet: out - dry (dry delayed by L in the normal mode, as is in LIVE)
            std::vector<float> wetN ((size_t) in.getNumSamples()), wetL ((size_t) in.getNumSamples());
            for (int i = 0; i < in.getNumSamples(); ++i)
            {
                wetN[(size_t) i] = outN.getSample (0, i) - (i >= L ? in.getSample (0, i - L) : 0.0f);
                wetL[(size_t) i] = outL.getSample (0, i) - in.getSample (0, i);
            }
            // Same musical position: LIVE at t, normal at t + L. After the
            // first cycles (memory filled), they must match closely.
            const int bar = (int) std::round (4 * 60.0 / bpm * sr);
            const int from = 3 * bar, to = in.getNumSamples() - L - 1;
            double diff = 0.0, ref = 0.0, envDiff = 0.0, envRef = 0.0, selfDiff = 0.0;
            const int win = (int) (0.005 * sr);
            for (int t = from; t + win < to; t += win)
            {
                double eL = 0.0, eN = 0.0, eNext = 0.0;
                for (int k = t; k < t + win; ++k)
                {
                    // the normal mode one bar earlier: its own bar-to-bar variation
                    const float prev = wetN[(size_t) (k + L - bar)];
                    eNext += (double) prev * prev;
                    const double d = (double) wetL[(size_t) k] - wetN[(size_t) (k + L)];
                    diff += d * d;
                    ref += (double) wetN[(size_t) (k + L)] * wetN[(size_t) (k + L)];
                    eL += (double) wetL[(size_t) k] * wetL[(size_t) k];
                    eN += (double) wetN[(size_t) (k + L)] * wetN[(size_t) (k + L)];
                }
                envDiff += std::abs (eL - eN);
                selfDiff += std::abs (eNext - eN);
                envRef += eN;
            }
            const double selfErr = selfDiff / juce::jmax (1.0e-20, envRef);
            const double errDb = 10.0 * std::log10 (diff / juce::jmax (1.0e-20, ref));
            const double envErr = envDiff / juce::jmax (1.0e-20, envRef);
            INFO ("bpm " << bpm << " preset " << preset << " waveform error " << errDb << " dB, 5 ms envelope error " << envErr * 100.0
                         << " % (2 s mode against itself one bar earlier: " << selfErr * 100.0 << " %), wet energy " << ref);
            CHECK (ref > 1.0);
            // The swells have the same shape and land at the same place (5 ms
            // energy envelope), whatever the tempo. With SHIMMER, when the
            // octave grains are not locked to the bar, the 2 s mode itself
            // varies from bar to bar: LIVE must stay within that.
            CHECK (envErr < juce::jmax (0.15, 1.5 * selfErr));
            // When a bar is a whole number of samples (120 BPM at 44.1 kHz),
            // the two modes are identical to the sample (without SHIMMER, whose
            // grain phase is free)
            if (juce::exactlyEqual (bpm, 120.0) && preset != 4)
                CHECK (errDb < -60.0);
        }
}

TEST_CASE ("BW 15. LIVE: the memory is saved with the state, the first hits after reopening have their swell", "[bw][live]")
{
    const double sr = 48000.0, bpm = 120.0;
    const auto in = tiledLoop (sr, bpm, 2);
    auto a = makeLive (sr, 0, 0.8f, true);
    runAt (*a, in, sr, bpm, 512);
    juce::MemoryBlock state;
    a->getStateInformation (state);
    CHECK (state.getSize() > 100000); // one bar of audio inside

    // Reopened: state first, then prepare (like a host)
    auto b = std::make_unique<BackwashProcessor>();
    setLayout (*b, 2);
    b->setNonRealtime (true);
    b->setStateInformation (state.getData(), (int) state.getSize());
    b->prepareToPlay (sr, 512);
    CHECK (b->getLiveParameter().get());
    CHECK (b->getLatencySamples() == 0);
    auto fresh = makeLive (sr, 0, 0.8f, true);

    const auto first = tiledLoop (sr, bpm, 1);
    const auto outB = runAt (*b, first, sr, bpm, 512);
    const auto outF = runAt (*fresh, first, sr, bpm, 512);
    std::vector<float> wetB ((size_t) first.getNumSamples()), wetF ((size_t) first.getNumSamples());
    for (int i = 0; i < first.getNumSamples(); ++i)
    {
        wetB[(size_t) i] = outB.getSample (0, i) - first.getSample (0, i);
        wetF[(size_t) i] = outF.getSample (0, i) - first.getSample (0, i);
    }
    // The swell into the first snare (beat 2, 0.5 s): there with the memory
    const int snare = (int) (0.5 * sr);
    const double eB = energy (wetB, snare - (int) (0.25 * sr), snare), eF = energy (wetF, snare - (int) (0.25 * sr), snare);
    INFO ("with memory " << eB << ", without " << eF);
    CHECK (eB > 0.5);
    CHECK (eF < eB * 1.0e-3);

    // Stop / play keeps it too (no reset of the memory)
    b->reset();
    const auto again = runAt (*b, first, sr, bpm, 512);
    std::vector<float> wetA ((size_t) first.getNumSamples());
    for (int i = 0; i < first.getNumSamples(); ++i)
        wetA[(size_t) i] = again.getSample (0, i) - first.getSample (0, i);
    CHECK (energy (wetA, snare - (int) (0.25 * sr), snare) > 0.5 * eB);
}

TEST_CASE ("BW 16. LOCK: the swells keep coming when the music stops", "[bw][live]")
{
    const double sr = 44100.0, bpm = 120.0;
    const int bar = (int) std::round (2.0 * sr);
    for (bool lock : { false, true })
    {
        auto p = makeLive (sr, 0, 0.8f, true);
        auto loop = tiledLoop (sr, bpm, 6);
        for (int ch = 0; ch < 2; ++ch)
            loop.clear (ch, 2 * bar, 4 * bar); // the drums stop after 2 bars
        const auto out = runAt (*p, loop, sr, bpm, 512, [&] (int pos) {
            if (lock && pos >= 2 * bar - 512 && ! p->getLockParameter().get())
                setParam (p->getLockParameter(), 1.0f);
        });
        std::vector<float> wet ((size_t) loop.getNumSamples());
        for (int i = 0; i < loop.getNumSamples(); ++i)
            wet[(size_t) i] = out.getSample (0, i) - loop.getSample (0, i);
        const double late = energy (wet, 4 * bar, 6 * bar);
        INFO ("lock " << lock << ": wet energy in bars 5-6 " << late);
        if (lock)
            CHECK (late > 1.0);
        else
            CHECK (late < 1.0e-4);
    }
}

TEST_CASE ("BW 17. LIVE on / off while playing: latency follows, no NaN, no jump above 0 dBFS", "[bw][live]")
{
    const double sr = 48000.0, bpm = 124.0;
    auto p = makeLive (sr, 4, 1.0f, false);
    const auto in = tiledLoop (sr, bpm, 8);
    const int L = (int) std::round (2.0 * sr);
    std::vector<int> latencies;
    const auto out = runAt (*p, in, sr, bpm, 480, [&] (int pos) {
        if (pos == 480 * 300)
            setParam (p->getLiveParameter(), 1.0f);
        if (pos == 480 * 600)
            setParam (p->getLiveParameter(), 0.0f);
        latencies.push_back (p->getBackwashDsp().getLatencySamples());
    });
    CHECK (std::find (latencies.begin(), latencies.end(), 0) != latencies.end());
    CHECK (latencies.back() == L);
    float peak = 0.0f;
    bool finite = true;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            finite = finite && std::isfinite (out.getSample (ch, i));
            peak = juce::jmax (peak, std::abs (out.getSample (ch, i)));
        }
    CHECK (finite);
    CHECK (peak <= 1.0f);
}

TEST_CASE ("BW 18. Defaults: LIVE and LOCK on; LOCK on an empty memory records the first whole bar, then freezes", "[bw][live]")
{
    BackwashProcessor fresh;
    CHECK (fresh.getLiveParameter().get());
    CHECK (fresh.getLockParameter().get());
    CHECK (fresh.getSwellLengthParameter().getIndex() == 0);
    CHECK (fresh.getHitsParameter().getIndex() == 0);

    const double sr = 44100.0, bpm = 120.0;
    const int bar = (int) std::round (2.0 * sr);
    auto p = makeLive (sr, 0, 0.8f, true, true);
    auto loop = tiledLoop (sr, bpm, 6);
    for (int ch = 0; ch < 2; ++ch)
        loop.clear (ch, 3 * bar, 3 * bar); // the drums stop after 3 bars
    const auto out = runAt (*p, loop, sr, bpm, 512);
    CHECK (p->getBackwashDsp().getTelemetry().liveMemoryComplete.load());
    std::vector<float> wet ((size_t) loop.getNumSamples());
    for (int i = 0; i < loop.getNumSamples(); ++i)
        wet[(size_t) i] = out.getSample (0, i) - loop.getSample (0, i);
    const double during = energy (wet, bar, 3 * bar), after = energy (wet, 4 * bar, 6 * bar);
    INFO ("wet energy while playing " << during << ", over the silent bars " << after);
    CHECK (during > 1.0);
    CHECK (after > 0.5 * during); // the swells keep coming, about as strong
}

TEST_CASE ("BW 19. SWELL length: 1/16 .. 1 bar, at the host tempo", "[bw][timing]")
{
    const double sr = 48000.0, bpm = 120.0;
    const std::pair<int, double> cases[] { { 1, 0.125 }, { 2, 0.25 }, { 3, 0.5 }, { 4, 1.0 }, { 5, 1.95 } };
    for (const auto& [index, seconds] : cases)
    {
        auto p = makeProc (2, sr, 0, 0.8f, 0, 0);
        setParam (p->getSwellLengthParameter(), (float) index);
        Buffer in (2, 4096);
        in.clear();
        runAt (*p, in, sr, bpm, 512);
        const int swell = p->getBackwashDsp().getTelemetry().swellSamples.load();
        INFO ("choice " << index << ": " << swell << " samples");
        if (index == 5)
        {
            CHECK (swell <= (int) (2.0 * sr)); // 1 bar = 2 s at 120 BPM: clamped just below the lookahead
            CHECK (swell > (int) (1.9 * sr));
        }
        else
            CHECK (std::abs (swell - (int) std::round (seconds * sr)) <= 1);
    }
}

TEST_CASE ("BW 20. HITS: only the chosen beats get a swell", "[bw][timing]")
{
    const double sr = 44100.0, bpm = 120.0;
    const int bar = (int) std::round (2.0 * sr), beat = bar / 4;
    for (bool live : { false, true })
        for (int hits : { 0, 1, 3, 4 })
        {
            auto p = makeLive (sr, 2, 0.8f, live); // Clap Rewind: half-beat swells
            setParam (p->getHitsParameter(), (float) hits);
            const auto in = tiledLoop (sr, bpm, 6);
            const auto out = runAt (*p, in, sr, bpm, 512);
            const int L = live ? 0 : (int) std::round (2.0 * sr);
            std::vector<float> wet ((size_t) in.getNumSamples(), 0.0f);
            for (int i = L; i < in.getNumSamples(); ++i)
                wet[(size_t) (i - L)] = out.getSample (0, i) - in.getSample (0, i - L); // indexed by musical position
            // swell energy in the 1/4 beat before each beat, bars 3-4
            std::array<double, 4> e {};
            for (int b = 3; b < 5; ++b)
                for (int k = 0; k < 4; ++k)
                    e[(size_t) k] += energy (wet, b * bar + k * beat - beat / 4, b * bar + k * beat);
            INFO ((live ? "LIVE" : "2 s") << ", hits " << hits << ": " << e[0] << " " << e[1] << " " << e[2] << " " << e[3]);
            if (hits == 0 || hits == 1)
            {
                // ALL / 1 2 3 4: the kicks get a swell too (the leveller
                // brings them up), not only the claps
                CHECK (juce::jmin (e[0], e[2]) > 0.2 * juce::jmax (e[1], e[3]));
                CHECK (juce::jmin (e[1], e[3]) > 1.0);
            }
            else if (hits == 3)
            {
                CHECK (e[1] > 1.0);
                CHECK (e[3] > 1.0);
                CHECK (juce::jmax (e[0], e[2]) < 0.05 * juce::jmin (e[1], e[3]));
            }
            else
            {
                CHECK (e[3] > 1.0);
                CHECK (juce::jmax (e[0], e[1], e[2]) < 0.05 * e[3]);
            }
        }
}

TEST_CASE ("BW 21. SWELL changes keep applying in LIVE (no stuck IR)", "[bw][timing][live]")
{
    const double sr = 48000.0, bpm = 120.0;
    for (bool realtime : { false, true })
    {
        auto p = makeLive (sr, 0, 0.8f, true);
        p->setNonRealtime (! realtime);
        const auto in = tiledLoop (sr, bpm, 1);
        const std::pair<int, double> steps[] { { 4, 1.0 }, { 2, 0.25 }, { 5, 1.95 }, { 3, 0.5 }, { 1, 0.125 }, { 4, 1.0 } };
        for (const auto& [index, seconds] : steps)
        {
            setParam (p->getSwellLengthParameter(), (float) index);
            for (int k = 0; k < 6; ++k)
            {
                runAt (*p, in, sr, bpm, 512);
                if (realtime)
                    juce::Thread::sleep (50); // let the builder thread work
            }
            const int swell = p->getBackwashDsp().getTelemetry().swellSamples.load();
            INFO ((realtime ? "real time" : "offline") << ", choice " << index << ": " << swell << " samples");
            CHECK (std::abs (swell - (int) std::round (juce::jmin (seconds, 1.95) * sr)) <= (index == 5 ? (int) (0.05 * sr) : 1));
        }
    }
}

//==============================================================================
TEST_CASE ("BW 13. CPU: cost of the convolution, stereo 48 kHz", "[bw][cpu]")
{
    const double sr = 48000.0;
    for (int preset : { 0, 3, 4 })
    {
        auto p = makeProc (2, sr, preset, 1.0f, 1, preset == 4 ? 1 : 0);
        const auto in = ts::backbeatLoop (sr, 124.0, 10);
        Buffer io (in);
        juce::MidiBuffer midi;
        const auto start = juce::Time::getMillisecondCounterHiRes();
        for (int pos = 0; pos < io.getNumSamples(); pos += 256)
        {
            Buffer view (io.getArrayOfWritePointers(), 2, pos, juce::jmin (256, io.getNumSamples() - pos));
            p->processBlock (view, midi);
        }
        const double ms = juce::Time::getMillisecondCounterHiRes() - start;
        const double audioMs = 1000.0 * in.getNumSamples() / sr;
        WARN ("preset " << preset << ": " << juce::String (100.0 * ms / audioMs, 2) << " % of one core (" << ms << " ms for "
                        << audioMs << " ms of audio)");
        if (timingChecksEnforced())
            CHECK (ms < audioMs * 0.2);
    }
}





TEST_CASE ("BW 22. HITS in real time, with the defaults (LIVE + LOCK), changed after the memory was recorded", "[bw][timing][live]")
{
    const double sr = 44100.0, bpm = 120.0;
    const int bar = (int) std::round (2.0 * sr), beat = bar / 4;
    for (bool lock : { false, true })
    for (int hits : { 0, 2, 3, 4, 5 })
    {
        auto p = makeLive (sr, 2, 0.8f, true, lock); // Clap Rewind
        // the memory recorded with ALL first (as in a session), then HITS changed
        {
            p->setNonRealtime (std::getenv ("BW_OFFLINE") != nullptr);
            const auto warm = tiledLoop (sr, bpm, 2);
            for (int k = 0; k < 3; ++k)
            {
                runAt (*p, warm, sr, bpm, 512);
                juce::Thread::sleep (300);
            }
        }
        p->setNonRealtime (std::getenv ("BW_OFFLINE") != nullptr);
        setParam (p->getHitsParameter(), (float) hits);
        const auto in = tiledLoop (sr, bpm, 4);
        for (int k = 0; k < 6; ++k)
        {
            runAt (*p, in, sr, bpm, 512);
            juce::Thread::sleep (400); // the builder thread renders the swell
        }
        const auto out = runAt (*p, in, sr, bpm, 512);
        std::vector<float> wet ((size_t) in.getNumSamples(), 0.0f);
        for (int i = 0; i < in.getNumSamples(); ++i)
            wet[(size_t) i] = out.getSample (0, i) - in.getSample (0, i);
        std::array<double, 4> e {};
        for (int b = 0; b < 2; ++b)
            for (int k = 0; k < 4; ++k)
                e[(size_t) k] += energy (wet, b * bar + k * beat - beat / 4, b * bar + k * beat);
        INFO ((lock ? "LOCK, " : "") << "real time, hits " << hits << ": " << e[0] << " " << e[1] << " " << e[2] << " " << e[3]);
        if (hits == 0)
            CHECK (juce::jmin (e[1], e[3]) > 1.0);
        else if (hits == 2)
        {
            CHECK (e[0] > 1.0);
            CHECK (juce::jmax (e[1], e[2], e[3]) < 0.05 * e[0]);
        }
        else if (hits == 3)
        {
            CHECK (juce::jmin (e[1], e[3]) > 1.0);
            CHECK (juce::jmax (e[0], e[2]) < 0.05 * juce::jmin (e[1], e[3]));
        }
        else if (hits == 4)
        {
            CHECK (e[3] > 1.0);
            CHECK (juce::jmax (e[0], e[1], e[2]) < 0.05 * e[3]);
        }
        else
        {
            // 1 / 2 BARS: beat 1 of every other bar only — bar 2 (even) yes, bar 1 (odd) no
            const double even = energy (wet, 2 * bar - beat / 4, 2 * bar), odd = energy (wet, bar - beat / 4, bar);
            INFO ("1 / 2 BARS: before bar 2 " << even << ", before bar 1 " << odd);
            CHECK (even > 1.0);
            CHECK (odd < 0.05 * even);
            CHECK (juce::jmax (e[1], e[2], e[3]) < 0.05 * even);
        }
    }
}

//==============================================================================
// BOUNCE: a file dropped on Backwash comes back with its swells (offline, 2 s mode)

namespace
{
std::unique_ptr<BackwashProcessor> liveWith (int preset, float amount, int hits = 0)
{
    // The plugin as the user has it: LIVE + LOCK on (defaults)
    auto p = std::make_unique<BackwashProcessor>();
    setLayout (*p, 2);
    setParam (p->getPresetParameter(), (float) preset);
    setParam (p->getAmountParameter(), amount);
    setParam (p->getHitsParameter(), (float) hits);
    return p;
}

bw::bounce::Request requestAt (BackwashProcessor& live, double bpm)
{
    auto r = bw::bounce::requestFrom (live);
    r.bpm = bpm;
    return r;
}
} // namespace

TEST_CASE ("BW 23. BOUNCE: same as the 2 s mode, latency removed, whole bars of swell before the file", "[bw][bounce]")
{
    const double sr = 44100.0, bpm = 124.0;
    const auto in = ts::backbeatLoop (sr, bpm, 4);
    const double bar = 4.0 * 60.0 / bpm * sr;
    for (int preset : { 0, 4, 5 }) // Snare Swell, Big Inhale, Reverse Echo
    {
        auto live = liveWith (preset, 0.8f);
        const auto request = requestAt (*live, bpm);
        auto renderer = bw::bounce::makeRenderer (request);
        int bars = -1;
        const auto out = bw::bounce::renderBuffer (*renderer, request, in, sr, bars);
        INFO ("preset " << preset << ", bars " << bars);
        CHECK (renderer->getLatencySamples() == (int) std::round (2.0 * sr)); // the 2 s mode, although LIVE is on in the plugin
        REQUIRE (bars >= 1);
        const int pre = (int) std::llround (bars * bar);
        REQUIRE (out.getNumSamples() == pre + in.getNumSamples());

        // Reference: the plug-in in the 2 s mode, the file starting on a bar line
        const int maxBars = (int) std::ceil (2.0 * sr / bar);
        const int refPre = (int) std::llround (maxBars * bar), L = (int) std::round (2.0 * sr);
        auto ref = makeProc (2, sr, preset, 0.8f);
        const auto refOut = runAt (*ref, withSilence (in, refPre, L), sr, bpm, 512);
        double maxDiff = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < out.getNumSamples(); ++i)
                maxDiff = juce::jmax (maxDiff, (double) std::abs (out.getSample (ch, i) - refOut.getSample (ch, L + refPre - pre + i)));
        CHECK (maxDiff < 1.0e-5);

        // The swell of the first hit (beat 1 of the file) is in the bars before it
        double before = 0.0;
        for (int i = pre - (int) (bar / 4); i < pre; ++i)
            before += (double) out.getSample (0, i) * out.getSample (0, i);
        CHECK (before > 1.0e-3);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < out.getNumSamples(); ++i)
                REQUIRE (std::isfinite (out.getSample (ch, i)));
    }
}

TEST_CASE ("BW 24. BOUNCE: knob at 0 gives the file back, untouched", "[bw][bounce]")
{
    const double sr = 48000.0, bpm = 120.0;
    const auto in = ts::backbeatLoop (sr, bpm, 2);
    auto live = liveWith (0, 0.0f);
    const auto request = requestAt (*live, bpm);
    auto renderer = bw::bounce::makeRenderer (request);
    int bars = -1;
    const auto out = bw::bounce::renderBuffer (*renderer, request, in, sr, bars);
    CHECK (bars == 0);
    REQUIRE (out.getNumSamples() == in.getNumSamples());
    double maxDiff = 0.0;
    for (int i = 0; i < in.getNumSamples(); ++i)
        maxDiff = juce::jmax (maxDiff, (double) std::abs (out.getSample (0, i) - in.getSample (0, i)));
    CHECK (maxDiff < 1.0e-5);
}

TEST_CASE ("BW 25. BOUNCE: HITS and the tempo come from the plugin; no swell before beat 1, no bar added", "[bw][bounce]")
{
    const double sr = 44100.0;
    for (double bpm : { 90.0, 128.0 })
    {
        const auto in = ts::backbeatLoop (sr, bpm, 2);
        const double bar = 4.0 * 60.0 / bpm * sr, beat = bar / 4.0;
        auto live = liveWith (2, 0.8f, 3); // Clap Rewind, HITS 2 + 4
        const auto request = requestAt (*live, bpm);
        auto renderer = bw::bounce::makeRenderer (request);
        int bars = -1;
        const auto out = bw::bounce::renderBuffer (*renderer, request, in, sr, bars);
        INFO ("bpm " << bpm << ", bars " << bars);
        CHECK (bars == 0); // 2 + 4: beat 1 has no swell, the file comes back with its own start
        const int pre = (int) std::llround (bars * bar);
        // wet = out - dry, in the quarter beat before each beat of bar 2
        std::array<double, 4> e {};
        for (int k = 0; k < 4; ++k)
            for (int i = (int) (bar + k * beat - beat / 4); i < (int) (bar + k * beat); ++i)
            {
                const double w = out.getSample (0, pre + i) - in.getSample (0, i);
                e[(size_t) k] += w * w;
            }
        INFO (e[0] << " " << e[1] << " " << e[2] << " " << e[3]);
        CHECK (juce::jmin (e[1], e[3]) > 20.0 * juce::jmax (e[0], e[2]));
    }
}

TEST_CASE ("BW 26. WAV: the swells of the bar heard, as a loop equal to the 2 s mode's, written to a file", "[bw][bounce]")
{
    const double sr = 44100.0, bpm = 124.0;
    const int bar = (int) std::round (4.0 * 60.0 / bpm * sr), beat = bar / 4;
    // The plugin as the user has it (LIVE + LOCK): it hears a few bars
    auto live = liveWith (0, 0.8f);
    live->prepareToPlay (sr, 512);
    runAt (*live, ts::backbeatLoop (sr, bpm, 3), sr, bpm, 512);
    REQUIRE (live->getBackwashDsp().getTelemetry().liveMemoryComplete.load());
    const auto memory = live->getBackwashDsp().copyMemory();
    REQUIRE ((int) memory.size() == bar);

    const auto request = bw::bounce::requestFrom (*live);
    auto renderer = bw::bounce::makeRenderer (request);
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    const auto loop = bw::bounce::renderLoop (*renderer, request, memory, 4.0, sr);
    INFO ("render " << (juce::Time::getMillisecondCounterHiRes() - t0) << " ms");
    REQUIRE (loop.getNumSamples() == bar);
    REQUIRE (loop.getNumChannels() == 2);

    // Reference: the 2 s mode on the bar looped, steady state (bar 3), minus the dry
    Buffer tiled (2, 6 * bar);
    for (int k = 0; k < 6; ++k)
        for (int ch = 0; ch < 2; ++ch)
            tiled.copyFrom (ch, k * bar, memory.data(), bar);
    const int L = (int) std::round (2.0 * sr);
    auto ref = makeProc (2, sr, 0, 0.8f);
    const auto refOut = runAt (*ref, withSilence (tiled, 0, L), sr, bpm, 512);
    double maxDiff = 0.0, peak = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < bar; ++i)
        {
            const double w = refOut.getSample (ch, L + 3 * bar + i) - memory[(size_t) i];
            maxDiff = juce::jmax (maxDiff, std::abs (loop.getSample (ch, i) - w));
            peak = juce::jmax (peak, std::abs (w));
        }
    INFO ("max diff " << maxDiff << ", peak " << peak);
    CHECK (peak > 0.05);
    CHECK (maxDiff < 1.0e-4 * peak + 1.0e-6);

    // Swells before the claps (beats 2 and 4), and before beat 1 (from the bar before)
    auto e = [&] (int from, int to)
    {
        double sum = 0.0;
        for (int i = juce::jmax (0, from); i < to; ++i)
            sum += (double) loop.getSample (0, i) * loop.getSample (0, i);
        return sum;
    };
    CHECK (e (beat - beat / 4, beat) > 1.0e-2);
    CHECK (e (3 * beat - beat / 4, 3 * beat) > 1.0e-2);
    CHECK (e (bar - beat / 4, bar) > 1.0e-3);

    // The file
    const auto dir = juce::File::createTempFile ("bw_loop");
    auto lengthOf = [] (const juce::File& f, int& channels, double& rate)
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (new juce::FileInputStream (f), true));
        if (rd == nullptr)
            return (juce::int64) -1;
        channels = (int) rd->numChannels;
        rate = rd->sampleRate;
        return rd->lengthInSamples;
    };
    const auto first = bw::bounce::writeLoop (*live, dir);
    REQUIRE (first.existsAsFile());
    // the preset, tempo, length, HITS and SWELL in the name
    CHECK (first.getFileName() == "Backwash_Snare_Swell_124bpm_1bar_hits-all_swell-preset.wav");
    int channels = 0;
    double rate = 0.0;
    CHECK (lengthOf (first, channels, rate) == bar);
    CHECK (channels == 2);
    CHECK (juce::exactlyEqual (rate, sr));
    // Nothing changed (a drag let go outside the DAW, then again): the same file, no new one
    CHECK (bw::bounce::writeLoop (*live, dir) == first);
    CHECK (dir.getNumberOfChildFiles (juce::File::findFiles) == 1);
    // Something changed: a new file, never over the earlier one (it may be in a set)
    setParam (live->getHitsParameter(), 3.0f); // 2 + 4
    const auto second = bw::bounce::writeLoop (*live, dir);
    REQUIRE (second.existsAsFile());
    CHECK (second != first);
    CHECK (second.getFileName() == "Backwash_Snare_Swell_124bpm_1bar_hits-2and4_swell-preset.wav");
    setParam (live->getHitsParameter(), 0.0f);
    const auto third = bw::bounce::writeLoop (*live, dir); // back to the first settings, but the last export was another one
    CHECK (third != first);
    CHECK (third.getFileName().startsWith ("Backwash_Snare_Swell_124bpm_1bar_hits-all_swell-preset"));
    CHECK (first.existsAsFile());
    // 2 and 4 bars, swells + dry
    bw::bounce::Options two;
    two.bars = 2;
    const auto f2 = bw::bounce::writeLoop (*live, dir, two);
    CHECK (f2.getFileName() == "Backwash_Snare_Swell_124bpm_2bars_hits-all_swell-preset.wav");
    CHECK (lengthOf (f2, channels, rate) == 2 * bar);
    bw::bounce::Options fourDry;
    fourDry.bars = 4;
    fourDry.withDry = true;
    const auto f4 = bw::bounce::writeLoop (*live, dir, fourDry);
    CHECK (f4.getFileName() == "Backwash_Snare_Swell_124bpm_4bars_hits-all_swell-preset_dry.wav");
    CHECK (lengthOf (f4, channels, rate) == 4 * bar);
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (new juce::FileInputStream (f4), true));
        REQUIRE (rd != nullptr);
        Buffer b (2, 4 * bar);
        rd->read (&b, 0, 4 * bar, 0, true, true);
        double dryDiff = 0.0;
        for (int k = 0; k < 4; ++k) // every bar: the swells + the bar heard
            for (int i = 0; i < bar; ++i)
                dryDiff = juce::jmax (dryDiff, (double) std::abs (b.getSample (0, k * bar + i) - (loop.getSample (0, i) + memory[(size_t) i])));
        CHECK (dryDiff < 1.0e-6);
    }
    dir.deleteRecursively();

    // The folder cannot be made (a file is in the way): no file, nothing written
    const auto blocker = juce::File::createTempFile ("bw_blocker");
    REQUIRE (blocker.replaceWithText ("x"));
    CHECK_FALSE (bw::bounce::writeLoop (*live, blocker.getChildFile ("sub"), two).existsAsFile());
    blocker.deleteFile();

    // Nothing heard yet: no file
    auto fresh = liveWith (0, 0.8f);
    fresh->prepareToPlay (sr, 512);
    CHECK_FALSE (bw::bounce::writeLoop (*fresh, dir).existsAsFile());
}

//==============================================================================
// WAV chip fixes (2026-12-01)

namespace
{
/** The engine alone (no processor around it: no safety clip, no dry/wet
    mix), 2 s mode, on `loop` repeated: the swells of the last whole loop but
    one (wet = output - dry delayed by L). The clean reference. */
std::array<std::vector<float>, 2> engineSwells (const std::vector<float>& loop, int preset, float macro, double sr, double bpm, int hits = 0)
{
    bw::BackwashDsp dsp;
    dsp.setPresets (BackwashProcessor::loadBuiltInPresets());
    dsp.setNonRealtime (true);
    dsp.setPreset (preset);
    const bool switches[2] { false, false };
    dsp.setSwitches (switches, 2);
    const int choices[2] { 0, hits };
    dsp.setChoices (choices, 2);
    constexpr int block = 512;
    dsp.prepare (sr, block, 2);
    const int len = (int) loop.size(), L = dsp.getLatencySamples();
    const int cycles = (int) std::ceil (2.0 * sr / len) + 4;
    const int total = cycles * len + L;
    std::vector<float> zeros (block, 0.0f), amount (block, macro);
    const float* toggles[2] { zeros.data(), zeros.data() };
    Buffer buf (2, total);
    for (int i = 0; i < total; ++i)
        for (int ch = 0; ch < 2; ++ch)
            buf.setSample (ch, i, i < cycles * len ? loop[(size_t) (i % len)] : 0.0f);
    const Buffer in (buf);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        gk::BlockTiming t;
        t.bpm = bpm;
        t.beatsPerSample = bpm / 60.0 / sr;
        t.beatsAtStart = pos * t.beatsPerSample;
        t.beatsPerBar = 4.0;
        t.isPlaying = true;
        dsp.setToggleValues (toggles, 2);
        Buffer view (buf.getArrayOfWritePointers(), 2, pos, n);
        dsp.processWet (view, n, amount.data(), t);
    }
    std::array<std::vector<float>, 2> wet;
    const int from = (cycles - 2) * len; // (input time)
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < len; ++i)
            wet[(size_t) ch].push_back (buf.getSample (ch, L + from + i) - in.getSample (ch, from + i));
    return wet;
}

std::vector<float> heardBy (BackwashProcessor& live, const Buffer& music, double sr, double bpm)
{
    live.prepareToPlay (sr, 512);
    runAt (live, music, sr, bpm, 512);
    return live.getBackwashDsp().copyMemory();
}
} // namespace

TEST_CASE ("BW 27. WAV: a hot loop (over 0 dBFS) gives the clean swells, no clipped dry left in the file", "[bw][bounce]")
{
    const double sr = 44100.0, bpm = 124.0;
    const int bar = (int) std::round (4.0 * 60.0 / bpm * sr);
    auto live = liveWith (0, 0.8f);
    const auto memory = heardBy (*live, ts::backbeatLoop (sr, bpm, 3, 6.0f), sr, bpm); // peaks at +6 dBFS
    REQUIRE ((int) memory.size() == bar);
    float hot = 0.0f;
    for (auto v : memory)
        hot = juce::jmax (hot, std::abs (v));
    INFO ("memory peak " << hot);
    REQUIRE (hot > 1.2f);

    const auto request = bw::bounce::requestFrom (*live);
    auto renderer = bw::bounce::makeRenderer (request);
    const auto loop = bw::bounce::renderLoop (*renderer, request, memory, 4.0, sr);
    REQUIRE (loop.getNumSamples() == bar);
    const auto clean = engineSwells (memory, 0, live->macroFor (live->getAmountParameter().getValue()), sr, bpm);
    double maxDiff = 0.0, peak = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < bar; ++i)
        {
            maxDiff = juce::jmax (maxDiff, (double) std::abs (loop.getSample (ch, i) - clean[(size_t) ch][(size_t) i]));
            peak = juce::jmax (peak, (double) std::abs (clean[(size_t) ch][(size_t) i]));
        }
    INFO ("max diff " << maxDiff << ", swell peak " << peak);
    CHECK (peak > 0.05);
    CHECK (maxDiff < 1.0e-3 * peak); // (the clipped dry left ghost transients on every hit)

    // And at a normal level the same comparison holds (the renderer is the engine)
    auto soft = liveWith (0, 0.8f);
    const auto mem2 = heardBy (*soft, ts::backbeatLoop (sr, bpm, 3), sr, bpm);
    const auto req2 = bw::bounce::requestFrom (*soft);
    auto r2 = bw::bounce::makeRenderer (req2);
    const auto loop2 = bw::bounce::renderLoop (*r2, req2, mem2, 4.0, sr);
    const auto clean2 = engineSwells (mem2, 0, soft->macroFor (soft->getAmountParameter().getValue()), sr, bpm);
    double d2 = 0.0;
    for (int i = 0; i < bar; ++i)
        d2 = juce::jmax (d2, (double) std::abs (loop2.getSample (0, i) - clean2[0][(size_t) i]));
    CHECK (d2 < 1.0e-4);
}

TEST_CASE ("BW 28. LIVE memory: a new cycle length is re-tiled by musical position, not stretched", "[bw][live]")
{
    // remapByBeats: 1 bar -> 2 bars repeats the bar; 2 bars -> 1 keeps one whole bar of it
    {
        const int n = 1000;
        std::vector<float> one ((size_t) n), two ((size_t) (2 * n)), back ((size_t) n);
        for (int i = 0; i < n; ++i)
            one[(size_t) i] = (float) std::sin (0.05 * i) + (i == 250 ? 1.0f : 0.0f);
        bw::BackwashDsp::remapByBeats (one.data(), n, 4.0, two.data(), 2 * n, 8.0, 0.0);
        double d = 0.0;
        for (int i = 0; i < 2 * n; ++i)
            d = juce::jmax (d, (double) std::abs (two[(size_t) i] - one[(size_t) (i % n)]));
        CHECK (d < 1.0e-6);
        std::vector<float> ab ((size_t) (2 * n));
        for (int i = 0; i < 2 * n; ++i)
            ab[(size_t) i] = (float) i;
        bw::BackwashDsp::remapByBeats (ab.data(), 2 * n, 8.0, back.data(), n, 4.0, 4.0); // the second bar
        CHECK (back[0] == Catch::Approx ((float) n));
        CHECK (back[(size_t) n - 1] == Catch::Approx ((float) (2 * n - 1)));
        // same length in beats (a tempo change): by position in the cycle
        std::vector<float> slower ((size_t) (2 * n));
        bw::BackwashDsp::remapByBeats (one.data(), n, 4.0, slower.data(), 2 * n, 4.0, 0.0);
        CHECK (slower[500] == Catch::Approx (one[250]));
    }

    // In the plugin: HITS ALL -> 1 / 2 BARS with a bar in memory (LOCK on), and back
    const double sr = 44100.0, bpm = 124.0;
    const int bar = (int) std::round (4.0 * 60.0 / bpm * sr);
    auto live = liveWith (0, 0.8f);
    const auto memory = heardBy (*live, ts::backbeatLoop (sr, bpm, 3), sr, bpm);
    REQUIRE ((int) memory.size() == bar);
    setParam (live->getHitsParameter(), (float) bw::BackwashDsp::targetEveryTwoBars);
    Buffer quiet (2, 2048);
    quiet.clear();
    runAt (*live, quiet, sr, bpm, 512);
    const auto twoBars = live->getBackwashDsp().copyMemory();
    REQUIRE ((int) twoBars.size() == 2 * bar);
    CHECK (live->getBackwashDsp().getMemoryCycleBeats() == Catch::Approx (8.0));
    double d = 0.0;
    for (int i = 0; i < 2 * bar; ++i)
        d = juce::jmax (d, (double) std::abs (twoBars[(size_t) i] - memory[(size_t) (i % bar)]));
    INFO ("1 bar -> 2: max diff " << d);
    CHECK (d < 1.0e-6); // the bar twice, at its own speed (it was stretched over two: half speed, an octave down)
    setParam (live->getHitsParameter(), 0.0f);
    runAt (*live, quiet, sr, bpm, 512);
    const auto oneBar = live->getBackwashDsp().copyMemory();
    REQUIRE ((int) oneBar.size() == bar);
    d = 0.0;
    for (int i = 0; i < bar; ++i)
        d = juce::jmax (d, (double) std::abs (oneBar[(size_t) i] - memory[(size_t) i]));
    CHECK (d < 1.0e-6);
}

TEST_CASE ("BW 29. WAV: x/16 meters keep their bar length; a half-bar memory gives whole bars", "[bw][bounce]")
{
    const double sr = 44100.0;
    // 7/16 (1.75 quarter notes): the renderer's transport says 7/16, not 4/8
    {
        auto live = liveWith (0, 0.8f);
        auto request = bw::bounce::requestFrom (*live);
        request.bpm = 120.0;
        request.beatsPerBar = 1.75;
        auto renderer = bw::bounce::makeRenderer (request);
        int bars = 0;
        bw::bounce::renderBuffer (*renderer, request, ts::backbeatLoop (sr, 120.0, 1), sr, bars);
        CHECK (renderer->getBackwashDsp().getBeatsPerBar() == Catch::Approx (1.75));
        request.beatsPerBar = 2.5; // 5/8
        auto r2 = bw::bounce::makeRenderer (request);
        bw::bounce::renderBuffer (*r2, request, ts::backbeatLoop (sr, 120.0, 1), sr, bars);
        CHECK (r2->getBackwashDsp().getBeatsPerBar() == Catch::Approx (2.5));
    }
    // 25 BPM in 4/4: a bar is 9.6 s, the memory (8 s at most) holds half of it
    {
        const double bpm = 25.0;
        auto live = liveWith (0, 0.8f);
        heardBy (*live, ts::backbeatLoop (sr, bpm, 2), sr, bpm);
        REQUIRE (live->getBackwashDsp().getTelemetry().liveMemoryComplete.load());
        CHECK (live->getBackwashDsp().getMemoryCycleBeats() == Catch::Approx (2.0));
        const int half = (int) live->getBackwashDsp().copyMemory().size();
        const auto dir = juce::File::createTempFile ("bw_half");
        const auto f = bw::bounce::writeLoop (*live, dir);
        REQUIRE (f.existsAsFile());
        CHECK (f.getFileName().startsWith ("Backwash_Snare_Swell_25bpm_1bar_"));
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (new juce::FileInputStream (f), true));
        REQUIRE (rd != nullptr);
        CHECK (rd->lengthInSamples == 2 * half); // a whole bar: the half bar twice
        rd.reset();
        dir.deleteRecursively();
    }
    CHECK (bw::bounce::barsFor ({ 1, false }, 8.0, 4.0) == 2); // HITS 1 / 2 BARS: whole cycles
    CHECK (bw::bounce::barsFor ({ 4, false }, 8.0, 4.0) == 4);
    CHECK (bw::bounce::barsFor ({ 2, false }, 2.0, 4.0) == 2);
}

TEST_CASE ("BW 30. WAV: render time at 44.1 kHz / 124 BPM and 192 kHz / 60 BPM", "[bw][bounce][cpu]")
{
    for (auto [sr, bpm] : { std::pair { 44100.0, 124.0 }, std::pair { 192000.0, 60.0 } })
    {
        auto live = liveWith (0, 0.8f);
        heardBy (*live, ts::backbeatLoop (sr, bpm, 3), sr, bpm);
        REQUIRE (live->getBackwashDsp().getTelemetry().liveMemoryComplete.load());
        const auto dir = juce::File::createTempFile ("bw_time");
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto f = bw::bounce::writeLoop (*live, dir);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        const auto t1 = juce::Time::getMillisecondCounterHiRes();
        CHECK (bw::bounce::writeLoop (*live, dir) == f); // the same again: no render
        const double again = juce::Time::getMillisecondCounterHiRes() - t1;
        WARN ("WAV render at " << sr << " Hz, " << bpm << " BPM: " << ms << " ms (again: " << again << " ms)");
        CHECK (f.existsAsFile());
        // (shared CI runners: 54 ms seen once on Windows; the bound stays loose there)
        CHECK (again < (timingChecksEnforced() ? 50.0 : 500.0));
        if (timingChecksEnforced())
            CHECK (ms < (sr > 100000.0 ? 3000.0 : 400.0));
        dir.deleteRecursively();
    }
}

TEST_CASE ("BW 31. Listen again: with LOCK on, the next whole bar becomes the memory", "[bw][live]")
{
    const double sr = 44100.0, bpm = 124.0;
    const int bar = (int) std::round (4.0 * 60.0 / bpm * sr);
    auto live = liveWith (0, 0.8f);
    live->prepareToPlay (sr, 512);
    gk::OfflinePlayHead ph;
    ph.bpm = bpm;
    ph.sampleRate = sr;
    juce::MidiBuffer midi;
    juce::int64 clock = 0;
    auto play = [&] (const Buffer& b)
    {
        live->setPlayHead (&ph);
        Buffer out (b);
        for (int pos = 0; pos < out.getNumSamples(); pos += 512)
        {
            const int n = juce::jmin (512, out.getNumSamples() - pos);
            ph.samplePosition = clock + pos;
            Buffer view (out.getArrayOfWritePointers(), 2, pos, n);
            live->processBlock (view, midi);
        }
        clock += b.getNumSamples();
        live->setPlayHead (nullptr);
    };
    play (ts::backbeatLoop (sr, bpm, 3));
    const auto first = live->getBackwashDsp().copyMemory();
    REQUIRE ((int) first.size() == bar);
    // LOCK: other music does not change the memory...
    const auto other = ts::backbeatLoop (sr, bpm, 3, -12.0f);
    play (other);
    CHECK (live->getBackwashDsp().copyMemory() == first);
    // ...until "listen again": the chip waits for a new bar, then the new bar is the memory
    live->getBackwashDsp().requestRelisten();
    Buffer one (2, 512);
    one.clear();
    play (one);
    CHECK_FALSE (live->getBackwashDsp().getTelemetry().liveMemoryComplete.load());
    play (other);
    REQUIRE (live->getBackwashDsp().getTelemetry().liveMemoryComplete.load());
    const auto second = live->getBackwashDsp().copyMemory();
    REQUIRE ((int) second.size() == bar);
    // (by musical position: the new bar's peak, -12 dBFS, not the first one's -3 dBFS)
    auto peakOf = [] (const std::vector<float>& v)
    {
        float m = 0.0f;
        for (auto x : v)
            m = juce::jmax (m, std::abs (x));
        return m;
    };
    float otherPeak = 0.0f;
    for (int i = 0; i < other.getNumSamples(); ++i)
        otherPeak = juce::jmax (otherPeak, std::abs (0.5f * (other.getSample (0, i) + other.getSample (1, i))));
    INFO ("first " << peakOf (first) << ", other " << otherPeak << ", new memory " << peakOf (second));
    CHECK (peakOf (second) == Catch::Approx (otherPeak).epsilon (0.1));
    CHECK (peakOf (second) < 0.5f * peakOf (first));
    // and it is frozen again
    play (ts::backbeatLoop (sr, bpm, 2));
    CHECK (live->getBackwashDsp().copyMemory() == second);
}

TEST_CASE ("BW 32. The WAV folder is not created by asking for it", "[bw][bounce]")
{
    const auto f = bw::bounce::defaultFolder();
    const bool existed = f.isDirectory();
    bw::bounce::defaultFolder();
    CHECK (f.isDirectory() == existed);
}

//==============================================================================
TEST_CASE ("BW 33. EFFECT page FX: stable at full, the dry untouched, they change the swell", "[bw][livefx]")
{
    const double sr = 48000.0;
    const int L = (int) std::round (2.0 * sr);
    auto loop = ts::backbeatLoop (sr, 124.0, 6, 0.0f);
    loop.setSize (2, L + (int) (4.0 * sr), true, true);

    auto setAll = [] (BackwashProcessor& p, float v, int revType, int echoType, int driveType, bool onHit)
    {
        setParam (p.liveFx.pitch, 12.0f * v);
        setParam (p.liveFx.filter, v > 0.0f ? 0.6f : 0.0f);
        for (auto* x : { &p.liveFx.phone, &p.liveFx.drive, &p.liveFx.lofi, &p.liveFx.echo, &p.liveFx.reverb, &p.liveFx.ramp })
            setParam (*x, v);
        setParam (p.liveFx.reverbType, (float) revType);
        setParam (p.liveFx.echoType, (float) echoType);
        setParam (p.liveFx.driveType, (float) driveType);
        setParam (p.liveFx.onDrop, onHit ? 1.0f : 0.0f);
    };

    // every type at full: finite, under 0 dBFS
    for (int rt = 0; rt < 5; ++rt)
    {
        CAPTURE (rt);
        auto p = makeProc (2, sr, 0, 1.0f, 1, 1);
        setAll (*p, 1.0f, rt, rt % 3, (rt + 1) % 3, rt % 2 == 0);
        const auto out = runAt (*p, loop, sr, 124.0, 256);
        REQUIRE (allFinite (out));
        REQUIRE (out.getMagnitude (0, out.getNumSamples()) < 1.0f);
    }

    // amount 0: the FX only ever touch the swells, the output is the same as without them
    {
        auto plain = makeProc (2, sr, 0, 0.0f, 0, 0);
        const auto ref = runAt (*plain, loop, sr, 124.0, 256);
        auto p = makeProc (2, sr, 0, 0.0f, 0, 0);
        setAll (*p, 0.8f, 0, 0, 0, true);
        const auto out = runAt (*p, loop, sr, 124.0, 256);
        float maxDiff = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < out.getNumSamples(); ++i)
                maxDiff = juce::jmax (maxDiff, std::abs (out.getSample (ch, i) - ref.getSample (ch, i)));
        CHECK (maxDiff == 0.0f);
    }

    // with the FX, the swells sound different; RESET brings back the plain swells
    {
        auto plain = makeProc (2, sr, 0, 0.8f, 0, 0);
        const auto ref = runAt (*plain, loop, sr, 124.0, 256);
        auto p = makeProc (2, sr, 0, 0.8f, 0, 0);
        setParam (p->liveFx.echo, 0.6f);
        setParam (p->liveFx.filter, -0.5f);
        const auto fx = runAt (*p, loop, sr, 124.0, 256);
        double diff = 0.0, energy = 0.0;
        for (int i = L; i < ref.getNumSamples(); ++i)
        {
            diff += std::pow (fx.getSample (0, i) - ref.getSample (0, i), 2.0);
            energy += std::pow (ref.getSample (0, i), 2.0);
        }
        CHECK (diff > 0.01 * energy);
        p->liveFx.reset();
        CHECK (p->liveFx.settings().isNeutral());
    }

    // saved with the session
    {
        auto p = makeProc (2, sr, 0, 0.5f);
        setParam (p->liveFx.reverb, 0.7f);
        setParam (p->liveFx.echoType, 2.0f);
        juce::MemoryBlock state;
        p->getStateInformation (state);
        BackwashProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        CHECK (q.liveFx.reverb.get() == Catch::Approx (0.7f));
        CHECK (q.liveFx.echoType.getIndex() == 2);
    }
}

TEST_CASE ("BW 34. STUDIO page shown: the live swells are off, the dry stays", "[bw][livefx]")
{
    // (the output is the dry with the suite's level makeup: compared to the dry
    // scaled by the best gain, the swells would be the residue)
    const double sr = 48000.0;
    auto loop = ts::backbeatLoop (sr, 124.0, 6, 0.0f);
    loop.setSize (2, loop.getNumSamples() + (int) (4.0 * sr), true, true);
    auto dryOnly = makeProc (2, sr, 0, 0.0f, 1, 1);
    const auto ref = runAt (*dryOnly, loop, sr, 124.0, 256);
    auto residue = [&] (const Buffer& out)
    {
        const int from = (int) (2.2 * sr);
        double xy = 0.0, yy = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = from; i < out.getNumSamples(); ++i)
            {
                xy += (double) out.getSample (ch, i) * ref.getSample (ch, i);
                yy += (double) ref.getSample (ch, i) * ref.getSample (ch, i);
            }
        const float k = (float) (xy / juce::jmax (1.0e-12, yy));
        float worst = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = from; i < out.getNumSamples(); ++i)
                worst = juce::jmax (worst, std::abs (out.getSample (ch, i) - k * ref.getSample (ch, i)));
        return worst;
    };
    auto full = makeProc (2, sr, 0, 1.0f, 1, 1);
    const float withSwells = residue (runAt (*full, loop, sr, 124.0, 256));
    auto muted = makeProc (2, sr, 0, 1.0f, 1, 1);
    muted->getBackwashDsp().setStudioMute (true);
    setParam (muted->liveFx.reverb, 1.0f); // (the live FX are on the swells: off too)
    const float without = residue (runAt (*muted, loop, sr, 124.0, 256));
    INFO ("residue with swells " << withSwells << ", muted " << without);
    CHECK (withSwells > 0.05f);
    CHECK (without < 0.01f * withSwells);
}

TEST_CASE ("BW 36. STUDIO page: the swells stay off until EFFECT, window closed or not, LIVE or 2 s", "[bw][livefx]")
{
    // The page belongs to the plug-in, not to the window: hosts close (or
    // hide, destroying the editor) the plug-in window all the time - Live on
    // each track change, e.g. when a studio WAV is dropped on a new track.
    // STUDIO chosen -> only the dry is heard (LIVE on or off, LONG and
    // SHIMMER on, live FX on), until the EFFECT page is chosen again. A
    // session saved on STUDIO reopens that way; the offline SWELL renderer,
    // made from that same state, keeps its swells.
    const double sr = 48000.0;
    auto loop = ts::backbeatLoop (sr, 124.0, 8, 0.0f);
    loop.setSize (2, loop.getNumSamples() + (int) (4.0 * sr), true, true);
    auto make = [&] (bool live, float amount)
    {
        auto p = std::make_unique<BackwashProcessor>();
        setLayout (*p, 2);
        p->setNonRealtime (true);
        setParam (p->getPresetParameter(), 0.0f);
        setParam (p->getLongParameter(), 1.0f);
        setParam (p->getShimmerParameter(), 1.0f);
        setParam (p->getAmountParameter(), amount);
        setParam (p->getLiveParameter(), live ? 1.0f : 0.0f);
        setParam (p->getLockParameter(), 0.0f);
        setParam (p->liveFx.reverb, 1.0f);
        setParam (p->liveFx.echo, 0.6f);
        p->prepareToPlay (sr, 256);
        return p;
    };
    for (const bool live : { true, false })
    {
        CAPTURE (live);
        auto dryOnly = make (live, 0.0f);
        const auto ref = runAt (*dryOnly, loop, sr, 124.0, 256);
        // worst deviation from the dry (scaled by the best gain: the suite's
        // level makeup) between two times
        auto residue = [&] (const Buffer& out, double fromSeconds, double toSeconds)
        {
            const int from = (int) (fromSeconds * sr), to = juce::jmin (out.getNumSamples(), (int) (toSeconds * sr));
            double xy = 0.0, yy = 0.0;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = from; i < to; ++i)
                {
                    xy += (double) out.getSample (ch, i) * ref.getSample (ch, i);
                    yy += (double) ref.getSample (ch, i) * ref.getSample (ch, i);
                }
            const float k = (float) (xy / juce::jmax (1.0e-12, yy));
            float worst = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = from; i < to; ++i)
                    worst = juce::jmax (worst, std::abs (out.getSample (ch, i) - k * ref.getSample (ch, i)));
            return worst;
        };
        const double end = (double) loop.getNumSamples() / sr;
        auto full = make (live, 1.0f);
        const float withSwells = residue (runAt (*full, loop, sr, 124.0, 256), 2.2, end);
        CHECK (withSwells > 0.05f);

        // STUDIO chosen, the window closed (editor destroyed), reopened (on
        // STUDIO), then EFFECT chosen
        auto p = make (live, 1.0f);
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            auto* e = dynamic_cast<bw::BackwashEditor*> (ed.get());
            REQUIRE (e != nullptr);
            auto at = [&] (double seconds) { return (int) (seconds * sr) / 256 * 256; }; // (on a block start)
            const int toStudio = at (4.0), closed = at (7.0), reopened = at (10.0), toEffect = at (12.0);
            const auto out = runAt (*p, loop, sr, 124.0, 256, [&] (int pos) {
                if (pos == toStudio)
                    e->showPage (1);
                if (pos == closed)
                {
                    ed.reset();
                    e = nullptr;
                }
                if (pos == reopened)
                {
                    ed.reset (p->createEditor());
                    e = dynamic_cast<bw::BackwashEditor*> (ed.get());
                }
                if (pos == toEffect && e != nullptr)
                    e->showPage (0);
            });
            const float onStudio = residue (out, 4.2, 6.9);
            const float windowClosed = residue (out, 7.0, 9.9);
            const float reopenedOnStudio = residue (out, 10.1, 11.9);
            const float backOnEffect = residue (out, 12.2, end);
            INFO ("with swells " << withSwells << ", STUDIO " << onStudio << ", window closed " << windowClosed
                                 << ", reopened " << reopenedOnStudio << ", back on EFFECT " << backOnEffect);
            CHECK (onStudio < 0.01f * withSwells);
            CHECK (windowClosed < 0.01f * withSwells);
            CHECK (reopenedOnStudio < 0.01f * withSwells);
            CHECK (backOnEffect > 0.05f);
        }

        // a session saved on the STUDIO page reopens without the swells (no
        // editor needed)...
        p->editorPage.store (1);
        juce::MemoryBlock state;
        p->getStateInformation (state);
        {
            auto q = make (live, 1.0f);
            q->setStateInformation (state.getData(), (int) state.getSize());
            REQUIRE (q->editorPage.load() == 1);
            const float restored = residue (runAt (*q, loop, sr, 124.0, 256), 2.2, end);
            INFO ("session restored on STUDIO " << restored);
            CHECK (restored < 0.01f * withSwells);
        }
        // ...but the offline SWELL renderer made from it keeps its swells
        if (! live)
        {
            bw::bounce::Request request;
            request.state = state;
            request.bpm = 124.0;
            request.beatsPerBar = 4.0;
            auto renderer = bw::bounce::makeRenderer (request);
            renderer->prepareToPlay (sr, 256);
            const float rendered = residue (runAt (*renderer, loop, sr, 124.0, 256), 2.2, end);
            INFO ("offline renderer " << rendered);
            CHECK (rendered > 0.05f);
        }
    }
}

TEST_CASE ("BW 35. EFFECT presets set the live FX; a restored session keeps its own", "[bw][livefx]")
{
    auto p = makeProc (2, 48000.0, 0, 0.5f);
    const auto& presets = p->getConfig().presets;
    const int dub = presets.indexOf ("Tape Dub"), snare = presets.indexOf ("Snare Swell");
    REQUIRE (dub >= 0);
    REQUIRE (snare >= 0);
    p->setCurrentProgram (dub);
    CHECK (std::abs (p->liveFx.echo.get() - 0.45f) < 0.01f);
    CHECK (p->liveFx.echoType.getCurrentChoiceName() == "TAPE");
    CHECK (p->liveFx.echoGrid.getCurrentChoiceName() == "1/8D");
    CHECK (p->liveFx.onDrop.get());
    // a preset without FX: neutral
    p->setCurrentProgram (snare);
    CHECK (p->liveFx.echo.get() == 0.0f);
    CHECK (p->liveFx.drive.get() == 0.0f);
    CHECK (! p->liveFx.onDrop.get());
    // every FX preset: its FX on, stable at full
    for (int i = 0; i < presets.size(); ++i)
        if (presets[i].json.hasProperty ("liveFx"))
        {
            CAPTURE (presets[i].name);
            auto q = makeProc (2, 48000.0, 0, 1.0f);
            q->setCurrentProgram (i);
            CHECK (! q->liveFx.settings().isNeutral());
            auto loop = ts::backbeatLoop (48000.0, 124.0, 6, 0.0f);
            loop.setSize (2, loop.getNumSamples() + 4 * 48000, true, true);
            const auto out = runAt (*q, loop, 48000.0, 124.0, 256);
            CHECK (allFinite (out));
            CHECK (out.getMagnitude (0, out.getNumSamples()) < 1.0f);
        }
    // the session: Tape Dub with the echo turned down; restored, the echo stays down
    p->setCurrentProgram (dub);
    setParam (p->liveFx.echo, 0.1f);
    juce::MemoryBlock mb;
    p->getStateInformation (mb);
    auto r = makeProc (2, 48000.0, 0, 0.5f);
    r->setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (r->getConfig().presets[r->getCurrentProgram()].name == "Tape Dub");
    CHECK (std::abs (r->liveFx.echo.get() - 0.1f) < 0.01f);
    CHECK (r->liveFx.echoType.getCurrentChoiceName() == "TAPE");
}
