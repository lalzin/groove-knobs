// Spotlight, step 1 (skeleton + dynamics: gain staging, HPF, leveler,
// de-esser, FET compressor): numerical stability at every rate and block
// size, bit-exact bypass and 0 %, reported latency, leveling that does not
// depend on the input level, a de-esser that follows the "s" and stays
// split-band, no allocation in processBlock, every bus layout.
#include "SpotlightProcessor.h"
#include "ui/EqCurve.h"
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

double toneLevel (const float* x, int n, double sr, double hz);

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
    // the latency is the oversampler's: its phase delay in the voice band
    // (1 kHz) is the reported value, at 2x and 4x, at every rate
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (bool hq : { false, true })
        {
            sp::Saturator s;
            const int n = 8192;
            s.prepare (sr, n);
            s.setHighQuality (hq);
            s.setTargets ({ 1.0f, 0.0f, sp::params::tube }, 0, n);
            Buffer b (1, n);
            for (int i = 0; i < n; ++i)
                b.setSample (0, i, 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * i / sr));
            const Buffer in (b);
            s.process (b, 1, n);
            auto phase = [sr] (const float* x, int len) {
                double re = 0.0, im = 0.0;
                for (int i = 0; i < len; ++i)
                {
                    const double ph = 2.0 * juce::MathConstants<double>::pi * 1000.0 * i / sr;
                    re += x[i] * std::cos (ph);
                    im += x[i] * std::sin (ph);
                }
                return std::atan2 (im, re);
            };
            const int skip = 2048;
            double d = phase (b.getReadPointer (0) + skip, n - skip) - phase (in.getReadPointer (0) + skip, n - skip);
            while (d < 0.0) d += 2.0 * juce::MathConstants<double>::pi;
            const double delay = d / (2.0 * juce::MathConstants<double>::pi * 1000.0 / sr);
            INFO ((hq ? "4x" : "2x") << " at " << sr << " Hz: phase delay " << delay << " samples, reported " << s.getLatencySamples());
            CHECK (std::abs (delay - s.getLatencySamples()) < 0.6);
        }

    // the plugin reports its engine's latency, and just above 0 percent (dry /
    // wet crossfade) the two paths are aligned: no comb filtering
    auto p = makeProc (sr48, 0.02f);
    CHECK (p->getLatencySamples() == p->getSpotlightEngine().getLatencySamples());
    for (double hz : { 1000.0, 5000.0 })
    {
        const int len = 24000;
        Buffer in = gk::testsignals::sine (2, len, sr48, hz, 0.1f);
        const auto out = run (*p, in, 2, { 256 });
        const double gainDb = 20.0 * std::log10 (toneLevel (out.getReadPointer (0) + 12000, 12000, sr48, hz) / 0.1);
        INFO (hz << " Hz in the crossfade zone: " << gainDb << " dB");
        CHECK (std::abs (gainDb) < 1.0);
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

namespace
{
/** Amplitude (linear) of the component at `hz` (single-bin DFT, Hann window). */
double toneLevel (const float* x, int n, double sr, double hz)
{
    double re = 0.0, im = 0.0, wsum = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / (n - 1));
        const double ph = 2.0 * juce::MathConstants<double>::pi * hz * i / sr;
        re += w * x[i] * std::cos (ph);
        im += w * x[i] * std::sin (ph);
        wsum += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / wsum;
}

double thdPercent (int character, float drive)
{
    const double sr = 48000.0, f0 = 250.0;
    const int n = 9600; // 50 cycles
    std::vector<float> y ((size_t) n);
    for (int i = 0; i < n; ++i)
        y[(size_t) i] = sp::Saturator::shape (0.14f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * f0 * i / sr), drive, character);
    const double fund = toneLevel (y.data(), n, sr, f0);
    double h = 0.0;
    for (int k = 2; k <= 9; ++k)
        h += std::pow (toneLevel (y.data(), n, sr, f0 * k), 2.0);
    return 100.0 * std::sqrt (h) / fund;
}
} // namespace

