// Build-up / riser modules (FrenchFilterBuild.h) and the build presets.

#include "TestHelpers.h"
#include <catch2/catch_approx.hpp>
#include <algorithm>
#include <cstring>

using namespace fftest;
using ff::FrenchFilterProcessor;
namespace ts = gk::testsignals;

namespace
{
const juce::StringArray buildPresets { "Soft Build", "Festival Build", "Barber Pole", "Noise Wash", "Snare Roll", "Drop Ready" };

struct FixedPlayHead final : public juce::AudioPlayHead
{
    double bpm = 120.0, sr = 48000.0;
    juce::int64 pos = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (true);
        info.setPpqPosition ((double) pos / sr * bpm / 60.0);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return info;
    }
};

/** A preset JSON (from the built-in ones) with `build` set on its high side. */
juce::String withBuild (const juce::String& presetName, const juce::String& newName, const juce::var& highBuild, const juce::var& lowBuild = {})
{
    const auto pm = FrenchFilterProcessor::loadBuiltInPresets();
    const int i = pm.indexOf (presetName);
    REQUIRE (i >= 0);
    auto json = juce::JSON::parse (gk::PresetManager::toJson (pm[i]));
    json.getDynamicObject()->setProperty ("name", newName);
    if (! highBuild.isVoid())
        json.getProperty ("high", {}).getDynamicObject()->setProperty ("build", highBuild);
    if (! lowBuild.isVoid())
        json.getProperty ("low", {}).getDynamicObject()->setProperty ("build", lowBuild);
    return juce::JSON::toString (json);
}

std::unique_ptr<FrenchFilterProcessor> procFor (const juce::String& json, float amount, double sr, int block = 512)
{
    gk::PresetManager pm;
    const auto r = pm.add (json);
    REQUIRE (r.wasOk());
    auto p = std::make_unique<FrenchFilterProcessor> (std::move (pm));
    setLayout (*p, 2);
    setParam (p->getAmountParameter(), amount);
    p->prepareToPlay (sr, block);
    return p;
}

std::unique_ptr<FrenchFilterProcessor> builtIn (const juce::String& name, float amount, double sr, int block = 512)
{
    auto p = std::make_unique<FrenchFilterProcessor>();
    setLayout (*p, 2);
    setParam (p->getPresetParameter(), (float) p->getPresets().indexOf (name));
    setParam (p->getAmountParameter(), amount);
    p->prepareToPlay (sr, block);
    return p;
}

Buffer runWith (juce::AudioProcessor& p, FixedPlayHead* head, const Buffer& in, std::function<void (int)> beforeBlock = {})
{
    p.setPlayHead (head);
    Buffer io (in);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < io.getNumSamples(); pos += 512)
    {
        const int n = juce::jmin (512, io.getNumSamples() - pos);
        if (head != nullptr)
            head->pos = pos;
        if (beforeBlock)
            beforeBlock (pos);
        Buffer view (io.getArrayOfWritePointers(), io.getNumChannels(), pos, n);
        p.processBlock (view, midi);
    }
    p.setPlayHead (nullptr);
    return io;
}

double energy (const Buffer& b, int from, int to)
{
    double e = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = from; i < to; ++i)
            e += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return e;
}

double diffDb (const Buffer& a, const Buffer& b, int from, int to)
{
    double e = 0.0;
    for (int ch = 0; ch < a.getNumChannels(); ++ch)
        for (int i = from; i < to; ++i)
        {
            const double d = (double) a.getSample (ch, i) - b.getSample (ch, i);
            e += d * d;
        }
    return 10.0 * std::log10 ((e + 1.0e-30) / (energy (a, from, to) + 1.0e-30));
}

juce::var obj (std::initializer_list<std::pair<const char*, juce::var>> kv)
{
    auto* o = new juce::DynamicObject();
    for (const auto& [k, v] : kv)
        o->setProperty (k, v);
    return juce::var (o);
}

/** Largest local HF burst (5 ms windows of the 2nd difference above 8 kHz)
    over the median of its +-50 ms neighbourhood, in dB: a click stands out,
    steady noise, gate edges and filter sweeps do not. */
double worstClickDb (const Buffer& b, double sr)
{
    gk::TptSvf h1, h2;
    const auto c1 = gk::TptSvf::Coeffs::make (8000.0, sr, 0.541), c2 = gk::TptSvf::Coeffs::make (8000.0, sr, 1.307);
    const int win = (int) (0.005 * sr);
    const auto* y = b.getReadPointer (0);
    std::vector<double> bursts;
    double acc = 0.0;
    for (int i = 2; i < b.getNumSamples(); ++i)
    {
        const double d2 = (double) y[i] - 2.0 * y[i - 1] + y[i - 2];
        const double hp = h2.processHighpass (h1.processHighpass (d2, c1), c2);
        acc += hp * hp;
        if (i % win == 0)
        {
            bursts.push_back (10.0 * std::log10 (acc / win + 1.0e-20));
            acc = 0.0;
        }
    }
    double worst = -200.0;
    for (size_t k = 10; k + 10 < bursts.size(); ++k)
    {
        std::vector<double> around (bursts.begin() + (long) k - 10, bursts.begin() + (long) k + 11);
        std::nth_element (around.begin(), around.begin() + 10, around.end());
        worst = juce::jmax (worst, bursts[k] - around[10]);
    }
    return worst;
}
} // namespace

