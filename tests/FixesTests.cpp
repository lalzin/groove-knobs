// Tail length, host bars, reset, FREE TAIL and the cutoff readout.

#include "TestHelpers.h"
#include "FrenchFilterEditor.h"
#include <catch2/catch_approx.hpp>
#include <cstring>

using namespace fftest;
using ff::FrenchFilterProcessor;
namespace ts = gk::testsignals;

namespace
{
const int numPresets = FrenchFilterProcessor::loadBuiltInPresets().size();

std::unique_ptr<FrenchFilterProcessor> makeProc (int numChannels, double sr, int preset, float amount, bool freeTail, int block = 512)
{
    auto p = std::make_unique<FrenchFilterProcessor>();
    setLayout (*p, numChannels);
    setParam (p->getPresetParameter(), (float) preset);
    setParam (p->getAmountParameter(), amount);
    setParam (p->getFreeTailParameter(), freeTail ? 1.0f : 0.0f);
    p->prepareToPlay (sr, block);
    return p;
}

int presetIndex (const juce::String& name)
{
    const auto pm = FrenchFilterProcessor::loadBuiltInPresets();
    for (int i = 0; i < pm.size(); ++i)
        if (pm[i].name == name)
            return i;
    return -1;
}

/** Peak of `b` (all channels) in [from, to). */
float peakIn (const Buffer& b, int from, int to)
{
    float p = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        p = juce::jmax (p, b.getMagnitude (ch, from, to - from));
    return p;
}

double rmsDb (const Buffer& b, int from, int to)
{
    double e = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = from; i < to; ++i)
            e += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return 10.0 * std::log10 (juce::jmax (1.0e-30, e / ((double) b.getNumChannels() * (to - from))));
}

struct BarPlayHead final : public juce::AudioPlayHead
{
    double bpm = 120.0, sampleRate = 48000.0, startBeats = 0.0;
    int numerator = 3, denominator = 4;
    juce::int64 samplePosition = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (true);
        info.setPpqPosition (startBeats + (double) samplePosition / sampleRate * bpm / 60.0);
        info.setTimeInSamples (samplePosition);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { numerator, denominator });
        return info;
    }
};
} // namespace

//==============================================================================
TEST_CASE ("9. Tail: the reported tail covers the longest room's ring-out (-60 dB)", "[dsp][tail]")
{
    // Every side with a room, at full travel: 1 s of loud noise, then silence.
    // The time for the output to fall 60 dB under the input's peak must fit in
    // getTailLengthSeconds() (hosts keep processing that long after a clip).
    const double sr = 48000.0;
    double longest = 0.0;
    for (int preset = 0; preset < numPresets; ++preset)
        for (float knob : { 0.0f, 1.0f })
        {
            auto proc = makeProc (2, sr, preset, knob, false);
            const int noiseLen = (int) sr, total = (int) (12.0 * sr);
            Buffer in (2, total);
            in.clear();
            const auto noise = ts::whiteNoise (2, noiseLen, 0.5f, 3u);
            for (int ch = 0; ch < 2; ++ch)
                in.copyFrom (ch, 0, noise, ch, 0, noiseLen);
            const auto out = processBlocks (*proc, in, { 512 });
            const int win = (int) (0.05 * sr);
            int lastLoud = noiseLen;
            for (int i = noiseLen; i + win <= total; i += win)
                if (peakIn (out, i, i + win) > 0.5f * 1.0e-3f)
                    lastLoud = i + win;
            const double seconds = (double) (lastLoud - noiseLen) / sr;
            longest = juce::jmax (longest, seconds);
            CAPTURE (preset, knob, seconds);
            CHECK (seconds <= proc->getTailLengthSeconds());
        }
    UNSCOPED_INFO ("longest ring-out: " << longest << " s");
    CHECK (longest > 1.0); // (the long rooms do ring: the measure is not empty)
    CHECK (FrenchFilterProcessor().getTailLengthSeconds() < longest + 1.5); // and not much more
}