TEST_CASE ("SP 10. Saturation: gentle at 50 percent, more at 100, small-signal level kept", "[sp][saturation]")
{
    for (int c = 0; c < sp::params::numCharacters; ++c)
    {
        const float d50 = 1.0f + 3.0f * std::pow (0.5f, 1.5f), d100 = 4.0f;
        const double t50 = thdPercent (c, d50), t100 = thdPercent (c, d100);
        INFO ("character " << c << ": THD " << t50 << " % at 50 percent, " << t100 << " % at 100 percent");
        CHECK (t50 > 0.1);
        CHECK (t50 < 2.0);
        CHECK (t100 > t50);
        CHECK (t100 < 8.0);
        // slope 1 around zero: a tiny signal comes out at the same level
        CHECK (sp::Saturator::shape (1.0e-4f, d100, c) == Catch::Approx (1.0e-4f).epsilon (0.01));
    }
}

TEST_CASE ("SP 11. Oversampling keeps the aliasing down", "[sp][saturation]")
{
    // a 9 kHz sine driven hard: its 5th harmonic (45 kHz) would fold back to 3 kHz
    const double sr = 48000.0;
    const int n = 16384;
    for (bool hq : { false, true })
    {
        sp::Saturator s;
        s.prepare (sr, n);
        s.setHighQuality (hq);
        Buffer b (1, n);
        for (int i = 0; i < n; ++i)
            b.setSample (0, i, 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 9000.0 * i / sr));
        s.setTargets ({ 4.0f, 1.0f, sp::params::console }, 0, n);
        s.setTargets ({ 4.0f, 1.0f, sp::params::console }, 0, n);
        s.process (b, 1, n);
        const float* y = b.getReadPointer (0) + 2048;
        const double fund = toneLevel (y, n - 2048, sr, 9000.0);
        const double alias = toneLevel (y, n - 2048, sr, 3000.0);
        const double naiveAlias = [&] {
            std::vector<float> z ((size_t) (n - 2048));
            for (int i = 0; i < n - 2048; ++i)
                z[(size_t) i] = sp::Saturator::shape (0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 9000.0 * (i + 2048) / sr), 4.0f, sp::params::console);
            return toneLevel (z.data(), n - 2048, sr, 3000.0);
        }();
        const double db = 20.0 * std::log10 (alias / fund), naiveDb = 20.0 * std::log10 (naiveAlias / fund);
        INFO ((hq ? "4x" : "2x") << ": alias at 3 kHz " << db << " dB under the tone (without oversampling: " << naiveDb << " dB)");
        // a 9 kHz sine at -6 dBFS fully clipped is the worst case: 2x keeps it
        // under -50 dB, HQ (4x) under -70 dB
        CHECK (db < (hq ? -70.0 : -50.0));
        CHECK (db < naiveDb - 20.0);
    }
}

TEST_CASE ("SP 12. Tone EQ: the gains asked for, and 0 dB is the identity", "[sp][eq]")
{
    const double sr = 48000.0;
    auto response = [sr] (const sp::ToneEQ::Targets& t, double hz) {
        sp::ToneEQ eq;
        eq.prepare (sr);
        eq.setTargets (t);
        const int n = 24000;
        Buffer b (1, n);
        for (int i = 0; i < n; ++i)
            b.setSample (0, i, 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr));
        float* p[1] { b.getWritePointer (0) };
        eq.process (p, 1, n);
        return 20.0 * std::log10 (toneLevel (b.getReadPointer (0) + 4800, n - 4800, sr, hz) / 0.1);
    };
    sp::ToneEQ::Targets t;
    t.bodyDb = 2.0f;
    t.presenceDb = 4.0f;
    t.airDb = 5.0f;
    CHECK (response (t, 60.0) == Catch::Approx (2.0).margin (0.4));
    CHECK (response (t, 3200.0) == Catch::Approx (4.0).margin (0.6));
    CHECK (response (t, 18000.0) == Catch::Approx (5.0).margin (0.6));
    CHECK (std::abs (response (t, 800.0)) < 1.2);

    sp::ToneEQ flat;
    flat.prepare (sr);
    flat.setTargets ({});
    Buffer noise = gk::testsignals::whiteNoise (1, 4096, 0.5f);
    Buffer copy (noise);
    float* p[1] { copy.getWritePointer (0) };
    flat.process (p, 1, 4096);
    for (int i = 0; i < 4096; ++i)
        REQUIRE (juce::exactlyEqual (copy.getSample (0, i), noise.getSample (0, i)));
}

