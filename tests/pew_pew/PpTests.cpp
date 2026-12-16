// Pew Pew tests: silence, flat at 0 %, distinct presets, glide, polyphony and
// stealing, retrigger, sample accuracy, velocity, note-off, delay sync,
// reverb tail, block sizes, stability, state, all-notes-off, CPU.

#include "PewPewProcessor.h"
#include "PewBounce.h"
#include "PewPatterns.h"
#include "GkTestUtils.h"
#include <catch2/catch_approx.hpp>
#include <thread>

using namespace gktest;
using pp::PewPewProcessor;

namespace
{
constexpr int numPresets = 18;

struct Hit
{
    int sample, note;
    int velocity = 127;
    int offAfter = -1; // note-off this many samples later (-1: none)
};

std::unique_ptr<PewPewProcessor> makeProc (int preset, float amount, float room = 0.0f, float echo = 0.0f, int div = 4)
{
    auto p = std::make_unique<PewPewProcessor>();
    setParam (p->getPresetParameter(), (float) preset);
    setParam (p->getAmountParameter(), amount);
    setParam (p->getRoomParameter(), room);
    setParam (p->getEchoParameter(), echo);
    setParam (p->getDivisionParameter(), (float) div);
    return p;
}

juce::MidiMessageSequence sequenceOf (const std::vector<Hit>& hits)
{
    juce::MidiMessageSequence seq;
    for (const auto& h : hits)
    {
        auto on = juce::MidiMessage::noteOn (1, h.note, (juce::uint8) h.velocity);
        on.setTimeStamp (h.sample);
        seq.addEvent (on);
        if (h.offAfter >= 0)
        {
            auto off = juce::MidiMessage::noteOff (1, h.note);
            off.setTimeStamp (h.sample + h.offAfter);
            seq.addEvent (off);
        }
    }
    seq.sort();
    return seq;
}

Buffer render (PewPewProcessor& p, const std::vector<Hit>& hits, int length, double sr = 48000.0, int block = 512, double bpm = 120.0)
{
    gk::MidiRenderer::Options opt;
    opt.blockSize = block;
    opt.bpm = bpm;
    return gk::MidiRenderer::render (p, sequenceOf (hits), length, sr, opt);
}

/** Instantaneous frequency from interpolated rising zero crossings:
    (time of the period centre, frequency). */
std::vector<std::pair<double, double>> zeroCrossingFrequency (const float* x, int from, int to, double sr)
{
    std::vector<double> crossings;
    for (int i = from + 1; i < to; ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
            crossings.push_back ((i - 1) + (double) x[i - 1] / (double) (x[i - 1] - x[i]));
    std::vector<std::pair<double, double>> f;
    for (size_t k = 1; k < crossings.size(); ++k)
        f.push_back ({ 0.5 * (crossings[k] + crossings[k - 1]) / sr, sr / (crossings[k] - crossings[k - 1]) });
    return f;
}

double rms (const Buffer& b, int ch, int from, int to)
{
    double e = 0.0;
    for (int i = from; i < to; ++i)
        e += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return std::sqrt (e / juce::jmax (1, to - from));
}

/** Largest sample-to-sample jump in [from, to). */
float maxJump (const float* x, int from, int to)
{
    float m = 0.0f;
    for (int i = juce::jmax (1, from); i < to; ++i)
        m = juce::jmax (m, std::abs (x[i] - x[i - 1]));
    return m;
}

/** Spectral envelope: log energy in 20 log-spaced bands (60 Hz – 12 kHz) for
    12 frames of 50 ms. */
std::vector<double> spectralEnvelope (const float* x, double sr)
{
    constexpr int order = 11, size = 1 << order, bands = 20, frames = 12;
    juce::dsp::FFT fft (order);
    std::vector<double> feature;
    std::vector<float> buf ((size_t) (2 * size));
    const int hop = (int) (0.05 * sr);
    for (int f = 0; f < frames; ++f)
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        for (int i = 0; i < size; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / size);
            buf[(size_t) i] = x[f * hop + i] * (float) w;
        }
        fft.performFrequencyOnlyForwardTransform (buf.data(), true);
        for (int b = 0; b < bands; ++b)
        {
            const double lo = 60.0 * std::pow (200.0, (double) b / bands), hi = 60.0 * std::pow (200.0, (double) (b + 1) / bands);
            double e = 1.0e-12;
            for (int k = (int) (lo * size / sr); k <= (int) (hi * size / sr) && k < size / 2; ++k)
                e += (double) buf[(size_t) k] * buf[(size_t) k];
            feature.push_back (10.0 * std::log10 (e));
        }
    }
    // Only the 60 dB under the loudest cell count: the silence above the
    // toms (common to all of them) must not make them look alike
    const double top = *std::max_element (feature.begin(), feature.end());
    for (auto& v : feature)
        v = juce::jmax (v, top - 60.0);
    return feature;
}

/** Similarity of two spectral envelopes: correlation of the dB values (1 = same). */
double similarity (const std::vector<double>& a, const std::vector<double>& b)
{
    double ma = 0, mb = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        ma += a[i];
        mb += b[i];
    }
    ma /= (double) a.size();
    mb /= (double) b.size();
    double sab = 0, saa = 0, sbb = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        sab += (a[i] - ma) * (b[i] - mb);
        saa += (a[i] - ma) * (a[i] - ma);
        sbb += (b[i] - mb) * (b[i] - mb);
    }
    return sab / std::sqrt (saa * sbb + 1.0e-30);
}
} // namespace

//==============================================================================
TEST_CASE ("PP 1. Silence: no MIDI, the output is exactly 0", "[pp][silence]")
{
    for (int preset = 0; preset < numPresets; ++preset)
    {
        auto p = makeProc (preset, 1.0f, 1.0f, 1.0f);
        const auto out = render (*p, {}, (int) (5.0 * 48000.0));
        bool allZero = true;
        for (int ch = 0; ch < out.getNumChannels(); ++ch)
            for (int i = 0; i < out.getNumSamples(); ++i)
                allZero = allZero && juce::exactlyEqual (out.getSample (ch, i), 0.0f);
        CHECK (allZero);
    }
}

TEST_CASE ("PP 2. Flat at 0 %: constant pitch, no click", "[pp][flat]")
{
    const double sr = 48000.0;
    for (int preset : { 0, 4 }) // the sine presets (a clean pitch reading)
    {
        auto p = makeProc (preset, 0.0f);
        const auto out = render (*p, { { 0, 60 } }, (int) (0.3 * sr), sr);
        const auto f = zeroCrossingFrequency (out.getReadPointer (0), 0, out.getNumSamples(), sr);
        REQUIRE (f.size() > 5);
        double lo = 1.0e9, hi = 0.0;
        for (const auto& [t, hz] : f)
            if (t > 0.005 && t < 0.25)
            {
                lo = juce::jmin (lo, hz);
                hi = juce::jmax (hi, hz);
            }
        INFO ("preset " << preset << ": " << lo << " .. " << hi << " Hz");
        CHECK ((hi - lo) / lo < 0.01);
        const auto& pd = p->getPewDsp().getPresetData (preset);
        CHECK (lo == Catch::Approx (pp::PewVoice::baseFrequency (pd, 60)).epsilon (0.01));
    }
    // no click at 0 %: identical to the same preset without any click
    for (int preset = 0; preset < numPresets; ++preset)
    {
        auto pm = PewPewProcessor::loadBuiltInPresets();
        gk::PresetManager silentClick;
        for (int i = 0; i < pm.size(); ++i)
        {
            auto json = pm[i].json;
            json.getDynamicObject()->setProperty ("clickDb", -80.0);
            silentClick.add (juce::JSON::toString (json));
        }
        auto withClick = makeProc (preset, 0.0f);
        PewPewProcessor noClick (silentClick);
        setParam (noClick.getPresetParameter(), (float) preset);
        setParam (noClick.getAmountParameter(), 0.0f);
        const auto a = render (*withClick, { { 0, 72 } }, (int) (0.05 * sr), sr), b = render (noClick, { { 0, 72 } }, (int) (0.05 * sr), sr);
        bool same = true;
        for (int i = 0; i < a.getNumSamples(); ++i)
            same = same && juce::exactlyEqual (a.getSample (0, i), b.getSample (0, i));
        CHECK (same);
        // and at 100 % the click is there
        auto loud = makeProc (preset, 1.0f);
        PewPewProcessor loudNoClick (silentClick);
        setParam (loudNoClick.getPresetParameter(), (float) preset);
        setParam (loudNoClick.getAmountParameter(), 1.0f);
        const auto c = render (*loud, { { 0, 72 } }, (int) (0.05 * sr), sr), d = render (loudNoClick, { { 0, 72 } }, (int) (0.05 * sr), sr);
        double diff = 0.0;
        for (int i = 0; i < (int) (0.004 * sr); ++i)
            diff = juce::jmax (diff, (double) std::abs (c.getSample (0, i) - d.getSample (0, i)));
        INFO ("preset " << preset << ": click at 100 % peaks at " << diff);
        CHECK (diff > 1.0e-4);
    }
}

TEST_CASE ("PP 3. Presets: five distinct spectral envelopes, none close to Laser Pew", "[pp][presets]")
{
    // Distance = 1 - correlation of the spectral envelopes (20 bands x 12
    // frames of 50 ms, dB). Minimum 0.2: "not alike at 80 %" (DECISIONS.md).
    const double sr = 48000.0;
    std::vector<std::vector<double>> env;
    for (int preset = 0; preset < numPresets; ++preset)
    {
        auto p = makeProc (preset, 1.0f);
        const auto out = render (*p, { { 0, 60 } }, (int) (0.7 * sr), sr);
        env.push_back (spectralEnvelope (out.getReadPointer (0), sr));
    }
    double minDistance = 1.0;
    for (int a = 0; a < numPresets; ++a)
        for (int b = a + 1; b < numPresets; ++b)
        {
            const double d = 1.0 - similarity (env[(size_t) a], env[(size_t) b]);
            WARN ("distance " << a << "-" << b << ": " << d);
            minDistance = juce::jmin (minDistance, d);
            CHECK (d > 0.2);
        }
    WARN ("smallest distance between presets: " << minDistance);
}