TEST_CASE ("10. Phaser bars follow the host's time signature", "[dsp][sync]")
{
    // gk::lfo::phaseFromBeats assumes 4 beats a bar; in 3/4 a 2-bar phaser
    // must take 6 beats.
    CHECK (ff::FrenchFilterDsp::phaseFromBars (6.0, 2.0, 3.0) == Catch::Approx (0.0).margin (1.0e-12));
    CHECK (ff::FrenchFilterDsp::phaseFromBars (3.0, 2.0, 3.0) == Catch::Approx (0.5));
    CHECK (juce::exactlyEqual (ff::FrenchFilterDsp::phaseFromBars (3.0, 2.0, 4.0, 0.25), gk::lfo::phaseFromBeats (3.0, 2.0, 0.25))); // 4/4: unchanged

    const double sr = 48000.0;
    for (int numerator : { 3, 4, 7 })
    {
        auto proc = makeProc (2, sr, 0, 0.0f, false); // full low side: the phaser is in
        BarPlayHead head;
        head.sampleRate = sr;
        head.numerator = numerator;
        head.startBeats = 5.25;
        proc->setPlayHead (&head);
        const auto pm = FrenchFilterProcessor::loadBuiltInPresets();
        const auto preset = ff::FrenchFilterPreset::fromJson (pm[0].json);
        const auto in = ts::whiteNoise (2, 512, 0.3f, 1u);
        auto io = in;
        juce::MidiBuffer midi;
        proc->processBlock (io, midi);
        // the engine's phase is that of its last control tick (within 8 oversampled samples)
        const double beatsEnd = head.startBeats + 512.0 / sr * 2.0;
        const double expected = ff::FrenchFilterDsp::phaseFromBars (beatsEnd, preset.low.phaserBars, (double) numerator);
        CAPTURE (numerator, expected);
        CHECK (proc->getFrenchFilterDsp().getModulationPhase() == Catch::Approx (expected).margin (1.0e-3));
        proc->setPlayHead (nullptr);
    }
}

TEST_CASE ("11. Reset: the engine restarts like a new one (no stale pump depth)", "[dsp][reset]")
{
    const double sr = 44100.0;
    const int pump = presetIndex ("Hard Pump");
    REQUIRE (pump >= 0);
    const auto drums = ts::whiteNoise (2, 8192, 0.6f, 21u);
    const auto after = ts::whiteNoise (2, 4096, 0.6f, 22u);
    juce::MidiBuffer midi;
    for (int nextPreset : { 0, pump })
    {
        // A: plays the pump preset hard, is reset, plays `nextPreset`
        ff::FrenchFilterDsp a, b;
        const auto pm = FrenchFilterProcessor::loadBuiltInPresets();
        a.setPresets (pm);
        b.setPresets (pm);
        a.prepare (sr, 4096, 2);
        b.prepare (sr, 4096, 2);
        gk::BlockTiming timing;
        timing.beatsPerSample = 120.0 / 60.0 / sr;
        std::vector<float> full (8192, -1.0f), other (4096, 0.8f);
        a.setPreset (pump);
        auto x = drums;
        a.processWet (x, 4096, full.data(), timing);
        a.reset();
        a.setPreset (nextPreset);
        b.setPreset (nextPreset);
        auto ya = after, yb = after;
        a.processWet (ya, 4096, other.data(), timing);
        b.processWet (yb, 4096, other.data(), timing);
        for (int ch = 0; ch < 2; ++ch)
            CHECK (std::memcmp (ya.getReadPointer (ch), yb.getReadPointer (ch), sizeof (float) * 4096) == 0);
    }
}

//==============================================================================
TEST_CASE ("12. FREE TAIL off: the room stops at the centre (unchanged)", "[dsp][freetail]")
{
    const double sr = 48000.0;
    const int space = presetIndex ("Space");
    REQUIRE (space >= 0);
    auto proc = makeProc (2, sr, space, 0.9f, false, 256);
    const int total = (int) (3.0 * sr), stop = (int) sr;
    Buffer in (2, total);
    in.clear();
    const auto noise = ts::whiteNoise (2, stop, 0.4f, 4u);
    for (int ch = 0; ch < 2; ++ch)
        in.copyFrom (ch, 0, noise, ch, 0, stop);
    const auto out = processBlocks (*proc, in, { 256 }, [&] (int pos) { setParam (proc->getAmountParameter(), pos >= stop ? 0.5f : 0.9f); });
    // the frame's 20 ms ramp + 10 ms crossfade, a block: then the dry silence
    const int from = stop + (int) (0.05 * sr);
    CHECK (juce::exactlyEqual (peakIn (out, from, total), 0.0f));
}