//==============================================================================
TEST_CASE ("14. Build modules at 0 (or absent): bit-exact with the preset without them", "[dsp][build]")
{
    const double sr = 48000.0;
    const auto in = ts::grooveLoop (sr, 120.0, 1, true);
    const auto zero = obj ({ { "rise", obj ({ { "mix", 0.0 } }) }, { "gate", obj ({ { "depth", 0.0 } }) }, { "noise", obj ({ { "level", 0.0 } }) },
                             { "delay", obj ({ { "send", 0.0 } }) }, { "width", obj ({ { "amount", 0.0 } }) } });
    const auto pm = FrenchFilterProcessor::loadBuiltInPresets();
    for (int i = 0; i < 16; ++i)
        for (float knob : { 0.1f, 0.9f })
        {
            CAPTURE (pm[i].name, knob);
            auto a = procFor (gk::PresetManager::toJson (pm[i]), knob, sr);
            auto b = procFor (withBuild (pm[i].name, pm[i].name, zero, zero), knob, sr);
            const auto oa = processBlocks (*a, in, { 512 });
            const auto ob = processBlocks (*b, in, { 512 });
            for (int ch = 0; ch < 2; ++ch)
                CHECK (std::memcmp (oa.getReadPointer (ch), ob.getReadPointer (ch), sizeof (float) * (size_t) in.getNumSamples()) == 0);
        }
}

TEST_CASE ("15. Each build module is audible, finite and under the ceiling", "[dsp][build]")
{
    const double sr = 48000.0;
    const auto in = ts::grooveLoop (sr, 120.0, 2, true);
    const std::vector<std::pair<const char*, juce::var>> modules {
        { "rise", obj ({ { "rise", obj ({ { "mix", 0.5 }, { "bars", 1.0 }, { "feedback", 0.5 } }) } }) },
        { "gate", obj ({ { "gate", obj ({ { "depth", 0.9 }, { "fromSteps", 1.0 }, { "toSteps", 8.0 } }) } }) },
        { "noise", obj ({ { "noise", obj ({ { "level", 0.3 } }) } }) },
        { "delay", obj ({ { "delay", obj ({ { "send", 0.5 }, { "feedback", 0.6 }, { "pingPong", true } }) } }) },
        { "width", obj ({ { "width", obj ({ { "amount", 1.2 } }) } }) },
    };
    for (const auto& [name, build] : modules)
        for (double rate : { 44100.0, 96000.0 })
        {
            CAPTURE (name, rate);
            const auto loop = ts::grooveLoop (rate, 120.0, 2, true);
            auto plain = procFor (withBuild ("Clean Cut", "Plain", {}), 0.95f, rate);
            auto with = procFor (withBuild ("Clean Cut", "Built", build), 0.95f, rate);
            const auto op = processBlocks (*plain, loop, { 512 });
            const auto ow = processBlocks (*with, loop, { 512 });
            const int from = (int) (0.5 * rate);
            const double d = diffDb (op, ow, from, loop.getNumSamples());
            CAPTURE (d);
            CHECK (d > -25.0);
            CHECK (allFinite (ow));
            CHECK (ow.getMagnitude (0, ow.getNumSamples()) < 1.0f);
            CHECK (ow.getMagnitude (1, ow.getNumSamples()) < 1.0f);
            juce::ignoreUnused (in, sr);
        }
}

TEST_CASE ("16. Build: the width module leaves the mono sum alone", "[dsp][build]")
{
    const double sr = 48000.0;
    auto in = ts::grooveLoop (sr, 120.0, 1, true);
    in.applyGain (0.3f); // (under the safety clipper, which works per channel)
    auto plain = procFor (withBuild ("Clean Cut", "Plain", {}), 0.9f, sr);
    auto with = procFor (withBuild ("Clean Cut", "Wide", obj ({ { "width", obj ({ { "amount", 1.5 } }) } })), 0.9f, sr);
    const auto op = processBlocks (*plain, in, { 512 });
    const auto ow = processBlocks (*with, in, { 512 });
    double worst = 0.0, peak = 0.0;
    for (int i = 0; i < in.getNumSamples(); ++i)
    {
        worst = juce::jmax (worst, std::abs ((double) ow.getSample (0, i) + ow.getSample (1, i) - op.getSample (0, i) - op.getSample (1, i)));
        peak = juce::jmax (peak, std::abs ((double) op.getSample (0, i) + op.getSample (1, i)));
    }
    CAPTURE (worst, peak);
    CHECK (worst < 1.0e-5 * peak + 1.0e-6); // (under the safety clipper)
}