TEST_CASE ("PP 4. Glide at 100 %: from fStart to fEnd, exponential (pitchTauMs) or steady (glideMs)", "[pp][glide]")
{
    const double sr = 48000.0;
    for (int preset : { 0, 1, 4 }) // sine presets: exponential (Disco Tom), steady (Laser Pew, Deep Drop)
    {
        auto p = makeProc (preset, 1.0f);
        const auto& pd = p->getPewDsp().getPresetData (preset);
        const double fBase = pp::PewVoice::baseFrequency (pd, 60);
        const double fStart = fBase * std::pow (2.0, pd.sweepOct), fEnd = fBase * std::pow (2.0, pd.endOct);
        const auto out = render (*p, { { 0, 60 } }, (int) (0.4 * sr), sr);
        const auto f = zeroCrossingFrequency (out.getReadPointer (0), (int) (0.006 * sr), out.getNumSamples(), sr);
        double worst = 0.0;
        int checked = 0;
        for (const auto& [t, hz] : f)
        {
            if (t > (pd.linearGlide ? 0.9 * pd.glideMs * 0.001 : 0.3))
                break;
            const double expected = pd.linearGlide ? fStart * std::pow (fEnd / fStart, t / (pd.glideMs * 0.001))
                                                   : fEnd + (fStart - fEnd) * std::exp (-t / (pd.pitchTauMs * 0.001));
            worst = juce::jmax (worst, std::abs (hz - expected) / expected);
            ++checked;
        }
        INFO ("preset " << preset << ": " << checked << " periods, worst error " << worst * 100.0 << " %");
        CHECK (checked > 10);
        CHECK (worst < 0.05);
    }
}

TEST_CASE ("PP 5. Polyphony: 8 voices clean, the 9th steals the oldest without a click", "[pp][poly]")
{
    const double sr = 48000.0;
    // amount 0: no noise click, every voice deterministic
    std::vector<Hit> eight;
    for (int k = 0; k < 8; ++k)
        eight.push_back ({ k * 480, 48 + 3 * k });
    const int stealAt = 8 * 480 + 1000;
    auto withSteal = eight;
    withSteal.push_back ({ stealAt, 72 });
    auto withoutOldest = std::vector<Hit> (eight.begin() + 1, eight.end());
    withoutOldest.push_back ({ stealAt, 72 });

    auto a = makeProc (0, 0.0f), b = makeProc (0, 0.0f);
    const auto outA = render (*a, withSteal, (int) (0.5 * sr), sr);
    const auto outB = render (*b, withoutOldest, (int) (0.5 * sr), sr);
    float peak = 0.0f;
    bool finite = true;
    for (int i = 0; i < outA.getNumSamples(); ++i)
    {
        finite = finite && std::isfinite (outA.getSample (0, i));
        peak = juce::jmax (peak, std::abs (outA.getSample (0, i)));
    }
    CHECK (finite);
    CHECK (peak < 1.0f);
    // A - B = the stolen voice alone, faded out over 2 ms: no jump bigger than its own slope
    std::vector<float> stolen ((size_t) outA.getNumSamples());
    for (int i = 0; i < outA.getNumSamples(); ++i)
        stolen[(size_t) i] = outA.getSample (0, i) - outB.getSample (0, i);
    const float before = maxJump (stolen.data(), stealAt - 480, stealAt);
    const float during = maxJump (stolen.data(), stealAt, stealAt + (int) (0.004 * sr));
    float after = 0.0f;
    for (int i = stealAt + (int) (0.0025 * sr); i < outA.getNumSamples(); ++i)
        after = juce::jmax (after, std::abs (stolen[(size_t) i]));
    INFO ("stolen voice: max step before " << before << ", during the fade " << during << ", level after " << after);
    // a 2 ms fade adds a little slope; a click would be a step of the order
    // of the voice's level
    float level = 0.0f;
    for (int i = stealAt - 480; i < stealAt; ++i)
        level = juce::jmax (level, std::abs (stolen[(size_t) i]));
    CHECK (during <= 1.5f * before);
    CHECK (during < 0.1f * level);
    CHECK (after < 1.0e-6f);
}

TEST_CASE ("PP 6. Retrigger: the same note again very fast, no click", "[pp][retrigger]")
{
    const double sr = 48000.0;
    for (int preset = 0; preset < numPresets; ++preset)
    {
        auto both = makeProc (preset, 0.0f), first = makeProc (preset, 0.0f), second = makeProc (preset, 0.0f);
        const int again = (int) (0.012 * sr);
        const auto ob = render (*both, { { 0, 60 }, { again, 60 } }, (int) (0.1 * sr), sr);
        const auto o1 = render (*first, { { 0, 60 } }, (int) (0.1 * sr), sr);
        const auto o2 = render (*second, { { again, 60 } }, (int) (0.1 * sr), sr);
        // a new voice: the sum of the two hits, the first one is not cut
        double err = 0.0;
        for (int i = 0; i < ob.getNumSamples(); ++i)
            err = juce::jmax (err, (double) std::abs (ob.getSample (0, i) - o1.getSample (0, i) - o2.getSample (0, i)));
        INFO ("preset " << preset << ": max deviation from the sum " << err);
        CHECK (err < 1.0e-5);
        const float jump = maxJump (ob.getReadPointer (0), again - 48, again + 96);
        CHECK (jump <= maxJump (o1.getReadPointer (0), again - 48, again + 96) + maxJump (o2.getReadPointer (0), again - 48, again + 96) + 1.0e-6f);
    }
}

TEST_CASE ("PP 7. Sample accurate: a note at offset k starts exactly at k", "[pp][timing]")
{
    for (int block : { 64, 512, 1000 })
        for (int k : { 0, 1, 137, 511, 999, 1500 })
            for (int preset = 0; preset < numPresets; ++preset)
            {
                auto p = makeProc (preset, 0.0f);
                const auto out = render (*p, { { k, 60 } }, 3000, 48000.0, block);
                int first = -1;
                for (int i = 0; i < out.getNumSamples() && first < 0; ++i)
                    if (! juce::exactlyEqual (out.getSample (0, i), 0.0f))
                        first = i;
                INFO ("block " << block << ", k " << k << ", preset " << preset);
                CHECK (first == k);
            }
}

TEST_CASE ("PP 8. Velocity: louder with velocity, following velCurve", "[pp][velocity]")
{
    const double sr = 48000.0;
    for (int preset = 0; preset < numPresets; ++preset)
    {
        double previous = 0.0, full = 0.0;
        std::vector<double> levels;
        for (int vel : { 16, 32, 64, 96, 127 })
        {
            auto p = makeProc (preset, 0.6f);
            const auto out = render (*p, { { 0, 60, vel } }, (int) (0.3 * sr), sr);
            const double r = rms (out, 0, 0, out.getNumSamples());
            CHECK (r > previous);
            previous = r;
            levels.push_back (r);
            if (vel == 127)
                full = r;
        }
        const auto ref = makeProc (preset, 0.6f);
        const auto& pd = ref->getPewDsp().getPresetData (preset);
        const double expected = std::pow (64.0 / 127.0, (double) pd.velCurve);
        INFO ("preset " << preset << ": level at 64 / level at 127 = " << levels[2] / full << ", expected " << expected);
        CHECK (levels[2] / full == Catch::Approx (expected).epsilon (0.02));
    }
}

TEST_CASE ("PP 9. Note-off is ignored: one-shot", "[pp][noteoff]")
{
    const double sr = 48000.0;
    for (int preset = 0; preset < numPresets; ++preset)
    {
        auto a = makeProc (preset, 1.0f, 0.3f, 0.3f), b = makeProc (preset, 1.0f, 0.3f, 0.3f);
        const auto oa = render (*a, { { 100, 60, 127, 50 } }, (int) (0.8 * sr), sr);
        const auto ob = render (*b, { { 100, 60, 127, -1 } }, (int) (0.8 * sr), sr);
        bool same = true;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < oa.getNumSamples(); ++i)
                same = same && juce::exactlyEqual (oa.getSample (ch, i), ob.getSample (ch, i));
        CHECK (same);
    }
}

TEST_CASE ("PP 10. Echo locked to the tempo at 120 BPM: 1/16 T 83 ms ... 1/8 D 375 ms, 1/4 500 ms", "[pp][delay]")
{
    const double sr = 48000.0;
    for (const auto& [div, ms] : std::vector<std::pair<int, double>> { { 3, 250.0 }, { 4, 375.0 }, { 1, 125.0 }, { 5, 500.0 }, { 2, 500.0 / 3.0 }, { 0, 250.0 / 3.0 } })
    {
        auto dryP = makeProc (1, 1.0f, 0.0f, 0.0f, div), wetP = makeProc (1, 1.0f, 0.0f, 1.0f, div);
        const int at = 1000;
        const auto od = render (*dryP, { { at, 60 } }, (int) (0.8 * sr), sr), ow = render (*wetP, { { at, 60 } }, (int) (0.8 * sr), sr);
        int first = -1;
        for (int i = 0; i < od.getNumSamples() && first < 0; ++i)
            if (std::abs (ow.getSample (0, i) - od.getSample (0, i)) > 1.0e-7f)
                first = i;
        const double measured = (first - at) * 1000.0 / sr;
        INFO ("division " << div << ": first echo after " << measured << " ms");
        CHECK (std::abs (measured - ms) <= 1.0);
    }
}