TEST_CASE ("12b. FREE TAIL on: the room rings out at the centre, then the output is exact again", "[dsp][freetail]")
{
    for (double sr : { 44100.0, 96000.0 })
        for (const char* name : { "Space", "Dub Wash" })
        {
            const int preset = presetIndex (name);
            REQUIRE (preset >= 0);
            for (float knob : { 0.1f, 0.9f })
            {
                CAPTURE (sr, name, knob);
                auto proc = makeProc (2, sr, preset, knob, true, 256);
                const int total = (int) (14.0 * sr), stop = (int) sr;
                Buffer in (2, total);
                in.clear();
                const auto noise = ts::whiteNoise (2, stop, 0.4f, 4u);
                for (int ch = 0; ch < 2; ++ch)
                    in.copyFrom (ch, 0, noise, ch, 0, stop);
                const auto out = processBlocks (*proc, in, { 256 }, [&] (int pos) { setParam (proc->getAmountParameter(), pos >= stop ? 0.5f : knob); });
                const int at = stop + (int) (0.1 * sr), later = stop + (int) (0.6 * sr);
                // still ringing well after the knob is back at the centre, and decaying
                const float early = peakIn (out, at, at + (int) (0.1 * sr)), late = peakIn (out, later, later + (int) (0.1 * sr));
                CAPTURE (early, late);
                CHECK (early > 1.0e-3f);
                CHECK (late > 1.0e-5f);
                CHECK (late < early);
                CHECK (allFinite (out));
                CHECK (peakIn (out, 0, total) < 1.0f);
                // rung out: the reverb is cleared and the output is the dry silence, exactly
                CHECK (! proc->getFrenchFilterDsp().isTailRinging());
                CHECK (juce::exactlyEqual (peakIn (out, total - (int) (0.2 * sr), total), 0.0f));
            }
        }
}

TEST_CASE ("12c. FREE TAIL on: bit-exact at the centre, and about the same sound while the knob rests", "[dsp][freetail]")
{
    const double sr = 48000.0;
    for (int preset = 0; preset < numPresets; ++preset)
    {
        CAPTURE (preset);
        // centre: the latency-delayed input, exactly
        {
            auto proc = makeProc (2, sr, preset, 0.5f, true);
            const int L = proc->getLatencySamples();
            const auto in = ts::whiteNoise (2, (int) (0.3 * sr), 0.5f, 8u);
            const auto out = processBlocks (*proc, in, { 512 });
            for (int ch = 0; ch < 2; ++ch)
                CHECK (std::memcmp (out.getReadPointer (ch, L), in.getReadPointer (ch), sizeof (float) * (size_t) (in.getNumSamples() - L)) == 0);
        }
        // knob resting on a side: the reverb is linear, send or return gives the same level
        for (float knob : { 0.15f, 0.85f })
        {
            CAPTURE (knob);
            auto off = makeProc (2, sr, preset, knob, false);
            auto on = makeProc (2, sr, preset, knob, true);
            const auto in = ts::pinkNoise (2, (int) (2.0 * sr), -18.0f, 9u);
            const auto a = processBlocks (*off, in, { 512 });
            const auto b = processBlocks (*on, in, { 512 });
            const int from = (int) sr, to = in.getNumSamples();
            CHECK (std::abs (rmsDb (a, from, to) - rmsDb (b, from, to)) < 0.5);
        }
    }
}