TEST_CASE ("SP 13. HQ: the latency changes and is reported", "[sp][latency]")
{
    auto p = makeProc (sr48, 0.6f);
    const int lat2 = p->getLatencySamples();
    setParam (p->getSwitchParameter (sp::params::hq), 1.0f);
    Buffer warm (2, 4800);
    warm.clear();
    run (*p, warm, 2, { 480 });
    // (the host is told on the message thread; the engine's own value is the truth here)
    const int lat4 = p->getSpotlightEngine().getLatencySamples();
    INFO ("latency 2x " << lat2 << ", 4x " << lat4);
    CHECK (lat4 >= lat2);

    CHECK (lat4 == p->getSpotlightEngine().getMaxLatencySamples());
    // the dry path follows: no comb filtering in the crossfade zone at 4x either
    setParam (p->getAmountParameter(), 0.02f);
    p->snapToTargets();
    for (double hz : { 1000.0, 5000.0 })
    {
        Buffer in = gk::testsignals::sine (2, 24000, sr48, hz, 0.1f);
        const auto out = run (*p, in, 2, { 256 });
        const double gainDb = 20.0 * std::log10 (toneLevel (out.getReadPointer (0) + 12000, 12000, sr48, hz) / 0.1);
        INFO (hz << " Hz at 4x in the crossfade zone: " << gainDb << " dB");
        CHECK (std::abs (gainDb) < 1.0);
    }
}

TEST_CASE ("SP 14. A preset sets the knobs and the fine settings; a saved state keeps its own", "[sp][presets]")
{
    SpotlightProcessor p;
    REQUIRE (p.getPresets().size() >= 12);
    auto plain = [&] (int k) { auto& q = p.getKnobParameter (k); return q.convertFrom0to1 (q.getValue()); };
    int telephone = -1;
    for (int i = 0; i < p.getPresets().size(); ++i)
        if (p.getPresets()[i].name == "Telephone")
            telephone = i;
    REQUIRE (telephone >= 0);
    setParam (p.getKnobParameter (sp::params::output), -6.0f);
    setParam (p.getPresetParameter(), (float) telephone);
    CHECK (plain (sp::params::lowCut) == Catch::Approx (300.0f).margin (1.0f));
    CHECK (plain (sp::params::airDb) == Catch::Approx (-6.0f).margin (0.01f));
    CHECK (p.getChoiceParameter (sp::params::character).getIndex() == sp::params::console);
    CHECK (plain (sp::params::output) == Catch::Approx (-6.0f).margin (0.01f)); // the player's level stays

    // back to the first preset: what it does not set goes back to the default
    setParam (p.getPresetParameter(), 0.0f);
    CHECK (plain (sp::params::lowCut) == Catch::Approx (0.0f).margin (0.01f));
    CHECK (plain (sp::params::airDb) == Catch::Approx (0.0f).margin (0.01f));

    // a session: Telephone, then BODY moved by hand; reloading keeps BODY
    setParam (p.getPresetParameter(), (float) telephone);
    setParam (p.getKnobParameter (sp::params::bodyDb), 3.0f);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    SpotlightProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    auto& b = q.getKnobParameter (sp::params::bodyDb);
    CHECK (b.convertFrom0to1 (b.getValue()) == Catch::Approx (3.0f).margin (0.01f));
}