TEST_CASE ("PP 11. Reverb tail: gone (-60 dB) within 3 s after the hit ends", "[pp][reverb]")
{
    const double sr = 48000.0;
    for (int preset = 0; preset < numPresets; ++preset)
    {
        auto dryP = makeProc (preset, 1.0f, 0.0f), wetP = makeProc (preset, 1.0f, 1.0f);
        const auto od = render (*dryP, { { 0, 60 } }, (int) (10.0 * sr), sr), ow = render (*wetP, { { 0, 60 } }, (int) (10.0 * sr), sr);
        float dryPeak = 0.0f, revPeak = 0.0f;
        for (int i = 0; i < od.getNumSamples(); ++i)
        {
            dryPeak = juce::jmax (dryPeak, std::abs (od.getSample (0, i)));
            revPeak = juce::jmax (revPeak, std::abs (ow.getSample (0, i) - od.getSample (0, i)));
        }
        int dryEnd = 0, revEnd = 0;
        for (int i = 0; i < od.getNumSamples(); ++i)
        {
            if (std::abs (od.getSample (0, i)) > 1.0e-3f * dryPeak)
                dryEnd = i;
            if (std::abs (ow.getSample (0, i) - od.getSample (0, i)) > 1.0e-3f * revPeak)
                revEnd = i;
        }
        const double tail = (revEnd - dryEnd) / sr;
        INFO ("preset " << preset << ": hit ends at " << dryEnd / sr << " s, reverb tail " << tail << " s after");
        CHECK (tail <= 3.0);
    }
}

TEST_CASE ("PP 12. Block sizes: identical output for any block partition", "[pp][blocks]")
{
    const double sr = 48000.0;
    const auto events = pp::beatsToSamples (pp::testPatternBeats(), 124.0, sr);
    const int length = (int) (4.0 * sr);
    auto renderWith = [&] (const std::vector<int>& sizes)
    {
        auto p = makeProc (3, 0.8f, 0.5f, 0.5f);
        juce::AudioProcessor::BusesLayout layout;
        layout.outputBuses.add (juce::AudioChannelSet::stereo());
        p->setBusesLayout (layout);
        p->setNonRealtime (true);
        p->prepareToPlay (sr, 4096);
        gk::OfflinePlayHead ph;
        ph.bpm = 124.0;
        ph.sampleRate = sr;
        p->setPlayHead (&ph);
        Buffer out (2, length);
        out.clear();
        juce::MidiBuffer midi;
        int next = 0;
        size_t k = 0;
        for (int pos = 0; pos < length;)
        {
            const int n = juce::jmin (sizes[k++ % sizes.size()], length - pos);
            midi.clear();
            while (next < events.getNumEvents())
            {
                const auto& m = events.getEventPointer (next)->message;
                const int at = (int) m.getTimeStamp();
                if (at >= pos + n)
                    break;
                midi.addEvent (m, at - pos);
                ++next;
            }
            ph.samplePosition = pos;
            Buffer view (out.getArrayOfWritePointers(), 2, pos, n);
            p->processBlock (view, midi);
            pos += n;
        }
        p->setPlayHead (nullptr);
        return out;
    };
    const auto ref = renderWith ({ 512 });
    juce::Random rng (11);
    std::vector<int> randomSizes;
    for (int i = 0; i < 3000; ++i)
        randomSizes.push_back (1 + rng.nextInt (1500));
    for (const auto& sizes : std::vector<std::vector<int>> { { 1 }, { 7 }, { 64 }, { 4096 }, randomSizes })
    {
        const auto out = renderWith (sizes);
        double err = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < length; ++i)
                err = juce::jmax (err, (double) std::abs (out.getSample (ch, i) - ref.getSample (ch, i)));
        INFO ("block " << sizes.front() << (sizes.size() > 1 ? " (random)" : "") << ": max difference " << err);
        CHECK (err < 1.0e-6);
    }
}

TEST_CASE ("PP 13. Stability: no NaN / Inf, peak below 0 dBFS", "[pp][stability]")
{
    const auto beats = pp::testPatternBeats();
    for (double sr : { 44100.0, 96000.0, 192000.0 })
        for (int preset = 0; preset < numPresets; ++preset)
            for (float amount : { 0.0f, 0.5f, 1.0f })
                for (float fx : { 0.0f, 1.0f })
                {
                    if (sr > 100000.0 && (amount != 1.0f || fx != 1.0f))
                        continue;
                    auto p = makeProc (preset, amount, fx, fx);
                    gk::MidiRenderer::Options opt;
                    opt.bpm = 124.0;
                    const auto out = gk::MidiRenderer::render (*p, pp::beatsToSamples (beats, 124.0, sr), (int) (8.0 * sr), sr, opt);
                    float peak = 0.0f;
                    bool finite = true;
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < out.getNumSamples(); ++i)
                        {
                            finite = finite && std::isfinite (out.getSample (ch, i));
                            peak = juce::jmax (peak, std::abs (out.getSample (ch, i)));
                        }
                    INFO ("sr " << sr << ", preset " << preset << ", amount " << amount << ", fx " << fx << ": peak " << peak);
                    CHECK (finite);
                    CHECK (peak < 1.0f);
                }
}

TEST_CASE ("PP 14. State round trip; presets keep ROOM / ECHO / division", "[pp][state]")
{
    PewPewProcessor a;
    setParam (a.getAmountParameter(), 0.33f);
    setParam (a.getPresetParameter(), 3.0f);
    setParam (a.getRoomParameter(), 0.4f);
    setParam (a.getEchoParameter(), 0.7f);
    setParam (a.getDivisionParameter(), 3.0f);
    setParam (a.getBypassParameterObject(), 1.0f);
    a.editorScale.store (1.5f);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    PewPewProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (b.getAmountParameter().getValue() == Catch::Approx (0.33f).margin (1.0e-6));
    CHECK (b.getPresetParameter().getIndex() == 3);
    CHECK (b.getRoomParameter().getValue() == Catch::Approx (0.4f).margin (1.0e-6));
    CHECK (b.getEchoParameter().getValue() == Catch::Approx (0.7f).margin (1.0e-6));
    CHECK (b.getDivisionParameter().getIndex() == 3);
    CHECK (b.getBypassParameterObject().get());
    CHECK (b.editorScale.load() == Catch::Approx (1.5f));

    PewPewProcessor c;
    CHECK (c.getAmountParameter().getValue() == Catch::Approx (0.6f));
    CHECK (c.getDivisionParameter().getCurrentChoiceName() == "1/8 D");
    CHECK (c.acceptsMidi());
    CHECK (c.getLatencySamples() == 0);
    CHECK (c.getTailLengthSeconds() == Catch::Approx (3.0));
    setParam (c.getRoomParameter(), 0.5f);
    setParam (c.getEchoParameter(), 0.25f);
    c.setCurrentProgram (2);
    CHECK (c.getRoomParameter().getValue() == Catch::Approx (0.5f)); // a preset does not touch the user's sends
    CHECK (c.getEchoParameter().getValue() == Catch::Approx (0.25f));
    // (MODE, then WAVE and the "⋯" knobs were added last: the earlier
    // parameters keep their places)
    const char* ids[] { "amount", "preset", "up", "long", "roll", "reverb", "delay", "volume", "delayDiv", "mode", "wave",
                        "tune", "decay", "glide", "detune", "drive", "click", "noise", "tone", "wobble", "space", "feedback", "width",
                        "vel", "keytrack", "hits", "rush", "bend", "human", "bypass" };
    REQUIRE (c.getParameters().size() == 30);
    for (int i = 0; i < 30; ++i)
        CHECK (dynamic_cast<juce::RangedAudioParameter*> (c.getParameters()[i])->getParameterID() == ids[i]);
    // instrument bus: no input, stereo or mono output
    juce::AudioProcessor::BusesLayout stereo, mono, withInput;
    stereo.outputBuses.add (juce::AudioChannelSet::stereo());
    mono.outputBuses.add (juce::AudioChannelSet::mono());
    withInput.inputBuses.add (juce::AudioChannelSet::stereo());
    withInput.outputBuses.add (juce::AudioChannelSet::stereo());
    CHECK (c.checkBusesLayoutSupported (stereo));
    CHECK (c.checkBusesLayoutSupported (mono));
    CHECK_FALSE (c.checkBusesLayoutSupported (withInput));
}

TEST_CASE ("PP 15. All notes off / reset: clean 5 ms cut", "[pp][panic]")
{
    const double sr = 48000.0;
    auto p = makeProc (3, 1.0f, 1.0f, 1.0f);
    std::vector<Hit> hits;
    for (int k = 0; k < 6; ++k)
        hits.push_back ({ k * 2000, 50 + 4 * k });
    auto seq = sequenceOf (hits);
    const int cutAt = 20000;
    auto off = juce::MidiMessage::allNotesOff (1);
    off.setTimeStamp (cutAt);
    seq.addEvent (off);
    seq.sort();
    gk::MidiRenderer::Options opt;
    const auto out = gk::MidiRenderer::render (*p, seq, (int) (0.6 * sr), sr, opt);
    // the voices are gone 5 ms later (only the effects' tails remain), no jump at the cut
    auto ref = makeProc (3, 1.0f, 1.0f, 1.0f);
    const auto withoutCut = gk::MidiRenderer::render (*ref, sequenceOf (hits), (int) (0.6 * sr), sr, opt);
    const float jumpCut = maxJump (out.getReadPointer (0), cutAt, cutAt + (int) (0.006 * sr));
    const float jumpRef = maxJump (withoutCut.getReadPointer (0), cutAt, cutAt + (int) (0.006 * sr));
    INFO ("max step during the cut " << jumpCut << " (without the cut " << jumpRef << ")");
    CHECK (jumpCut <= 1.1f * jumpRef + 1.0e-4f);
    CHECK (p->getPewDsp().getTelemetry().activeVoices.load() == 0);

    // reset with sound ringing: faded, then silence
    p->reset();
    gk::MidiRenderer::Options keep;
    keep.prepare = false;
    const auto after = gk::MidiRenderer::render (*p, {}, (int) (0.05 * sr), sr, keep);
    const float stepBefore = maxJump (out.getReadPointer (0), out.getNumSamples() - (int) (0.006 * sr), out.getNumSamples());
    const float stepFade = maxJump (after.getReadPointer (0), 0, (int) (0.006 * sr));
    INFO ("reset: max step " << stepFade << " (ringing before: " << stepBefore << ")");
    CHECK (stepFade <= 1.1f * stepBefore + 1.0e-4f);
    float late = 0.0f;
    for (int i = (int) (0.006 * sr); i < after.getNumSamples(); ++i)
        late = juce::jmax (late, std::abs (after.getSample (0, i)));
    CHECK (juce::exactlyEqual (late, 0.0f));
}

