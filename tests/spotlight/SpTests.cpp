// Spotlight, step 1 (skeleton + dynamics: gain staging, HPF, leveler,
// de-esser, FET compressor): numerical stability at every rate and block
// size, bit-exact bypass and 0 %, reported latency, leveling that does not
// depend on the input level, a de-esser that follows the "s" and stays
// split-band, no allocation in processBlock, every bus layout.
#include "SpotlightProcessor.h"
#include "GkTestUtils.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace gktest;
using sp::SpotlightProcessor;

namespace
{
thread_local bool countAllocations = false;
std::atomic<int> allocations { 0 };
} // namespace
void* operator new (std::size_t n)
{
    if (countAllocations)
        ++allocations;
    if (void* p = std::malloc (n == 0 ? 1 : n))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
constexpr double sr48 = 48000.0;
constexpr int numPresets = 6;

enum class Layout { mono, stereo, monoToStereo };

void setBusLayout (juce::AudioProcessor& proc, Layout l)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (l == Layout::stereo ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::mono());
    layout.outputBuses.add (l == Layout::mono ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
    REQUIRE (proc.setBusesLayout (layout));
}

std::unique_ptr<SpotlightProcessor> makeProc (double sr, float amount, int preset = 0, int block = 512, Layout layout = Layout::stereo)
{
    auto p = std::make_unique<SpotlightProcessor>();
    setBusLayout (*p, layout);
    setParam (p->getPresetParameter(), (float) preset);
    setParam (p->getAmountParameter(), amount);
    p->prepareToPlay (sr, block);
    p->snapToTargets();
    return p;
}

Buffer run (juce::AudioProcessor& proc, const Buffer& in, int outChannels, const std::vector<int>& blocks,
            std::function<void (int)> beforeBlock = {})
{
    Buffer io (outChannels, in.getNumSamples());
    io.clear();
    for (int ch = 0; ch < juce::jmin (in.getNumChannels(), outChannels); ++ch)
        io.copyFrom (ch, 0, in, ch, 0, in.getNumSamples());
    juce::MidiBuffer midi;
    size_t k = 0;
    for (int pos = 0; pos < io.getNumSamples();)
    {
        const int n = juce::jmin (blocks[k++ % blocks.size()], io.getNumSamples() - pos);
        if (beforeBlock)
            beforeBlock (pos);
        Buffer view (io.getArrayOfWritePointers(), io.getNumChannels(), pos, n);
        proc.processBlock (view, midi);
        pos += n;
    }
    return io;
}

bool hasDenormals (const Buffer& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (std::fpclassify (b.getSample (c, i)) == FP_SUBNORMAL)
                return true;
    return false;
}

Buffer scaled (Buffer b, float gainDb)
{
    b.applyGain (juce::Decibels::decibelsToGain (gainDb));
    return b;
}

float rmsDb (const Buffer& b, int ch, int start, int end)
{
    double s = 0.0;
    for (int i = start; i < end; ++i)
        s += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return (float) (10.0 * std::log10 (s / juce::jmax (1, end - start) + 1.0e-20));
}

/** A held vowel-like tone (220 Hz + harmonics) with "s" bursts: band-passed
    noise at `sHz`, 80 ms, every 400 ms. */
Buffer vowelWithEss (double sr, double seconds, float sHz, std::uint32_t seed = 5)
{
    const int n = (int) (seconds * sr);
    Buffer b (1, n);
    gk::testsignals::Rng rng (seed);
    auto bp = sp::SvfCoeffs::bandpass (sHz, sr, 4.0);
    sp::SvfState st;
    const int period = (int) (0.4 * sr), burst = (int) (0.08 * sr);
    for (int i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;
        float v = 0.0f;
        for (int h = 1; h <= 8; ++h)
            v += (float) (std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * h * t) / h);
        v *= 0.08f;
        const float noise = st.process (rng.bipolar(), bp);
        const bool inBurst = (i % period) < burst;
        b.setSample (0, i, v + (inBurst ? 0.9f * noise : 0.0f));
    }
    return b;
}
} // namespace