TEST_CASE ("SP 15. LISTEN plays only what the de-esser takes away", "[sp][deesser]")
{
    auto p = makeProc (sr48, 1.0f);
    setParam (p->getSwitchParameter (sp::params::listen), 1.0f);
    // a held vowel (no "s"): nothing taken away
    const auto onVowels = run (*p, gk::testsignals::sine (2, 96000, sr48, 300.0, 0.25f), 2, { 512 });
    auto ess = vowelWithEss (sr48, 2.0, 6500.0f);
    p->reset();
    const auto onEss = run (*p, ess, 2, { 512 });
    const float vowelRms = onVowels.getRMSLevel (0, 48000, 48000);
    const float essRms = onEss.getRMSLevel (0, 0, onEss.getNumSamples());
    INFO ("LISTEN: vowels " << juce::Decibels::gainToDecibels (vowelRms) << " dB, with an s " << juce::Decibels::gainToDecibels (essRms) << " dB");
    CHECK (essRms > 30.0f * vowelRms);
    CHECK (essRms < ess.getRMSLevel (0, 0, ess.getNumSamples()));
}

TEST_CASE ("SP 16. S FREQ: the cut stays where it is set", "[sp][deesser]")
{
    auto p = makeProc (sr48, 1.0f);
    setParam (p->getKnobParameter (sp::params::deessFreq), 9000.0f);
    run (*p, vowelWithEss (sr48, 2.0, 5000.0f), 2, { 512 });
    const float hz = p->getTelemetry().deessHz.load();
    INFO ("cut at " << hz << " Hz for an s at 5 kHz, S FREQ 9 kHz");
    CHECK (hz == Catch::Approx (9000.0f).margin (200.0f));
}

TEST_CASE ("SP 17. The EQ curve on screen is the EQ heard", "[sp][eq]")
{
    sp::ToneEQ::Targets t;
    t.bodyHz = 180.0f;
    t.bodyDb = 3.0f;
    t.presenceHz = 2500.0f;
    t.presenceDb = -4.0f;
    t.airHz = 14000.0f;
    t.airDb = 5.0f;
    for (double hz : { 60.0, 180.0, 700.0, 2500.0, 8000.0, 16000.0 })
    {
        sp::ToneEQ eq;
        eq.prepare (sr48);
        eq.setTargets (t);
        const int n = 24000;
        Buffer b (1, n);
        for (int i = 0; i < n; ++i)
            b.setSample (0, i, 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr48));
        float* ptr[1] { b.getWritePointer (0) };
        eq.process (ptr, 1, n);
        const double heard = 20.0 * std::log10 (toneLevel (b.getReadPointer (0) + 4800, n - 4800, sr48, hz) / 0.1);
        const double shown = sp::EqCurve::responseDb (t, 20.0f, (float) hz, sr48);
        INFO (hz << " Hz: heard " << heard << " dB, shown " << shown << " dB");
        CHECK (std::abs (heard - shown) < 0.1);
    }
}