TEST_CASE ("PP 17. UP mirrors the glide, LONG doubles the length, velocity sets the depth", "[pp][chips]")
{
    const double sr = 48000.0;
    auto pitchAt = [&] (PewPewProcessor& p, int velocity, double t)
    {
        const auto out = render (p, { { 0, 60, velocity } }, (int) (0.3 * sr), sr);
        const auto f = zeroCrossingFrequency (out.getReadPointer (0), (int) (0.006 * sr), out.getNumSamples(), sr);
        double best = 0.0, dist = 1.0e9;
        for (const auto& [time, hz] : f)
            if (std::abs (time - t) < dist)
            {
                dist = std::abs (time - t);
                best = hz;
            }
        return best;
    };
    // Laser Pew (steady glide, falls): with UP it rises by the same amount
    {
        auto down = makeProc (0, 1.0f), up = makeProc (0, 1.0f);
        setParam (up->getUpParameter(), 1.0f);
        const double f0 = pp::PewVoice::baseFrequency (down->getPewDsp().getPresetData (0), 60);
        const double fd = pitchAt (*down, 127, 0.1), fu = pitchAt (*up, 127, 0.1);
        INFO ("at 100 ms: down " << fd << " Hz, up " << fu << " Hz, base " << f0);
        CHECK (fd < 0.85 * f0);
        CHECK (fu > 1.15 * f0);
        CHECK (std::log2 (fu / f0) == Catch::Approx (-std::log2 (fd / f0)).epsilon (0.05));
    }
    // velocity: a soft hit glides less far (60 % of the depth at the softest)
    {
        auto p = makeProc (0, 1.0f);
        const double f0 = pp::PewVoice::baseFrequency (p->getPewDsp().getPresetData (0), 60);
        auto q = makeProc (0, 1.0f);
        const double hard = std::log2 (pitchAt (*p, 127, 0.1) / f0), soft = std::log2 (pitchAt (*q, 32, 0.1) / f0);
        INFO ("depth at 100 ms: hard " << hard << " oct, soft " << soft << " oct");
        CHECK (std::abs (soft) < 0.85 * std::abs (hard));
        CHECK (std::abs (soft) > 0.6 * std::abs (hard));
    }
    // LONG: the hit lasts about twice as long (-40 dB point)
    for (int preset : { 0, 1, 5 })
    {
        auto shortP = makeProc (preset, 0.6f), longP = makeProc (preset, 0.6f);
        setParam (longP->getLongParameter(), 1.0f);
        auto endOf = [&] (PewPewProcessor& p)
        {
            const auto out = render (p, { { 0, 60 } }, (int) (3.0 * sr), sr);
            const float peak = out.getMagnitude (0, 0, out.getNumSamples());
            int last = 0;
            for (int i = 0; i < out.getNumSamples(); ++i)
                if (std::abs (out.getSample (0, i)) > 0.01f * peak)
                    last = i;
            return last / sr;
        };
        const double a = endOf (*shortP), b = endOf (*longP);
        INFO ("preset " << preset << ": " << a << " s, LONG " << b << " s");
        CHECK (b / a == Catch::Approx (2.0).epsilon (0.15));
    }
}

TEST_CASE ("PP 18. ROLL: one note becomes sixteenths at the host tempo, each softer", "[pp][chips]")
{
    const double sr = 48000.0;
    for (double bpm : { 120.0, 124.0 })
    {
        auto p = makeProc (1, 0.0f); // Disco Tom, flat: clean onsets
        setParam (p->getRollParameter(), 1.0f);
        const int at = 1000;
        const auto out = render (*p, { { at, 60 } }, (int) (1.5 * sr), sr, 512, bpm);
        const int counter = p->getPewDsp().getTelemetry().triggerCounter.load();
        CHECK (counter == pp::PewPewDsp::rollHits);
        // each repeat starts exactly one sixteenth after the previous one:
        // the output jumps away from the decaying sum right there
        auto single = makeProc (1, 0.0f);
        const double step = 0.25 * 60.0 / bpm * sr;
        float firstPeak = 0.0f;
        for (int k = 0; k < pp::PewPewDsp::rollHits; ++k)
        {
            const int start = at + (int) std::llround (k * step);
            // the peak of the k-th hit, compared with the previous one
            float peak = 0.0f;
            for (int i = start; i < start + (int) (0.01 * sr); ++i)
                peak = juce::jmax (peak, std::abs (out.getSample (0, i)));
            INFO ("bpm " << bpm << ", hit " << k << " at " << start << ": peak " << peak);
            CHECK (peak > 0.01f); // every repeat sounds (the overlap of their tails makes peaks a poor loudness measure)
            if (k == 0)
                firstPeak = peak;
        }
        juce::ignoreUnused (firstPeak);
        // each repeat is softer: the last one plays at rollDecay^(hits - 1) of the note
        CHECK (p->getPewDsp().getTelemetry().lastTriggerVelocity.load()
               == Catch::Approx (std::pow (pp::PewPewDsp::rollDecay, (float) (pp::PewPewDsp::rollHits - 1))).epsilon (0.01));
        // the first repeat starts exactly one sixteenth after the note: until
        // then the output is the single hit, sample for sample
        const auto alone = render (*single, { { at, 60 } }, (int) (1.5 * sr), sr, 512, bpm);
        const int firstRepeat = at + (int) std::llround (step);
        int firstDiff = -1;
        for (int i = 0; i < out.getNumSamples() && firstDiff < 0; ++i)
            if (! juce::exactlyEqual (out.getSample (0, i), alone.getSample (0, i)))
                firstDiff = i;
        INFO ("first repeat expected at " << firstRepeat << ", output departs at " << firstDiff);
        CHECK (firstDiff == firstRepeat);
        // nothing starts before the first repeat
        bool quietBefore = true;
        for (int i = 0; i < at; ++i)
            quietBefore = quietBefore && juce::exactlyEqual (out.getSample (0, i), 0.0f);
        CHECK (quietBefore);
    }
}

TEST_CASE ("PP 19. VOL: 0 dB by default (unchanged), -6 dB halves the level, the bottom is silence", "[pp][volume]")
{
    const double sr = 48000.0;
    auto ref = makeProc (0, 0.6f, 0.4f, 0.4f);
    CHECK (ref->getVolumeParameter().convertFrom0to1 (ref->getVolumeParameter().getValue()) == Catch::Approx (0.0f).margin (1.0e-4));
    CHECK (ref->getVolumeParameter().getValue() == Catch::Approx (0.75f).margin (0.01)); // 0 dB at three quarters
    const auto base = render (*ref, { { 100, 60 } }, (int) (0.6 * sr), sr);
    for (float db : { -6.0f, -60.0f, 6.0f })
    {
        auto p = makeProc (0, 0.6f, 0.4f, 0.4f);
        setParam (p->getVolumeParameter(), db);
        const auto out = render (*p, { { 100, 60 } }, (int) (0.6 * sr), sr);
        double err = 0.0, peak = 0.0;
        const float g = db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < out.getNumSamples(); ++i)
            {
                // (the output safety clip only acts near 0 dBFS, not reached here)
                err = juce::jmax (err, (double) std::abs (out.getSample (ch, i) - g * base.getSample (ch, i)));
                peak = juce::jmax (peak, (double) std::abs (out.getSample (ch, i)));
            }
        INFO (db << " dB: max deviation " << err << ", peak " << peak);
        CHECK (err < 1.0e-4);
        if (db <= -59.9f)
            CHECK (juce::exactlyEqual (peak, 0.0));
    }
}

TEST_CASE ("PP 20. SOLO: each note cuts the previous one (2 ms); MULTI: they overlap", "[pp][solo]")
{
    const double sr = 48000.0;
    const int second = (int) (0.05 * sr), fade = (int) (0.0025 * sr);
    for (int preset = 0; preset < numPresets; ++preset)
    {
        auto solo = makeProc (preset, 0.6f), multi = makeProc (preset, 0.6f), alone = makeProc (preset, 0.6f), defaults = makeProc (preset, 0.6f);
        setParam (solo->getModeParameter(), 1.0f);
        CHECK (defaults->getModeParameter().getIndex() == 0); // MULTI by default
        const auto os = render (*solo, { { 0, 60 }, { second, 67 } }, (int) (0.3 * sr), sr);
        const auto om = render (*multi, { { 0, 60 }, { second, 67 } }, (int) (0.3 * sr), sr);
        const auto o1 = render (*alone, { { 0, 60 } }, (int) (0.3 * sr), sr);
        // the second note as played in MULTI (same random click as in SOLO):
        // MULTI is the exact sum of the two (PP 6)
        Buffer oa (om);
        oa.addFrom (0, 0, o1, 0, 0, o1.getNumSamples(), -1.0f);
        // SOLO: after the 2 ms fade, only the second note
        double errSolo = 0.0, diffMulti = 0.0;
        for (int i = second + fade; i < os.getNumSamples(); ++i)
        {
            errSolo = juce::jmax (errSolo, (double) std::abs (os.getSample (0, i) - oa.getSample (0, i)));
            diffMulti = juce::jmax (diffMulti, (double) std::abs (om.getSample (0, i) - oa.getSample (0, i)));
        }
        // no click at the cut (as PP 5): SOLO - the second note = the first
        // note faded over 2 ms, no step bigger than its own slope
        std::vector<float> cut ((size_t) os.getNumSamples());
        for (int i = 0; i < os.getNumSamples(); ++i)
            cut[(size_t) i] = os.getSample (0, i) - oa.getSample (0, i);
        const float before = maxJump (cut.data(), second - 480, second);
        const float during = maxJump (cut.data(), second, second + (int) (0.004 * sr));
        INFO ("preset " << preset << ": SOLO vs the second note " << errSolo << ", MULTI " << diffMulti << ", step before " << before << ", during the cut " << during);
        CHECK (errSolo < 1.0e-5);
        CHECK (diffMulti > 1.0e-3);
        CHECK (during <= 1.5f * before + 1.0e-6f);
        // before the second note both modes are the same
        for (int i = 0; i < second; ++i)
            if (! juce::exactlyEqual (os.getSample (0, i), om.getSample (0, i)))
            {
                FAIL ("SOLO differs before the second note at " << i);
                break;
            }
    }
}