TEST_CASE ("SP 1. No NaN, Inf or denormal at every rate and block size", "[sp][stability]")
{
    for (double sr : { 44100.0, 96000.0, 192000.0 })
    {
        const int len = (int) (0.6 * sr);
        std::vector<Buffer> signals;
        signals.push_back (gk::testsignals::whiteNoise (2, len, 0.9f));
        signals.push_back (gk::testsignals::sine (2, len, sr, 220.0, 0.9f));
        signals.push_back (gk::testsignals::impulses (2, len, (int) (0.1 * sr), 1.0f));
        Buffer silence (2, len);
        silence.clear();
        signals.push_back (silence);
        for (const auto& blocks : std::vector<std::vector<int>> { { 1 }, { 17, 512, 3 }, { 4096 } })
            for (float amount : { 0.5f, 1.0f })
                for (const auto& in : signals)
                {
                    auto p = makeProc (sr, amount, 0, 4096);
                    const auto out = run (*p, in, 2, blocks);
                    CHECK (allFinite (out));
                    CHECK_FALSE (hasDenormals (out));
                }
    }
}

TEST_CASE ("SP 2. Bypass and 0 percent are bit-exact", "[sp][transparent]")
{
    const Buffer in = gk::testsignals::vocalPhrase (sr48, 120.0, 2);
    {
        auto p = makeProc (sr48, 0.0f);
        const auto out = run (*p, in, 2, { 512 });
        const int lat = p->getLatencySamples();
        for (int c = 0; c < 2; ++c)
            for (int i = lat; i < in.getNumSamples(); ++i)
                REQUIRE (juce::exactlyEqual (out.getSample (c, i), in.getSample (c, i - lat)));
    }
    {
        auto p = makeProc (sr48, 1.0f);
        setParam (p->getBypassParameterObject(), 1.0f);
        p->snapToTargets();
        const auto out = run (*p, in, 2, { 512 });
        const int lat = p->getLatencySamples();
        for (int c = 0; c < 2; ++c)
            for (int i = lat; i < in.getNumSamples(); ++i)
                REQUIRE (juce::exactlyEqual (out.getSample (c, i), in.getSample (c, i - lat)));
    }
}

TEST_CASE ("SP 3. Reported latency matches the measured latency", "[sp][latency]")
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        auto p = makeProc (sr, 0.6f);
        const int len = (int) sr;
        Buffer in (2, len);
        in.clear();
        const int at = len / 2;
        in.setSample (0, at, 0.5f);
        in.setSample (1, at, 0.5f);
        const auto out = run (*p, in, 2, { 256 });
        int peakAt = 0;
        float peak = 0.0f;
        for (int i = 0; i < len; ++i)
            if (std::abs (out.getSample (0, i)) > peak)
            {
                peak = std::abs (out.getSample (0, i));
                peakAt = i;
            }
        CHECK (peakAt - at == p->getLatencySamples());
    }
}

TEST_CASE ("SP 4. The same knob levels a soft and a loud voice the same way", "[sp][adaptive]")
{
    const Buffer phrase = gk::testsignals::vocalPhrase (sr48, 110.0, 4, -3.0f);
    auto averageReduction = [&] (float gainDb) {
        auto p = makeProc (sr48, 0.5f);
        const Buffer in = scaled (phrase, gainDb);
        double sum = 0.0;
        int count = 0;
        const int half = in.getNumSamples() / 2;
        run (*p, in, 2, { 512 }, [&] (int pos) {
            if (pos > half)
            {
                sum += p->getTelemetry().levelerDb.load();
                ++count;
            }
        });
        return (float) (sum / juce::jmax (1, count));
    };
    const float soft = averageReduction (-24.0f);
    const float loud = averageReduction (-4.0f);
    INFO ("leveler reduction, soft " << soft << " dB, loud " << loud << " dB");
    CHECK (soft > 1.0f);
    CHECK (soft < 6.0f);
    CHECK (std::abs (soft - loud) < 1.0f);
}