TEST_CASE ("SP 18. Limiter: never over the ceiling, its delay is the reported one", "[sp][limiter]")
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        sp::Limiter lim;
        lim.prepare (sr);
        const int L = lim.getLatencySamples();
        // an impulse comes out L samples later, at the ceiling
        const int n = 4096;
        Buffer b (2, n);
        b.clear();
        b.setSample (0, 1000, 4.0f);
        b.setSample (1, 1000, -2.0f);
        float* p[2] { b.getWritePointer (0), b.getWritePointer (1) };
        lim.process (p, 2, n);
        int at = 0;
        for (int i = 0; i < n; ++i)
            if (std::abs (b.getSample (0, i)) > std::abs (b.getSample (0, at)))
                at = i;
        CHECK (at - 1000 == L);
        CHECK (std::abs (b.getSample (0, at)) <= juce::Decibels::decibelsToGain (sp::Limiter::ceilingDb) + 1.0e-5f);
        CHECK (b.getSample (1, at) == Catch::Approx (-0.5f * b.getSample (0, at)).margin (1.0e-5)); // stereo-linked

        // loud noise and bursts in odd block sizes: never over
        lim.reset();
        gk::testsignals::Rng rng (11);
        const int len = (int) sr;
        Buffer x (2, len);
        for (int i = 0; i < len; ++i)
        {
            const float burst = (i / 2000) % 3 == 0 ? 6.0f : 0.5f;
            x.setSample (0, i, burst * rng.bipolar());
            x.setSample (1, i, burst * rng.bipolar());
        }
        float worst = 0.0f;
        for (int pos = 0, k = 0; pos < len; ++k)
        {
            const int m = juce::jmin (len - pos, 1 + (k * 37) % 300);
            float* q[2] { x.getWritePointer (0) + pos, x.getWritePointer (1) + pos };
            lim.process (q, 2, m);
            pos += m;
        }
        for (int c = 0; c < 2; ++c)
            worst = juce::jmax (worst, x.getMagnitude (c, 0, len));
        INFO (sr << " Hz: loudest sample " << juce::Decibels::gainToDecibels (worst) << " dBFS");
        CHECK (juce::Decibels::gainToDecibels (worst) <= sp::Limiter::ceilingDb + 0.01f);
    }
}

TEST_CASE ("SP 19. Auto level: every preset comes out as loud as it went in", "[sp][level]")
{
    const Buffer phrase = gk::testsignals::vocalPhrase (sr48, 120.0, 6, -6.0f);
    Buffer in (2, phrase.getNumSamples());
    for (int c = 0; c < 2; ++c)
        in.copyFrom (c, 0, phrase, 0, 0, phrase.getNumSamples());
    auto loud = [] (const Buffer& b, int from)
    {
        // the same weighting as the auto level, on the last bars
        sp::SvfCoeffs hp = sp::SvfCoeffs::highpass (60.0, sr48, 0.7071), sh = sp::SvfCoeffs::highShelf (1500.0, sr48, 0.7071, 4.0f);
        sp::SvfState a, s;
        double e = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float y = s.process (a.process (b.getSample (0, i), hp), sh);
            if (i >= from)
                e += (double) y * y;
        }
        return 10.0 * std::log10 (e / (b.getNumSamples() - from) + 1.0e-20);
    };
    const int from = phrase.getNumSamples() / 2;
    const double inDb = loud (in, from);
    const int presetCount = SpotlightProcessor().getPresets().size();
    for (int preset = 0; preset < presetCount; ++preset)
        for (float amount : { 0.5f, 1.0f })
        {
            auto p = makeProc (sr48, amount, preset);
            const auto out = run (*p, in, 2, { 512 });
            const double diff = loud (out, from) - inDb;
            INFO ("preset " << preset << " at " << amount * 100.0f << " %: " << diff << " dB, auto level "
                            << p->getTelemetry().autoGainDb.load() << " dB, limiter " << p->getTelemetry().limiterDb.load() << " dB");
            CHECK (std::abs (diff) < 1.5);
        }
}

// ---------------------------------------------------------------------------
// Step 4: doubler and ambience (plate + tempo-synced echo, ducked by the voice)

namespace
{
/** A held voice-like tone (220 Hz + harmonics) at about the chain's nominal
    level, `on` seconds sung then `off` seconds of silence, repeated. */
std::vector<float> phrasesAndGaps (double sr, double seconds, double on, double off)
{
    std::vector<float> x ((size_t) (seconds * sr), 0.0f);
    const double period = on + off;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        if (std::fmod (t, period) >= on)
            continue;
        float v = 0.0f;
        for (int h = 1; h <= 6; ++h)
            v += (float) (std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * h * t) / h);
        x[i] = 0.1f * v;
    }
    return x;
}