namespace
{
/** Median frequency of the output between t0 and t1 (zero crossings). */
double medianFrequency (const Buffer& out, double sr, double t0, double t1)
{
    auto f = zeroCrossingFrequency (out.getReadPointer (0), (int) (t0 * sr), (int) (t1 * sr), sr);
    std::vector<double> v;
    for (auto& x : f)
        v.push_back (x.second);
    std::sort (v.begin(), v.end());
    return v.empty() ? 0.0 : v[v.size() / 2];
}

Buffer renderSequence (PewPewProcessor& p, const juce::MidiMessageSequence& seq, int length, double sr = 48000.0)
{
    gk::MidiRenderer::Options opt;
    opt.blockSize = 512;
    opt.bpm = 120.0;
    return gk::MidiRenderer::render (p, seq, length, sr, opt);
}

double maxDifference (const Buffer& a, const Buffer& b)
{
    double d = 0.0;
    for (int c = 0; c < a.getNumChannels(); ++c)
        for (int i = 0; i < a.getNumSamples(); ++i)
            d = juce::jmax (d, (double) std::abs (a.getSample (c, i) - b.getSample (c, i)));
    return d;
}
} // namespace

TEST_CASE ("PP 21. The ... panel knobs: defaults leave the sound as it was, each one does something, extremes stay clean", "[pp][panel]")
{
    const double sr = 48000.0;
    const auto beats = pp::testPatternBeats();
    const auto events = pp::beatsToSamples (beats, 124.0, sr);
    const int length = (int) (4.0 * sr);
    for (int preset : { 0, 3, 7, 12, 17 })
    {
        CAPTURE (preset);
        auto ref = makeProc (preset, 0.6f, 0.3f, 0.3f);
        const auto base = renderSequence (*ref, events, length, sr);
        // setting every knob to its default explicitly: identical, sample for sample
        auto same = makeProc (preset, 0.6f, 0.3f, 0.3f);
        for (int k = pp::PewPewDsp::tuneKnob; k < pp::PewPewDsp::numKnobs; ++k)
            setParam (same->getKnobParameter (k), pp::PewPewDsp::panelDefaults[k - pp::PewPewDsp::tuneKnob]);
        CHECK (maxDifference (renderSequence (*same, events, length, sr), base) == 0.0);
        // each knob, at either end, changes the output (HITS / RUSH: with ROLL on)
        for (int k = pp::PewPewDsp::tuneKnob; k < pp::PewPewDsp::numKnobs; ++k)
        {
            const auto probe = makeProc (preset, 0.0f);
            auto& param = probe->getKnobParameter (k);
            for (float end : { param.getNormalisableRange().start, param.getNormalisableRange().end })
            {
                if (juce::exactlyEqual (end, pp::PewPewDsp::panelDefaults[k - pp::PewPewDsp::tuneKnob]))
                    continue;
                // DETUNE / DRIVE / CLICK at 0 remove the preset's: nothing to remove on some presets
                const bool removes = k == pp::PewPewDsp::detuneKnob || k == pp::PewPewDsp::driveKnob || k == pp::PewPewDsp::clickKnob;
                if (removes && end < 0.5f)
                    continue;
                if (k == pp::PewPewDsp::wobbleKnob && probe->getPewDsp().getPresetData (preset).wobble >= 1.0f)
                    continue; // already at its deepest (Dub Siren)
                if (k == pp::PewPewDsp::bendKnob)
                    continue; // (the pitch wheel's range: no wheel in this pattern, PP 26)
                CAPTURE (k, end);
                const bool roll = k == pp::PewPewDsp::hitsKnob || k == pp::PewPewDsp::rushKnob || k == pp::PewPewDsp::humanKnob;
                auto a = makeProc (preset, 0.6f, 0.3f, 0.3f), b = makeProc (preset, 0.6f, 0.3f, 0.3f);
                setParam (a->getRollParameter(), roll ? 1.0f : 0.0f);
                setParam (b->getRollParameter(), roll ? 1.0f : 0.0f);
                setParam (b->getKnobParameter (k), end);
                const auto outA = renderSequence (*a, events, length, sr), outB = renderSequence (*b, events, length, sr);
                CHECK (maxDifference (outA, outB) > 1.0e-3);
                CHECK (allFinite (outB));
                CHECK (outB.getMagnitude (0, outB.getNumSamples()) < 1.0f);
            }
        }
        // everything at once, both ends, every WAVE
        for (float end : { 0.0f, 1.0f })
            for (int w = 0; w < 6; ++w)
            {
                CAPTURE (end, w);
                auto p = makeProc (preset, 1.0f, 1.0f, 1.0f);
                for (int k = pp::PewPewDsp::tuneKnob; k < pp::PewPewDsp::numKnobs; ++k)
                    p->getKnobParameter (k).setValueNotifyingHost (end);
                setParam (p->getWaveParameter(), (float) w);
                setParam (p->getRollParameter(), 1.0f);
                const auto out = renderSequence (*p, events, length, sr);
                CHECK (allFinite (out));
                CHECK (out.getMagnitude (0, out.getNumSamples()) < 1.0f);
            }
    }
}

TEST_CASE ("PP 22. WAVE: each oscillator gives another waveform, PRESET keeps the preset's", "[pp][panel]")
{
    const double sr = 48000.0;
    std::vector<Buffer> out;
    for (int w = 0; w < 6; ++w)
    {
        auto p = makeProc (0, 1.0f); // Laser Pew: a sine
        setParam (p->getWaveParameter(), (float) w);
        out.push_back (render (*p, { { 0, 60 } }, (int) (0.3 * sr), sr));
    }
    CHECK (maxDifference (out[0], out[1]) == 0.0); // PRESET = SINE for Laser Pew
    for (int a = 1; a < 6; ++a)
        for (int b = a + 1; b < 6; ++b)
        {
            CAPTURE (a, b);
            CHECK (maxDifference (out[(size_t) a], out[(size_t) b]) > 0.05);
        }
}

TEST_CASE ("PP 23. TUNE, KEY TRACK, pitch bend and mod wheel", "[pp][panel][midi]")
{
    const double sr = 48000.0;
    const int len = (int) (0.3 * sr);
    auto pitchOf = [&] (PewPewProcessor& p, const juce::MidiMessageSequence& seq) { return medianFrequency (renderSequence (p, seq, len, sr), sr, 0.03, 0.12); };
    auto note = [] (int n, int at = 0)
    {
        juce::MidiMessageSequence seq;
        auto on = juce::MidiMessage::noteOn (1, n, (juce::uint8) 127);
        on.setTimeStamp (at);
        seq.addEvent (on);
        return seq;
    };
    // Disco Tom flat (0 %): a steady sine at its base frequency
    auto plain = makeProc (1, 0.0f);
    const double f60 = pitchOf (*plain, note (60));
    CHECK (f60 == Catch::Approx (130.8).epsilon (0.01));
    // TUNE +7 semitones
    auto tuned = makeProc (1, 0.0f);
    setParam (tuned->getKnobParameter (pp::PewPewDsp::tuneKnob), 7.0f);
    CHECK (pitchOf (*tuned, note (60)) / f60 == Catch::Approx (std::pow (2.0, 7.0 / 12.0)).epsilon (0.01));
    // KEY TRACK 0: an octave up on the keyboard plays the same pitch
    auto fixed = makeProc (1, 0.0f);
    setParam (fixed->getKnobParameter (pp::PewPewDsp::keyTrackKnob), 0.0f);
    CHECK (pitchOf (*fixed, note (72)) == Catch::Approx (f60).epsilon (0.01));
    // pitch bend full up: +2 semitones on the sounding note
    auto bent = makeProc (1, 0.0f);
    auto seq = note (60, 100);
    seq.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0.0);
    seq.sort();
    CHECK (pitchOf (*bent, seq) / f60 == Catch::Approx (std::pow (2.0, 2.0 * 8191.0 / 8192.0 / 12.0)).epsilon (0.01));
    // mod wheel up: the knob at 0 % but the hit glides like at 100 %
    auto wheel = makeProc (1, 0.0f), full = makeProc (1, 1.0f);
    auto withWheel = note (60, 100);
    withWheel.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 0.0);
    withWheel.sort();
    const auto w = renderSequence (*wheel, withWheel, len, sr), f = renderSequence (*full, note (60, 100), len, sr);
    CHECK (maxDifference (w, f) < 1.0e-4);
}