TEST_CASE ("12d. FREE TAIL: bypass fades the tail out; switching while it rings does not click", "[dsp][freetail]")
{
    const double sr = 48000.0;
    const int space = presetIndex ("Space");
    auto proc = makeProc (2, sr, space, 0.9f, true, 256);
    const int total = (int) (3.0 * sr), stop = (int) sr, bypassAt = (int) (1.5 * sr), switchAt = (int) (1.2 * sr);
    Buffer in (2, total);
    in.clear();
    const auto noise = ts::whiteNoise (2, stop, 0.4f, 4u);
    for (int ch = 0; ch < 2; ++ch)
        in.copyFrom (ch, 0, noise, ch, 0, stop);
    const auto out = processBlocks (*proc, in, { 256 }, [&] (int pos)
                                    {
                                        setParam (proc->getAmountParameter(), pos >= stop ? 0.5f : 0.9f);
                                        setParam (proc->getFreeTailParameter(), pos >= switchAt ? 0.0f : 1.0f);
                                        setParam (proc->getBypassParameterObject(), pos >= bypassAt ? 1.0f : 0.0f);
                                    });
    // switched off at 1.2 s: the tail fades (10 ms), no step larger than the
    // tail's own sample-to-sample steps just before
    const auto* l = out.getReadPointer (0);
    auto maxStepIn = [l] (int from, int to)
    {
        float m = 0.0f;
        for (int i = from; i < to; ++i)
            m = juce::jmax (m, std::abs (l[i] - l[i - 1]));
        return m;
    };
    const float during = maxStepIn (switchAt, switchAt + (int) (0.05 * sr));
    const float before = maxStepIn (switchAt - (int) (0.05 * sr), switchAt);
    CAPTURE (during, before);
    CHECK (before > 1.0e-3f);
    CHECK (during <= 1.1f * before);
    CHECK (juce::exactlyEqual (peakIn (out, switchAt + (int) (0.05 * sr), total), 0.0f));

    // bypass while ringing (switch on all along): the dry silence after the fade
    auto proc2 = makeProc (2, sr, space, 0.9f, true, 256);
    const auto out2 = processBlocks (*proc2, in, { 256 }, [&] (int pos)
                                     {
                                         setParam (proc2->getAmountParameter(), pos >= stop ? 0.5f : 0.9f);
                                         setParam (proc2->getBypassParameterObject(), pos >= bypassAt ? 1.0f : 0.0f);
                                     });
    CHECK (peakIn (out2, stop + (int) (0.2 * sr), bypassAt) > 1.0e-3f);
    CHECK (juce::exactlyEqual (peakIn (out2, bypassAt + (int) (0.05 * sr), total), 0.0f));
}

TEST_CASE ("12e. FREE TAIL: block sizes give the same output", "[dsp][freetail][blocks]")
{
    const double sr = 44100.0;
    const int space = presetIndex ("Space");
    const int total = (int) (2.0 * sr), stop = 512 * 60; // (a block boundary in every partition)
    Buffer in (2, total);
    in.clear();
    const auto noise = ts::whiteNoise (2, stop, 0.4f, 4u);
    for (int ch = 0; ch < 2; ++ch)
        in.copyFrom (ch, 0, noise, ch, 0, stop);
    std::vector<Buffer> outs;
    for (const std::vector<int>& blocks : std::vector<std::vector<int>> { { 512 }, { 64 }, { 128, 256, 128 } })
    {
        auto proc = makeProc (2, sr, space, 0.85f, true, 512);
        outs.push_back (processBlocks (*proc, in, blocks, [&] (int pos) { setParam (proc->getAmountParameter(), pos >= stop ? 0.5f : 0.85f); }));
    }
    const int from = 0;
    for (size_t k = 1; k < outs.size(); ++k)
        for (int ch = 0; ch < 2; ++ch)
        {
            float diff = 0.0f;
            for (int i = from; i < total; ++i)
                diff = juce::jmax (diff, std::abs (outs[k].getSample (ch, i) - outs[0].getSample (ch, i)));
            CAPTURE (k, ch, diff);
            CHECK (diff < 1.0e-5f);
        }
}

//==============================================================================
TEST_CASE ("13. Cutoff readout in Hz", "[ui]")
{
    const auto pm = FrenchFilterProcessor::loadBuiltInPresets();
    const auto p0 = ff::FrenchFilterPreset::fromJson (pm[0].json);
    CHECK (ff::FrenchFilterEditor::cutoffText (p0, 0.0f).isEmpty());
    const auto t = ff::FrenchFilterDsp::computeTargets (p0, -1.0f);
    CHECK (ff::FrenchFilterEditor::cutoffText (p0, -1.0f) == "LP " + juce::String (juce::roundToInt (t.lowpassHz)) + " Hz");
    CHECK (ff::FrenchFilterEditor::cutoffText (p0, -0.01f).startsWith ("LP "));
    CHECK (ff::FrenchFilterEditor::cutoffText (p0, -0.01f).endsWith (" kHz"));
    CHECK (ff::FrenchFilterEditor::cutoffText (p0, 0.5f).startsWith ("HP "));
    const auto space = ff::FrenchFilterPreset::fromJson (pm[presetIndex ("Space")].json);
    CHECK (ff::FrenchFilterEditor::cutoffText (space, -1.0f) == "ROOM LP 650 Hz");
}