float rmsDbOf (const float* x, int start, int end)
{
    double s = 0.0;
    for (int i = start; i < end; ++i)
        s += (double) x[i] * x[i];
    return (float) (10.0 * std::log10 (s / juce::jmax (1, end - start) + 1.0e-20));
}

/** Level (dB) of the mono sum in third-octave bands, 160 Hz to 8 kHz. */
std::vector<float> bandLevels (const Buffer& b, int from)
{
    std::vector<float> levels;
    for (double hz = 160.0; hz <= 8000.0; hz *= std::pow (2.0, 1.0 / 3.0))
    {
        const auto c = sp::SvfCoeffs::bandpass (hz, sr48, 4.3);
        sp::SvfState s1, s2;
        double e = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float m = b.getNumChannels() > 1 ? 0.5f * (b.getSample (0, i) + b.getSample (1, i)) : b.getSample (0, i);
            const float y = s2.process (s1.process (m, c), c);
            if (i >= from)
                e += (double) y * y;
        }
        levels.push_back ((float) (10.0 * std::log10 (e / (b.getNumSamples() - from) + 1.0e-20)));
    }
    return levels;
}

struct FixedTempo final : juce::AudioPlayHead
{
    double bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setIsPlaying (true);
        p.setPpqPosition (0.0);
        return p;
    }
};
} // namespace

TEST_CASE ("SP 30. Doubler: the copies almost vanish in mono, the voice is not comb-filtered", "[sp][doubler]")
{
    // the stage alone: the copies' mono sum against their level on each side
    {
        sp::Doubler d;
        d.prepare (sr48);
        d.setTargets ({ 0.5f, 12.0f });
        const Buffer phrase = gk::testsignals::vocalPhrase (sr48, 120.0, 4, -12.0f);
        const int n = phrase.getNumSamples();
        std::vector<float> l ((size_t) n), r ((size_t) n), m ((size_t) n);
        d.render (phrase.getReadPointer (0), l.data(), r.data(), n);
        for (int i = 0; i < n; ++i)
            m[(size_t) i] = 0.5f * (l[(size_t) i] + r[(size_t) i]);
        const float side = 0.5f * (rmsDbOf (l.data(), n / 4, n) + rmsDbOf (r.data(), n / 4, n));
        const float mono = rmsDbOf (m.data(), n / 4, n);
        const float voice = rmsDbOf (phrase.getReadPointer (0), n / 4, n);
        INFO ("copies: " << side - voice << " dB on each side, mono sum " << mono - voice << " dB (re the voice), "
                         << mono - side << " dB under the stereo level");
        CHECK (side - voice > -12.0f);   // they are there in stereo
        CHECK (mono - side < -12.0f);    // and almost gone in mono
        CHECK (std::all_of (m.begin(), m.end(), [] (float v) { return std::isfinite (v); }));
    }

    // the plugin: DOUBLE 100 % hardly changes the mono sum's spectrum, but widens the stereo
    const Buffer noise = gk::testsignals::whiteNoise (2, (int) (8.0 * sr48), 0.25f, 3);
    Buffer in (2, noise.getNumSamples());
    for (int c = 0; c < 2; ++c)
        in.copyFrom (c, 0, noise, 0, 0, noise.getNumSamples()); // a centred (mono) voice
    auto render = [&] (float dbl, Layout layout)
    {
        auto p = makeProc (sr48, 1.0f, 0, 512, layout);
        setParam (p->getKnobParameter (sp::params::doubler), dbl);
        setParam (p->getKnobParameter (sp::params::space), 0.0f);
        p->snapToTargets();
        return run (*p, in, layout == Layout::mono ? 1 : 2, { 512 });
    };
    // (the last 3 s: the auto level has settled; with the copies counted in
    // the stereo level, it turns the whole a little down: a flat shift, not a comb)
    const int from = in.getNumSamples() - (int) (3.0 * sr48);
    for (auto layout : { Layout::stereo, Layout::mono })
    {
        const auto dry = bandLevels (render (0.0f, layout), from);
        const auto wet = bandLevels (render (1.0f, layout), from);
        float mean = 0.0f, ripple = 0.0f;
        for (size_t k = 0; k < dry.size(); ++k)
            mean += (wet[k] - dry[k]) / (float) dry.size();
        for (size_t k = 0; k < dry.size(); ++k)
            ripple = juce::jmax (ripple, std::abs (wet[k] - dry[k] - mean));
        INFO ((layout == Layout::mono ? "mono output" : "stereo output, mono sum") << " with DOUBLE 100 %: level " << mean
                                                                                  << " dB, third-octave ripple +-" << ripple << " dB");
        CHECK (ripple < 1.0f);
        CHECK (std::abs (mean) < 2.0f);
    }
    const auto wide = render (1.0f, Layout::stereo), narrow = render (0.0f, Layout::stereo);
    auto sideDb = [from] (const Buffer& b) {
        double s = 0.0;
        for (int i = from; i < b.getNumSamples(); ++i)
            s += std::pow (0.5 * (b.getSample (0, i) - b.getSample (1, i)), 2.0);
        return 10.0 * std::log10 (s / (b.getNumSamples() - from) + 1.0e-20);
    };
    INFO ("side signal: " << sideDb (narrow) << " dB without, " << sideDb (wide) << " dB with DOUBLE 100 %");
    CHECK (sideDb (wide) - sideDb (narrow) > 20.0);
}