TEST_CASE ("17. Build: the delay and the gate follow the tempo", "[dsp][build][sync]")
{
    const double sr = 48000.0;
    for (double bpm : { 90.0, 128.0 })
    {
        CAPTURE (bpm);
        // DELAY: one click in, its repeat at 0.75 beat
        {
            auto p = procFor (withBuild ("Clean Cut", "Echo", obj ({ { "delay", obj ({ { "send", 1.0 }, { "feedback", 0.0 }, { "beats", 0.75 }, { "start", 0.0 },
                                                                                       { "lowCutHz", 20.0 }, { "highCutHz", 20000.0 } }) } })),
                              1.0f, sr);
            FixedPlayHead head;
            head.bpm = bpm;
            Buffer in (2, (int) (2.0 * sr));
            in.clear();
            const int at = (int) (0.5 * sr);
            in.setSample (0, at, 0.5f);
            in.setSample (1, at, 0.5f);
            const auto out = runWith (*p, &head, in);
            const int expected = at + (int) std::round (0.75 * 60.0 / bpm * sr) + p->getLatencySamples();
            int best = at + 200;
            for (int i = at + 200; i < out.getNumSamples(); ++i)
                if (std::abs (out.getSample (0, i)) > std::abs (out.getSample (0, best)))
                    best = i;
            CAPTURE (best, expected);
            CHECK (std::abs (best - expected) <= 8);
        }
        // GATE: at the top of the knob, 8 steps a beat
        {
            auto p = procFor (withBuild ("Clean Cut", "Roll", obj ({ { "gate", obj ({ { "depth", 1.0 }, { "start", 0.0 }, { "fromSteps", 1.0 }, { "toSteps", 8.0 } }) } })),
                              1.0f, sr);
            FixedPlayHead head;
            head.bpm = bpm;
            const auto in = ts::sine (2, (int) (3.0 * sr), sr, 1000.0, 0.3f);
            const auto out = runWith (*p, &head, in);
            // envelope (1 ms RMS), then its autocorrelation peak
            const int hop = (int) (0.001 * sr);
            std::vector<double> env;
            for (int i = (int) sr; i + hop < out.getNumSamples(); i += hop)
                env.push_back (std::sqrt (energy (out, i, i + hop) / hop));
            const double mean = std::accumulate (env.begin(), env.end(), 0.0) / (double) env.size();
            for (auto& v : env)
                v -= mean;
            const int expectedLag = (int) std::round (60.0 / bpm / 8.0 * 1000.0);
            int bestLag = 0;
            double bestValue = -1.0e30;
            for (int lag = 20; lag < 120; ++lag)
            {
                double acc = 0.0;
                for (size_t i = 0; i + (size_t) lag < env.size(); ++i)
                    acc += env[i] * env[i + (size_t) lag];
                if (acc > bestValue)
                {
                    bestValue = acc;
                    bestLag = lag;
                }
            }
            CAPTURE (bestLag, expectedLag);
            CHECK (std::abs (bestLag - expectedLag) <= 1);
        }
    }
}

TEST_CASE ("18. Build presets: load, sweep 0 -> 100 % over 8 bars without a click, stay under the ceiling", "[dsp][build][zipper]")
{
    const double sr = 48000.0, bpm = 124.0;
    const int n = (int) (8 * 4 * 60.0 / bpm * sr);
    const auto pad = ts::chordPad (sr, (double) n / sr, -6.0f);
    for (const auto& name : buildPresets)
        for (bool right : { true, false })
        {
            CAPTURE (name, right);
            auto p = builtIn (name, 0.5f, sr);
            REQUIRE (p->getPresets()[p->getPresetParameter().getIndex()].name == name);
            FixedPlayHead head;
            head.bpm = bpm;
            const auto out = runWith (*p, &head, pad, [&] (int pos)
                                      {
                                          const float x = (float) pos / (float) n;
                                          setParam (p->getAmountParameter(), right ? 0.5f + 0.5f * x : 0.5f - 0.5f * x);
                                      });
            CHECK (allFinite (out));
            CHECK (out.getMagnitude (0, out.getNumSamples()) <= gk::SafetyClipper::ceiling);
            CHECK (out.getMagnitude (1, out.getNumSamples()) <= gk::SafetyClipper::ceiling);
            const double click = worstClickDb (out, sr);
            CAPTURE (click);
            CHECK (click < 15.0);
        }
}

TEST_CASE ("19. Build presets: silence in, silence out (the noise follows the music)", "[dsp][build]")
{
    const double sr = 48000.0;
    Buffer silence (2, (int) sr);
    silence.clear();
    for (const auto& name : buildPresets)
        for (float knob : { 0.0f, 1.0f })
        {
            CAPTURE (name, knob);
            auto p = builtIn (name, knob, sr);
            const auto out = processBlocks (*p, silence, { 512 });
            CHECK (juce::exactlyEqual (out.getMagnitude (0, out.getNumSamples()), 0.0f));
        }
}