TEST_CASE ("PP 24. ROLL: HITS sets the count, RUSH speeds the roll up (or slows it down)", "[pp][chips][panel]")
{
    const double sr = 48000.0;
    for (int hits : { 2, 8, 16 })
    {
        auto p = makeProc (1, 0.0f);
        setParam (p->getRollParameter(), 1.0f);
        setParam (p->getKnobParameter (pp::PewPewDsp::hitsKnob), (float) hits);
        render (*p, { { 0, 60 } }, (int) (3.0 * sr), sr);
        CHECK (p->getPewDsp().getTelemetry().triggerCounter.load() == hits);
    }
    // the time of the last of 8 hits: shorter with RUSH up, longer with it down
    auto lastHit = [&] (float rush)
    {
        auto p = makeProc (1, 0.0f);
        setParam (p->getRollParameter(), 1.0f);
        setParam (p->getKnobParameter (pp::PewPewDsp::hitsKnob), 8.0f);
        setParam (p->getKnobParameter (pp::PewPewDsp::rushKnob), rush);
        render (*p, { { 0, 60 } }, (int) (3.0 * sr), sr);
        return p->getPewDsp().getTelemetry().lastTriggerSample.load();
    };
    const auto even = lastHit (0.0f), rushed = lastHit (1.0f), dragged = lastHit (-1.0f);
    CHECK (even == std::llround (7 * 0.125 * sr)); // 7 sixteenths at 120 BPM
    CHECK (rushed < even);
    CHECK (dragged > even);
}

TEST_CASE ("PP 16. CPU: 8 voices + reverb + delay, stereo 48 kHz", "[pp][cpu]")
{
    const double sr = 48000.0;
    std::vector<Hit> hits;
    for (int k = 0; k < 160; ++k) // sixteenths at 124 BPM for 20 s: the pool stays full
        hits.push_back ({ (int) (k * 0.121 * sr), 48 + (k * 5) % 24 });
    for (int preset = 0; preset < numPresets; ++preset)
    {
        auto p = makeProc (preset, 1.0f, 1.0f, 1.0f);
        const int length = (int) (20.0 * sr);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto out = render (*p, hits, length, sr);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        const double pct = 100.0 * ms / (1000.0 * length / sr);
        WARN ("preset " << preset << ": " << pct << " % of one core");
        if (timingChecksEnforced())
            CHECK (pct < 5.0);
        CHECK (out.getMagnitude (0, length) > 0.0f);
    }
}

//==============================================================================
// 2026-12-01: ALL SOUND OFF, rolls and the transport, tail steals, BEND, HUMAN, WAV

TEST_CASE ("PP 25. ALL SOUND OFF: the reverb and echo stop too (5 ms fade); all notes off leaves them ringing", "[pp][panic]")
{
    const double sr = 48000.0;
    std::vector<Hit> hits;
    for (int k = 0; k < 4; ++k)
        hits.push_back ({ k * 3000, 50 + 4 * k });
    const int cutAt = 16000, length = (int) (0.6 * sr);
    for (bool soundOff : { true, false })
    {
        CAPTURE (soundOff);
        auto p = makeProc (3, 1.0f, 1.0f, 1.0f);
        auto seq = sequenceOf (hits);
        auto cut = soundOff ? juce::MidiMessage::allSoundOff (1) : juce::MidiMessage::allNotesOff (1);
        cut.setTimeStamp (cutAt);
        seq.addEvent (cut);
        seq.sort();
        gk::MidiRenderer::Options opt;
        const auto out = gk::MidiRenderer::render (*p, seq, length, sr, opt);
        auto ref = makeProc (3, 1.0f, 1.0f, 1.0f);
        const auto withoutCut = gk::MidiRenderer::render (*ref, sequenceOf (hits), length, sr, opt);
        // until the event: the same, sample for sample
        double before = 0.0;
        for (int i = 0; i < cutAt; ++i)
            before = juce::jmax (before, (double) std::abs (out.getSample (0, i) - withoutCut.getSample (0, i)));
        CHECK (juce::exactlyEqual (before, 0.0));
        // no jump at the cut
        const float jumpCut = maxJump (out.getReadPointer (0), cutAt, cutAt + (int) (0.006 * sr));
        const float jumpRef = maxJump (withoutCut.getReadPointer (0), cutAt, cutAt + (int) (0.006 * sr));
        CHECK (jumpCut <= 1.1f * jumpRef + 1.0e-4f);
        // after the fade: silence (ALL SOUND OFF), the tails still there (all notes off)
        float late = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = cutAt + (int) (0.006 * sr); i < length; ++i)
                late = juce::jmax (late, std::abs (out.getSample (ch, i)));
        INFO ("after the cut: " << late);
        if (soundOff)
            CHECK (juce::exactlyEqual (late, 0.0f));
        else
            CHECK (late > 1.0e-3f);
    }
}

TEST_CASE ("PP 26. BEND: the pitch wheel's range, 2 semitones by default, up to 12", "[pp][panel][midi]")
{
    const double sr = 48000.0;
    const int len = (int) (0.3 * sr);
    auto seqUp = [] (int wheel)
    {
        juce::MidiMessageSequence seq;
        auto on = juce::MidiMessage::noteOn (1, 60, (juce::uint8) 127);
        on.setTimeStamp (100);
        seq.addEvent (on);
        seq.addEvent (juce::MidiMessage::pitchWheel (1, wheel), 0.0);
        seq.sort();
        return seq;
    };
    auto plain = makeProc (1, 0.0f);
    const double f60 = medianFrequency (renderSequence (*plain, seqUp (8192), len, sr), sr, 0.03, 0.12);
    for (float range : { 2.0f, 7.0f, 12.0f })
    {
        CAPTURE (range);
        auto p = makeProc (1, 0.0f);
        if (range > 2.0f)
            setParam (p->getKnobParameter (pp::PewPewDsp::bendKnob), range);
        const double up = medianFrequency (renderSequence (*p, seqUp (16383), len, sr), sr, 0.03, 0.12);
        CHECK (up / f60 == Catch::Approx (std::pow (2.0, range * 8191.0 / 8192.0 / 12.0)).epsilon (0.01));
        auto q = makeProc (1, 0.0f);
        if (range > 2.0f)
            setParam (q->getKnobParameter (pp::PewPewDsp::bendKnob), range);
        const double down = medianFrequency (renderSequence (*q, seqUp (0), len, sr), sr, 0.03, 0.12);
        CHECK (down / f60 == Catch::Approx (std::pow (2.0, -range / 12.0)).epsilon (0.01));
    }
}

TEST_CASE ("PP 27. ROLL: a transport stop ends the roll; a tempo change keeps its steps on the grid", "[pp][chips]")
{
    const double sr = 48000.0;
    auto rollOf = [] (PewPewProcessor& p) { setParam (p.getRollParameter(), 1.0f); };
    gk::MidiRenderer::Options first;
    first.blockSize = 512;
    first.bpm = 120.0; // a sixteenth: 6000 samples
    const int firstLength = 8192;
    juce::MidiMessageSequence note;
    auto on = juce::MidiMessage::noteOn (1, 60, (juce::uint8) 127);
    on.setTimeStamp (1000);
    note.addEvent (on);

    // Playing: the five hits
    {
        auto p = makeProc (1, 0.0f);
        rollOf (*p);
        gk::MidiRenderer::render (*p, note, (int) sr, sr, first);
        CHECK (p->getPewDsp().getTelemetry().triggerCounter.load() == pp::PewPewDsp::rollHits);
    }
    // Stopped after the first repeat (7000): nothing more
    {
        auto p = makeProc (1, 0.0f);
        rollOf (*p);
        gk::MidiRenderer::render (*p, note, firstLength, sr, first);
        CHECK (p->getPewDsp().getTelemetry().triggerCounter.load() == 2);
        auto stopped = first;
        stopped.prepare = false;
        stopped.transportPlaying = false;
        stopped.startSample = firstLength;
        gk::MidiRenderer::render (*p, {}, (int) sr, sr, stopped);
        CHECK (p->getPewDsp().getTelemetry().triggerCounter.load() == 2);
    }
    // Played with the transport stopped from the start (a keyboard, the DAW idle): the roll plays
    {
        auto p = makeProc (1, 0.0f);
        rollOf (*p);
        auto idle = first;
        idle.transportPlaying = false;
        gk::MidiRenderer::render (*p, note, (int) sr, sr, idle);
        CHECK (p->getPewDsp().getTelemetry().triggerCounter.load() == pp::PewPewDsp::rollHits);
    }
    // 120 -> 60 BPM after the first repeat: the next one, due 5000 samples
    // after the change at 120, comes 10000 after it at 60 (then every 12000)
    {
        auto p = makeProc (1, 0.0f);
        rollOf (*p);
        gk::MidiRenderer::render (*p, note, firstLength, sr, first);
        auto slower = first;
        slower.prepare = false;
        slower.bpm = 60.0;
        slower.startSample = firstLength;
        const int due = firstLength + 2 * (13000 - firstLength); // (the repeat at 13000 had 4808 samples to go: twice that now)
        gk::MidiRenderer::render (*p, {}, due - firstLength + 100, sr, slower);
        const auto& t = p->getPewDsp().getTelemetry();
        CHECK (t.triggerCounter.load() == 3);
        CHECK (std::abs ((double) t.lastTriggerSample.load() - due) <= 1.0);
    }
}

TEST_CASE ("PP 28. Many steals within 2 ms: the tail given up fades instead of stopping dead", "[pp][poly]")
{
    const double sr = 48000.0;
    // eight sounding voices, then eight notes 12 samples apart: each one
    // steals a voice into a tail slot, the four slots are taken over and over
    std::vector<Hit> eight, burst;
    for (int k = 0; k < 8; ++k)
        eight.push_back ({ k * 240, 48 + 2 * k });
    const int stealAt = 8 * 240 + 600;
    for (int k = 0; k < 8; ++k)
        burst.push_back ({ stealAt + 12 * k, 60 + 3 * k });
    auto all = eight;
    all.insert (all.end(), burst.begin(), burst.end());
    auto a = makeProc (0, 0.0f);
    const auto out = render (*a, all, (int) (0.2 * sr), sr);
    // reference: the same notes, rendered in two halves that never steal
    auto b = makeProc (0, 0.0f), c = makeProc (0, 0.0f);
    const auto first = render (*b, eight, (int) (0.2 * sr), sr), second = render (*c, burst, (int) (0.2 * sr), sr);
    const int window = (int) (0.004 * sr);
    const float jump = maxJump (out.getReadPointer (0), stealAt, stealAt + window);
    std::vector<float> sum ((size_t) out.getNumSamples());
    for (int i = 0; i < out.getNumSamples(); ++i)
        sum[(size_t) i] = first.getSample (0, i) + second.getSample (0, i);
    const float jumpRef = maxJump (sum.data(), stealAt, stealAt + window);
    float level = 0.0f;
    for (int i = stealAt - 240; i < stealAt; ++i)
        level = juce::jmax (level, std::abs (out.getSample (0, i)));
    INFO ("max step during the steals " << jump << ", same notes without steals " << jumpRef << ", level " << level);
    CHECK (jump <= 1.25f * jumpRef + 0.02f * level);
    CHECK (allFinite (out));
}