TEST_CASE ("SP 31. The echo follows the host tempo (1/8 at 120 BPM = 250 ms)", "[sp][ambience]")
{
    struct Case { double bpm; int division; double ms; };
    for (const auto& c : { Case { 120.0, sp::params::eighth, 250.0 }, Case { 100.0, sp::params::quarter, 600.0 },
                           Case { 120.0, sp::params::dottedQuarter, 750.0 }, Case { 0.0, sp::params::quarter, 500.0 } })
    {
        sp::Ambience a;
        a.prepare (sr48);
        a.setTempo (c.bpm);
        sp::Ambience::Targets t;
        t.plate = 0.0f;
        t.echo = 1.0f;
        t.duck = 0.0f;
        t.beats = sp::params::delayBeats[c.division];
        a.setTargets (t);
        const int n = (int) (1.2 * sr48);
        std::vector<float> x ((size_t) n, 0.0f), l ((size_t) n), r ((size_t) n);
        x[100] = 1.0f;
        a.process (x.data(), l.data(), r.data(), n);
        int at = 0;
        for (int i = 0; i < n; ++i)
            if (std::abs (l[(size_t) i]) > std::abs (l[(size_t) at]))
                at = i;
        const double ms = 1000.0 * (at - 100) / sr48;
        INFO (c.bpm << " BPM, division " << c.division << ": first echo after " << ms << " ms (expected " << c.ms << ")");
        CHECK (std::abs (ms - c.ms) < 0.5);
    }

    // through the plugin: the engine reads the host's tempo
    auto p = makeProc (sr48, 0.8f);
    FixedTempo head;
    head.bpm = 90.0;
    p->setPlayHead (&head);
    setParam (p->getKnobParameter (sp::params::delayDiv), (float) sp::params::eighth);
    const Buffer in = gk::testsignals::vocalPhrase (sr48, 90.0, 1);
    run (*p, in, 2, { 512 });
    INFO ("echo at 90 BPM, 1/8: " << p->getSpotlightEngine().getAmbience().getDelaySeconds() * 1000.0f << " ms");
    CHECK (p->getSpotlightEngine().getAmbience().getDelaySeconds() == Catch::Approx (60.0 / 90.0 * 0.5).margin (1.0e-4));
    p->setPlayHead (nullptr);
}