TEST_CASE ("SP 5. The de-esser follows the frequency of the s", "[sp][deesser]")
{
    for (float sHz : { 5000.0f, 8500.0f })
    {
        sp::DeEsser d;
        d.prepare (sr48);
        d.setTargets ({ 8.0f, 0.5f });
        Buffer x = vowelWithEss (sr48, 2.0, sHz);
        float* ch[1] { x.getWritePointer (0) };
        float maxGr = 0.0f;
        for (int pos = 0; pos < x.getNumSamples(); pos += 64)
        {
            float* p[1] { ch[0] + pos };
            d.process (p, 1, juce::jmin (64, x.getNumSamples() - pos));
            maxGr = juce::jmax (maxGr, d.getReductionDb());
        }
        INFO ("s at " << sHz << " Hz, tracked " << d.getFrequencyHz() << " Hz, max cut " << maxGr << " dB");
        CHECK (d.getFrequencyHz() == Catch::Approx (sHz).epsilon (0.15));
        CHECK (maxGr > 3.0f);
    }
}

TEST_CASE ("SP 6. The de-esser is split-band: the voice band is untouched", "[sp][deesser]")
{
    sp::DeEsser d;
    d.prepare (sr48);
    d.setTargets ({ 8.0f, 0.5f });
    const Buffer in = vowelWithEss (sr48, 2.0, 7000.0f);
    Buffer x (in);
    float* p[1] { x.getWritePointer (0) };
    d.process (p, 1, x.getNumSamples());

    // compare below 1.5 kHz and above 5 kHz, during the bursts (second half)
    auto band = [] (const Buffer& b, bool high) {
        Buffer y (b);
        auto c = high ? sp::SvfCoeffs::highpass (5000.0, sr48, 0.7071) : sp::SvfCoeffs::lowpass (1500.0, sr48, 0.7071);
        sp::SvfState s1, s2;
        for (int i = 0; i < y.getNumSamples(); ++i)
            y.setSample (0, i, s2.process (s1.process (y.getSample (0, i), c), c));
        return y;
    };
    const int start = x.getNumSamples() / 2, end = x.getNumSamples();
    const float lowIn = rmsDb (band (in, false), 0, start, end), lowOut = rmsDb (band (x, false), 0, start, end);
    const float highIn = rmsDb (band (in, true), 0, start, end), highOut = rmsDb (band (x, true), 0, start, end);
    INFO ("low band " << lowIn << " -> " << lowOut << " dB, high band " << highIn << " -> " << highOut << " dB");
    CHECK (std::abs (lowOut - lowIn) < 0.25f);
    CHECK (highIn - highOut > 2.0f);
}

TEST_CASE ("SP 7. No allocation in processBlock", "[sp][alloc]")
{
    auto p = makeProc (sr48, 0.8f);
    Buffer in = gk::testsignals::vocalPhrase (sr48, 120.0, 1);
    juce::MidiBuffer midi;
    run (*p, in, 2, { 512 });
    allocations = 0;
    countAllocations = true;
    for (int k = 0; k < 40; ++k)
    {
        Buffer view (in.getArrayOfWritePointers(), 2, 0, 512);
        p->processBlock (view, midi);
    }
    countAllocations = false;
    CHECK (allocations.load() == 0);
}

TEST_CASE ("SP 8. Mono, stereo and mono to stereo, every preset", "[sp][layout]")
{
    const Buffer phrase = gk::testsignals::vocalPhrase (sr48, 120.0, 1);
    for (auto layout : { Layout::mono, Layout::stereo, Layout::monoToStereo })
        for (int preset = 0; preset < numPresets; ++preset)
        {
            auto p = makeProc (sr48, 0.75f, preset, 512, layout);
            const int outCh = layout == Layout::mono ? 1 : 2;
            const auto out = run (*p, phrase, outCh, { 512 });
            CHECK (allFinite (out));
            CHECK (rmsDb (out, 0, 0, out.getNumSamples()) > -60.0f);
        }
}

TEST_CASE ("SP 9. CPU: under 3 percent of a core at 48 kHz", "[sp][cpu]")
{
    auto p = makeProc (sr48, 1.0f);
    const Buffer phrase = gk::testsignals::vocalPhrase (sr48, 120.0, 4);
    run (*p, phrase, 2, { 512 }); // warm-up
    const auto t0 = std::chrono::steady_clock::now();
    run (*p, phrase, 2, { 512 });
    const double seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    const double load = 100.0 * seconds / ((double) phrase.getNumSamples() / sr48);
    INFO ("CPU " << load << " % of one core (stereo, 48 kHz, SPOTLIGHT 100 %)");
    if (timingChecksEnforced())
        CHECK (load < 3.0);
}