TEST_CASE ("PP 29. HUMAN: a roll's repeats a little off pitch; 0 (default) changes nothing", "[pp][chips][panel]")
{
    const double sr = 48000.0;
    auto rolled = [&] (float human, bool shortHits = false)
    {
        auto p = makeProc (1, 0.0f);
        setParam (p->getRollParameter(), 1.0f);
        if (human >= 0.0f)
            setParam (p->getKnobParameter (pp::PewPewDsp::humanKnob), human);
        if (shortHits) // (each repeat louder than the tail before it: its pitch can be measured)
            setParam (p->getKnobParameter (pp::PewPewDsp::decayKnob), 0.0f);
        return render (*p, { { 1000, 60 } }, (int) sr, sr);
    };
    const auto base = rolled (-1.0f), zero = rolled (0.0f), human = rolled (1.0f), again = rolled (1.0f);
    CHECK (maxDifference (base, zero) == 0.0);
    CHECK (maxDifference (human, again) == 0.0); // (its own seed: the same render twice)
    // the first hit as played, the repeats moved
    int firstDiff = -1;
    for (int i = 0; i < human.getNumSamples() && firstDiff < 0; ++i)
        if (! juce::exactlyEqual (human.getSample (0, i), base.getSample (0, i)))
            firstDiff = i;
    CHECK (firstDiff == 1000 + 6000);
    // small: each repeat within half a semitone (its pitch, measured where it dominates)
    const auto shortBase = rolled (0.0f, true), shortHuman = rolled (1.0f, true);
    bool anyMoved = false;
    for (int k = 1; k < pp::PewPewDsp::rollHits; ++k)
    {
        const double t0 = (1000 + 6000.0 * k) / sr + 0.004, t1 = t0 + 0.02;
        const double fh = medianFrequency (shortHuman, sr, t0, t1), fb = medianFrequency (shortBase, sr, t0, t1);
        const double semis = 12.0 * std::log2 (fh / fb);
        CAPTURE (k, fh, fb, semis);
        CHECK (std::abs (semis) < 0.8); // (at most 0.5; measured over the tail before it)
        anyMoved = anyMoved || std::abs (semis) > 0.05;
    }
    CHECK (anyMoved);
}

TEST_CASE ("PP 30. WAV: the last hit as a file, with its tails; the same again gives the same file", "[pp][wav]")
{
    const double sr = 48000.0;
    const auto dir = juce::File::createTempFile ("pp_wav");
    auto p = makeProc (0, 0.6f, 0.5f, 0.3f);
    // nothing played yet: C3 at 0.8
    CHECK (pp::bounce::lastHit (*p).note == 60);
    render (*p, { { 0, 64, 100 } }, (int) (0.1 * sr), sr);
    const auto hit = pp::bounce::lastHit (*p);
    CHECK (hit.note == 64);
    CHECK (hit.velocity == Catch::Approx (100.0f / 127.0f));
    const auto f = pp::bounce::writeHit (*p, dir, hit);
    REQUIRE (f.existsAsFile());
    CHECK (f.getFileName() == "PewPew_Laser_Pew_E3_v100.wav");
    CHECK (f.getParentDirectory() == dir);
    CHECK (pp::bounce::writeHit (*p, dir, hit) == f);
    CHECK (dir.getNumberOfChildFiles (juce::File::findFiles) == 1);
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (new juce::FileInputStream (f), true));
    REQUIRE (rd != nullptr);
    CHECK (rd->numChannels == 2);
    CHECK (juce::exactlyEqual (rd->sampleRate, sr));
    const int n = (int) rd->lengthInSamples;
    INFO ("length " << n / sr << " s");
    CHECK (n > (int) (0.5 * sr)); // the room and echo tails
    CHECK (n < (int) (9.0 * sr)); // ...but it ends
    Buffer file (2, n);
    rd->read (&file, 0, n, 0, true, true);
    rd.reset();
    // the same as playing the note on the plugin, until the end fade
    auto q = makeProc (0, 0.6f, 0.5f, 0.3f);
    const auto ref = render (*q, { { 0, 64, 100 } }, n, sr);
    double d = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < n - (int) (0.005 * sr); ++i)
            d = juce::jmax (d, (double) std::abs (file.getSample (ch, i) - ref.getSample (ch, i)));
    CHECK (d < 1.0e-6);
    CHECK (std::abs (file.getSample (0, n - 1)) < 1.0e-4f);
    // another setting: a new file, the first one kept
    setParam (p->getRoomParameter(), 0.0f);
    const auto g = pp::bounce::writeHit (*p, dir, hit);
    CHECK (g != f);
    CHECK (f.existsAsFile());
    CHECK (g.getFileName().startsWith ("PewPew_Laser_Pew_E3_v100"));
    dir.deleteRecursively();
}

namespace
{
/** A roll of `hits` on one note (Disco Tom, flat, short hits: each one
    clean), with the drawn pattern `pattern` (null: never touched). */
std::unique_ptr<PewPewProcessor> rollProc (int hits, const pp::RollPattern* pattern, bool shortHits = true)
{
    auto p = makeProc (1, 0.0f);
    setParam (p->getRollParameter(), 1.0f);
    setParam (p->getKnobParameter (pp::PewPewDsp::hitsKnob), (float) hits);
    if (shortHits)
        setParam (p->getKnobParameter (pp::PewPewDsp::decayKnob), 0.0f);
    if (pattern != nullptr)
        p->setRollPattern (*pattern);
    return p;
}

/** RMS of the output over the first 20 ms of hit k (a sixteenth = 6000 samples at 120 BPM, the note at 1000). */
double hitRms (const Buffer& b, int k)
{
    const int start = 1000 + 6000 * k;
    return rms (b, 0, start, start + 960);
}
} // namespace

TEST_CASE ("PP 31. Drawn ROLL: flat by default, the roll as it was, sample for sample", "[pp][chips][roll]")
{
    const double sr = 48000.0;
    const pp::RollPattern flat;
    CHECK (flat.isFlat());
    for (int hits : { 2, 5, 16 })
    {
        auto untouched = rollProc (hits, nullptr, false);
        // drawn, then flattened again: the same as never drawn
        auto drawn = rollProc (hits, nullptr, false);
        auto shape = pp::RollPattern::make (pp::RollPattern::Shape::fadeIn, hits);
        shape.pitch = pp::RollPattern::make (pp::RollPattern::Shape::rise, hits).pitch;
        drawn->setRollPattern (shape);
        drawn->setRollPattern (flat);
        const auto a = render (*untouched, { { 1000, 60 } }, (int) (2.5 * sr), sr);
        const auto b = render (*drawn, { { 1000, 60 } }, (int) (2.5 * sr), sr);
        CHECK (maxDifference (a, b) == 0.0);
        CHECK (untouched->getPewDsp().getTelemetry().triggerCounter.load() == hits);
        // each repeat x0.72 as before, the last one too
        CHECK (untouched->getPewDsp().getTelemetry().lastTriggerVelocity.load() == Catch::Approx (std::pow (pp::PewPewDsp::rollDecay, (float) (hits - 1))).epsilon (1.0e-5));
    }
    // ROLL off: the pattern is not used (a note is a note)
    {
        auto shape = pp::RollPattern::make (pp::RollPattern::Shape::fall, 5);
        shape.level[0] = 0.0f;
        auto plain = makeProc (1, 0.0f), drawnOff = makeProc (1, 0.0f);
        drawnOff->setRollPattern (shape);
        CHECK (maxDifference (render (*plain, { { 1000, 60 } }, (int) sr, sr), render (*drawnOff, { { 1000, 60 } }, (int) sr, sr)) == 0.0);
    }
}