TEST_CASE ("SP 32. Ducking: the ambience dips while the voice sings and comes back in the gaps", "[sp][ambience]")
{
    const double on = 0.6, off = 1.2;
    const auto x = phrasesAndGaps (sr48, 4 * (on + off), on, off);
    const int n = (int) x.size();
    auto render = [&] (float duck)
    {
        sp::Ambience a;
        a.prepare (sr48);
        a.setTempo (120.0);
        a.setTargets ({ 0.45f, 0.3f, 1.2f, duck, 1.0f });
        std::vector<float> l ((size_t) n), r ((size_t) n);
        a.process (x.data(), l.data(), r.data(), n);
        return l;
    };
    const auto ducked = render (sp::params::knobDefaults[sp::params::duck]), open = render (0.0f);
    // the last phrase: its second half (sung), then the end of its gap
    const double t0 = 3 * (on + off);
    auto span = [&] (double a, double b) { return std::pair<int, int> ((int) ((t0 + a) * sr48), (int) ((t0 + b) * sr48)); };
    const auto sung = span (0.3, on), gap = span (on + 0.2, on + 0.7), gapEnd = span (on + 0.8, on + off);
    auto dip = [&] (std::pair<int, int> s) { return rmsDbOf (ducked.data(), s.first, s.second) - rmsDbOf (open.data(), s.first, s.second); };
    const float sungLevel = rmsDbOf (ducked.data(), sung.first, sung.second), gapLevel = rmsDbOf (ducked.data(), gap.first, gap.second);
    INFO ("DUCK 50 %: the return is " << dip (sung) << " dB while the voice sings, " << dip (gap) << " dB 0.2 to 0.7 s into the gap, "
          << dip (gapEnd) << " dB at its end; ducked return " << sungLevel << " dB sung, " << gapLevel << " dB in the gap");
    CHECK (dip (sung) < -7.0f);
    CHECK (dip (gap) > -4.0f);
    CHECK (dip (gapEnd) > -1.0f);
    CHECK (gapLevel > sungLevel);
    CHECK (n > 0);
}

TEST_CASE ("SP 33. Doubler and ambience: stable, no denormal, the tail dies out within the reported tail", "[sp][ambience][stability]")
{
    SpotlightProcessor probe;
    INFO ("reported tail " << probe.getTailLengthSeconds() << " s");
    CHECK (probe.getTailLengthSeconds() == Catch::Approx (sp::Ambience::tailSeconds()));
    CHECK (probe.getTailLengthSeconds() >= sp::params::decayMaxSeconds);

    for (double sr : { 44100.0, 96000.0 })
    {
        const Buffer phrase = gk::testsignals::vocalPhrase (sr, 120.0, 1, -1.0f);
        const int len = phrase.getNumSamples() + (int) ((sp::Ambience::tailSeconds() + 0.5) * sr);
        Buffer in (2, len);
        in.clear();
        for (int c = 0; c < 2; ++c)
            in.copyFrom (c, 0, phrase, c, 0, phrase.getNumSamples());
        auto p = makeProc (sr, 1.0f, 0, 512);
        setParam (p->getKnobParameter (sp::params::doubler), 1.0f);
        setParam (p->getKnobParameter (sp::params::space), 1.0f);
        setParam (p->getKnobParameter (sp::params::decay), sp::params::decayMaxSeconds);
        setParam (p->getKnobParameter (sp::params::echoTrim), sp::params::trimMax);
        setParam (p->getKnobParameter (sp::params::delayDiv), (float) sp::params::dottedQuarter);
        p->snapToTargets();
        const auto out = run (*p, in, 2, { 17, 512, 3 });
        CHECK (allFinite (out));
        CHECK_FALSE (hasDenormals (out));
        const int tailEnd = len, tailStart = len - (int) (0.25 * sr);
        const float end = juce::jmax (rmsDb (out, 0, tailStart, tailEnd), rmsDb (out, 1, tailStart, tailEnd));
        const float sung = rmsDb (out, 0, 0, phrase.getNumSamples());
        INFO (sr << " Hz: sung " << sung << " dB, " << sp::Ambience::tailSeconds() << " s after the voice " << end << " dB");
        CHECK (end < sung - 60.0f);
    }
}