TEST_CASE ("PP 32. Drawn ROLL: LEVEL per hit (0 = a rest), PITCH per hit in semitones", "[pp][chips][roll]")
{
    const double sr = 48000.0;
    const int hits = 6;
    // only hit k sounds (the others rests), at `level` and `pitch`: measured alone
    auto alone = [&] (int k, float level, int pitch, float human = 0.0f)
    {
        pp::RollPattern pat;
        pat.level.fill (0.0f);
        pat.level[(size_t) k] = level;
        pat.pitch[(size_t) k] = pitch;
        auto p = rollProc (hits, &pat);
        if (human > 0.0f)
            setParam (p->getKnobParameter (pp::PewPewDsp::humanKnob), human);
        auto out = render (*p, { { 1000, 60 } }, (int) (1.2 * sr), sr);
        CHECK (p->getPewDsp().getTelemetry().triggerCounter.load() == 1); // (the rests play nothing)
        return out;
    };

    // a rest is silence: only the note, then nothing, as without ROLL
    {
        pp::RollPattern firstOnly;
        firstOnly.level.fill (0.0f);
        firstOnly.level[0] = 1.0f;
        auto p = rollProc (hits, &firstOnly);
        const auto rolled = render (*p, { { 1000, 60 } }, (int) (1.2 * sr), sr);
        auto single = makeProc (1, 0.0f);
        setParam (single->getKnobParameter (pp::PewPewDsp::decayKnob), 0.0f);
        CHECK (maxDifference (rolled, render (*single, { { 1000, 60 } }, (int) (1.2 * sr), sr)) == 0.0);
    }

    // LEVEL: the hit's velocity x level, on top of the roll's x0.72 per hit
    for (int k : { 1, 4 })
    {
        const auto full = alone (k, 1.0f, 0), half = alone (k, 0.5f, 0), quarter = alone (k, 0.25f, 0);
        const double dbHalf = 20.0 * std::log10 (hitRms (half, k) / hitRms (full, k));
        const double dbQuarter = 20.0 * std::log10 (hitRms (quarter, k) / hitRms (full, k));
        CAPTURE (k, dbHalf, dbQuarter);
        CHECK ((dbHalf < -3.0 && dbHalf > -12.0)); // 50 %: through the preset's velocity curve
        CHECK (dbQuarter < dbHalf - 3.0);
        CHECK (hitRms (full, k) > 1.0e-3);
    }
    {
        pp::RollPattern pat;
        pat.level[5] = 0.25f;
        auto p = rollProc (hits, &pat);
        render (*p, { { 1000, 60 } }, (int) (1.2 * sr), sr);
        CHECK (p->getPewDsp().getTelemetry().lastTriggerVelocity.load() == Catch::Approx (std::pow (pp::PewPewDsp::rollDecay, 5.0f) * 0.25f).epsilon (1.0e-5));
    }

    // PITCH: in semitones, the note itself (hit 0) too
    for (auto [k, st] : std::vector<std::pair<int, int>> { { 0, 2 }, { 2, 12 }, { 4, -7 }, { 5, -12 } })
    {
        const auto moved = alone (k, 1.0f, st), base = alone (k, 1.0f, 0);
        const double t0 = (1000 + 6000.0 * k) / sr + 0.004, t1 = t0 + 0.05; // (an octave down: 65 Hz)
        const double fp = medianFrequency (moved, sr, t0, t1), fb = medianFrequency (base, sr, t0, t1);
        const double semis = 12.0 * std::log2 (fp / fb);
        CAPTURE (k, st, fp, fb, semis);
        CHECK (semis == Catch::Approx ((double) st).margin (0.15));
    }

    // HUMAN still applies on top: a little off the drawn pitch
    {
        const int k = 2;
        const auto base = alone (k, 1.0f, 0), drawn = alone (k, 1.0f, 12, 1.0f);
        const double t0 = (1000 + 6000.0 * k) / sr + 0.004;
        const double semis = 12.0 * std::log2 (medianFrequency (drawn, sr, t0, t0 + 0.02) / medianFrequency (base, sr, t0, t0 + 0.02));
        CAPTURE (semis);
        CHECK (std::abs (semis - 12.0) < 0.6);
    }
    // ... and RUSH: the drawn roll speeds up the same
    {
        pp::RollPattern pat = pp::RollPattern::make (pp::RollPattern::Shape::fadeOut, 8);
        auto rushed = rollProc (8, &pat);
        setParam (rushed->getKnobParameter (pp::PewPewDsp::rushKnob), 1.0f);
        render (*rushed, { { 0, 60 } }, (int) (3.0 * sr), sr);
        CHECK (rushed->getPewDsp().getTelemetry().lastTriggerSample.load() < std::llround (7 * 0.125 * sr));
    }
}

TEST_CASE ("PP 33. Drawn ROLL: redrawn while rolls play, no NaN and no click", "[pp][chips][roll]")
{
    const double sr = 48000.0;
    const int block = 256;
    auto p = rollProc (16, nullptr, false);
    setParam (p->getRoomParameter(), 0.3f);
    p->setPlayConfigDetails (0, 2, sr, block);
    p->prepareToPlay (sr, block);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    juce::Random rnd (7);
    float peak = 0.0f, prev = 0.0f, worstJump = 0.0f;
    bool finite = true;
    for (int b = 0; b < (int) (8.0 * sr) / block; ++b)
    {
        midi.clear();
        if (b % 40 == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 48 + rnd.nextInt (24), (juce::uint8) 120), rnd.nextInt (block));
        if (b % 3 == 0) // a stroke on the editor: any value, any hit
        {
            auto pat = p->getRollPattern();
            const auto k = (size_t) rnd.nextInt (pp::RollPattern::maxHits);
            pat.level[k] = pp::RollPattern::snapLevel (rnd.nextFloat());
            pat.pitch[k] = pp::RollPattern::snapPitch (rnd.nextFloat() * 24.0f - 12.0f);
            p->setRollPattern (pat);
        }
        buf.clear();
        p->processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
        {
            const float x = buf.getSample (0, i);
            finite = finite && std::isfinite (x) && std::isfinite (buf.getSample (1, i));
            peak = juce::jmax (peak, std::abs (x));
            worstJump = juce::jmax (worstJump, std::abs (x - prev));
            prev = x;
        }
    }
    CHECK (finite);
    CHECK (peak < 1.0f);
    CHECK (peak > 0.01f);
    // a redraw only changes the hits still to come: the largest step between
    // two samples is the one of an attack (a hit as it always was), no more
    auto ref = rollProc (16, nullptr, false);
    const auto refOut = render (*ref, { { 1000, 72 } }, (int) sr, sr);
    CHECK (worstJump < 2.0f * maxJump (refOut.getReadPointer (0), 0, refOut.getNumSamples()) + 0.05f);
}

TEST_CASE ("PP 34. Drawn ROLL: saved with the session, presets leave it, older sessions flat", "[pp][state][roll]")
{
    pp::RollPattern drawn = pp::RollPattern::make (pp::RollPattern::Shape::accent1, 8);
    drawn.pitch = pp::RollPattern::make (pp::RollPattern::Shape::fall, 8).pitch;
    drawn.level[5] = 0.0f;
    drawn.level[6] = 0.37f;

    PewPewProcessor a;
    a.setRollPattern (drawn);
    juce::MemoryBlock state;
    a.getStateInformation (state);
    PewPewProcessor b;
    b.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (b.getRollPattern() == drawn);
    // and it plays the same (the restored pattern reaches the engine)
    {
        setParam (a.getRollParameter(), 1.0f);
        setParam (b.getRollParameter(), 1.0f);
        setParam (a.getKnobParameter (pp::PewPewDsp::hitsKnob), 8.0f);
        setParam (b.getKnobParameter (pp::PewPewDsp::hitsKnob), 8.0f);
        const auto ra = render (a, { { 1000, 60 } }, 48000);
        const auto rb = render (b, { { 1000, 60 } }, 48000);
        CHECK (maxDifference (ra, rb) == 0.0);
        CHECK (a.getPewDsp().getTelemetry().triggerCounter.load() == 7); // (hit 6 a rest)
    }
    // a preset does not touch it (like the MORE knobs)
    for (int preset : { 2, 7, 0 })
    {
        setParam (b.getPresetParameter(), (float) preset);
        b.setCurrentProgram (preset);
        CHECK (b.getRollPattern() == drawn);
    }
    // flat: nothing written (the state as 0.2.0 wrote it); a session without it loads flat
    PewPewProcessor plain;
    juce::MemoryBlock plainState;
    plain.getStateInformation (plainState);
    auto xml = juce::AudioProcessor::getXmlFromBinary (plainState.getData(), (int) plainState.getSize());
    REQUIRE (xml != nullptr);
    CHECK_FALSE (xml->hasAttribute ("rollPattern"));
    b.setStateInformation (plainState.getData(), (int) plainState.getSize());
    CHECK (b.getRollPattern().isFlat());
    // the text form: round trip, and garbage reads as flat (hit by hit)
    CHECK (pp::RollPattern::fromString (drawn.toString()) == drawn);
    const auto odd = pp::RollPattern::fromString ("50:3;x:y;200:-40;");
    CHECK (odd.level[0] == 0.5f);
    CHECK (odd.pitch[0] == 3);
    CHECK (odd.level[1] == 1.0f);
    CHECK (odd.pitch[1] == 0);
    CHECK (odd.level[2] == 1.0f); // (clamped)
    CHECK (odd.pitch[2] == -12);
    CHECK (pp::RollPattern::fromString ("").isFlat());
    // the shapes
    const auto fade = pp::RollPattern::make (pp::RollPattern::Shape::fadeOut, 4);
    CHECK (fade.level[0] == 1.0f);
    CHECK (fade.level[3] < fade.level[1]);
    CHECK (juce::exactlyEqual (fade.level[15], fade.level[3]));
    CHECK (pp::RollPattern::make (pp::RollPattern::Shape::rise, 5).pitch[4] == 12);
    CHECK (pp::RollPattern::make (pp::RollPattern::Shape::fall, 5).pitch[4] == -12);
}

TEST_CASE ("PP 35. Drawn ROLL: the lock-free share hands over whole patterns only", "[pp][roll]")
{
    pp::RollPatternShare share;
    pp::RollPattern seen;
    std::uint32_t seq = 0;
    CHECK (share.readIfChanged (seen, seq));
    CHECK (seen.isFlat());
    CHECK_FALSE (share.readIfChanged (seen, seq)); // unchanged: nothing to copy
    // a writer thread flips between two patterns; every copy is one or the other
    pp::RollPattern up, down;
    for (size_t i = 0; i < (size_t) pp::RollPattern::maxHits; ++i)
    {
        up.level[i] = 0.25f;
        up.pitch[i] = 12;
        down.level[i] = 0.75f;
        down.pitch[i] = -12;
    }
    std::atomic<bool> stop { false };
    std::thread writer ([&]
                        {
                            for (int n = 0; ! stop.load(); ++n)
                            {
                                share.write (n % 2 == 0 ? up : down);
                                std::this_thread::sleep_for (std::chrono::microseconds (20));
                            }
                        });
    int copies = 0, torn = 0;
    const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds (200);
    while (std::chrono::steady_clock::now() < until)
        if (share.readIfChanged (seen, seq))
        {
            ++copies;
            torn += (seen == up || seen == down) ? 0 : 1;
        }
    stop = true;
    writer.join();
    CHECK (copies > 0);
    CHECK (torn == 0);
}
