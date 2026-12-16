// Crackle: VOL as the frame's output gain, each instance its own dust, no
// stray crackle after VINYL, CRUSH at any sample rate, AUTO hit areas,
// re-picking a preset, NOISE ONLY, NEW DUST.

#include "CrackleEditor.h"
#include "GkTestUtils.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstring>

using namespace gktest;
using crackle::CrackleDsp;
using crackle::CrackleProcessor;

namespace
{
std::unique_ptr<CrackleProcessor> makeProc (double sr, int preset = 0, std::uint32_t seed = crackle::Chain::legacySeed)
{
    auto p = std::make_unique<CrackleProcessor>();
    p->getCrackleDsp().setSeed (seed);
    setParam (p->getPresetParameter(), (float) preset);
    p->applyPreset (preset);
    setLayout (*p, 2);
    p->setNonRealtime (true);
    p->prepareToPlay (sr, 512);
    return p;
}

Buffer music (double sr, double seconds)
{
    auto b = gk::testsignals::grooveLoop (sr, 112.0, (int) std::ceil (seconds * 112.0 / 240.0), true);
    b.setSize (2, (int) (seconds * sr), true, true, false);
    return b;
}

/** Every effect on its own knob at 0 (AUTO off), then `knob` at `value`. */
void onlyEffect (CrackleProcessor& p, int knob, float value)
{
    for (int k = CrackleDsp::firstEffect; k < CrackleDsp::firstEffect + CrackleDsp::numEffects; ++k)
    {
        setParam (p.getKnobParameter (k), 0.0f);
        setParam (p.getAutoParameter (k), 0.0f);
    }
    setParam (p.getKnobParameter (knob), value);
}

double energy (const Buffer& b, int from, int to)
{
    double e = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = from; i < to; ++i)
            e += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return e;
}

void collect (juce::Component& c, std::vector<juce::Component*>& out)
{
    for (auto* child : c.getChildren())
    {
        out.push_back (child);
        collect (*child, out);
    }
}
} // namespace

//==============================================================================
TEST_CASE ("VOL: acts at GRAIN 0 too; 0 dB exact; old sessions sound the same at GRAIN > 0", "[crackle][vol]")
{
    const double sr = 48000.0;
    const auto in = music (sr, 1.5);
    // GRAIN 0: the input, delayed, times VOL (it did nothing there before)
    {
        auto p = makeProc (sr);
        setParam (p->getAmountParameter(), 0.0f);
        setParam (p->getKnobParameter (CrackleDsp::levelKnob), -6.0f);
        p->snapToTargets();
        const auto out = processBlocks (*p, in, { 512 });
        const int L = p->getLatencySamples();
        const float g = juce::Decibels::decibelsToGain (-6.0f);
        double worst = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = L + 2048; i < in.getNumSamples(); ++i)
                worst = juce::jmax (worst, (double) std::abs (out.getSample (ch, i) - g * in.getSample (ch, i - L)));
        CHECK (worst < 1.0e-6);
    }
    // 0 dB at GRAIN 0: bit-exact
    {
        auto p = makeProc (sr);
        setParam (p->getAmountParameter(), 0.0f);
        p->snapToTargets();
        const auto out = processBlocks (*p, in, { 512 });
        const int L = p->getLatencySamples();
        for (int ch = 0; ch < 2; ++ch)
            CHECK (std::memcmp (out.getReadPointer (ch, L), in.getReadPointer (ch), sizeof (float) * (size_t) (in.getNumSamples() - L)) == 0);
    }
    // GRAIN 0.5: VOL -12 dB is the 0 dB output times the gain (as when VOL was in the effect)
    {
        auto a = makeProc (sr, 1), b = makeProc (sr, 1);
        for (auto* p : { a.get(), b.get() })
            setParam (p->getAmountParameter(), 0.5f);
        setParam (b->getKnobParameter (CrackleDsp::levelKnob), -12.0f);
        a->snapToTargets();
        b->snapToTargets();
        const auto quiet = [&]
        {
            auto x = in;
            x.applyGain (0.25f); // (under the safety clipper's knee in both)
            return x;
        }();
        const auto oa = processBlocks (*a, quiet, { 512 });
        const auto ob = processBlocks (*b, quiet, { 512 });
        const float g = juce::Decibels::decibelsToGain (-12.0f);
        double worst = 0.0, peak = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 4096; i < in.getNumSamples(); ++i)
            {
                worst = juce::jmax (worst, (double) std::abs (ob.getSample (ch, i) - g * oa.getSample (ch, i)));
                peak = juce::jmax (peak, (double) std::abs (oa.getSample (ch, i)));
            }
        CAPTURE (worst, peak);
        CHECK (worst < 1.0e-5 * peak + 1.0e-7);
    }
}

TEST_CASE ("Dust: each instance its own seed, in the state; old sessions keep the old one", "[crackle][seed]")
{
    CrackleProcessor a, b;
    CHECK (a.getCrackleDsp().getSeed() != b.getCrackleDsp().getSeed());
    juce::MemoryBlock state;
    a.getStateInformation (state);
    CrackleProcessor c;
    c.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (c.getCrackleDsp().getSeed() == a.getCrackleDsp().getSeed());

    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    xml->removeAttribute ("dustSeed");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);
    CrackleProcessor d;
    d.setStateInformation (old.getData(), (int) old.getSize());
    CHECK (d.getCrackleDsp().getSeed() == crackle::Chain::legacySeed);

    // NEW DUST: another seed
    const auto before = c.getCrackleDsp().getSeed();
    c.newDust();
    CHECK (c.getCrackleDsp().getSeed() != before);
}

TEST_CASE ("Dust: different between instances, the same for an instance's bounces, not restarted by a reset", "[crackle][seed]")
{
    const double sr = 48000.0;
    const auto in = music (sr, 2.0);
    auto render = [&] (CrackleProcessor& p)
    {
        setParam (p.getAmountParameter(), 0.6f);
        p.snapToTargets();
        return processBlocks (p, in, { 512 });
    };
    auto a = makeProc (sr, 1, 111u), b = makeProc (sr, 1, 222u);
    const auto oa = render (*a), ob = render (*b);
    // a second bounce of `a` (prepared again, as hosts do for an export)
    a->prepareToPlay (sr, 512);
    const auto oa2 = render (*a);
    for (int ch = 0; ch < 2; ++ch)
        CHECK (std::memcmp (oa.getReadPointer (ch), oa2.getReadPointer (ch), sizeof (float) * (size_t) in.getNumSamples()) == 0);
    double diff = 0.0;
    for (int i = 0; i < in.getNumSamples(); ++i)
        diff += std::abs (oa.getSample (0, i) - ob.getSample (0, i));
    CHECK (diff > 1.0);

    // GRAIN back to 0 and up again (the frame resets the engine): the dust goes
    // on where it was. A plays a second first, B starts at 0; both come in at 2 s
    // (NOISE ONLY on silence: only the added noises). Reseeded by the reset,
    // their crackles would be the same from there.
    const int n = (int) sr;
    Buffer silence (2, 3 * n);
    silence.clear();
    std::vector<Buffer> outs;
    for (bool playsFirst : { true, false })
    {
        auto p = makeProc (sr, 1, 4242u);
        p->getCrackleDsp().setNoiseOnly (true);
        setParam (p->getAmountParameter(), playsFirst ? 0.6f : 0.0f);
        p->snapToTargets();
        outs.push_back (processBlocks (*p, silence, { 512 }, [&] (int pos)
                                       { setParam (p->getAmountParameter(), pos >= 2 * n || (playsFirst && pos < n) ? 0.6f : 0.0f); }));
    }
    const int seg = (int) (0.5 * sr), from = 2 * n + 4096;
    double same = 0.0, total = 0.0;
    for (int i = from; i < from + seg; ++i)
    {
        same += std::abs (outs[0].getSample (0, i) - outs[1].getSample (0, i));
        total += std::abs (outs[0].getSample (0, i));
    }
    CAPTURE (same, total);
    CHECK (total > 0.0);
    CHECK (same > 0.1 * total);
}

TEST_CASE ("VINYL off: no new crackle once it is down (it took ~1.7 s to reach 0)", "[crackle][vinyl]")
{
    const double sr = 48000.0;
    int stray = 0;
    for (std::uint32_t seed = 1; seed <= 20; ++seed)
    {
        auto p = makeProc (sr, 0, seed * 7919u);
        setParam (p->getAmountParameter(), 0.5f);
        onlyEffect (*p, CrackleDsp::vinylKnob, 1.0f);
        p->snapToTargets();
        const int n = (int) sr;
        Buffer silence (2, 3 * n);
        silence.clear();
        int countAtOff = -1;
        processBlocks (*p, silence, { 512 }, [&] (int pos)
                       {
                           if (pos >= n)
                               setParam (p->getKnobParameter (CrackleDsp::vinylKnob), 0.0f);
                           // 200 ms after: VINYL is under -40 dB (20 ms smoothing)
                           if (countAtOff < 0 && pos >= n + (int) (0.2 * sr))
                               countAtOff = p->getCrackleDsp().getTelemetry().crackles.load();
                       });
        stray += p->getCrackleDsp().getTelemetry().crackles.load() - countAtOff;
    }
    CHECK (stray == 0);
}

TEST_CASE ("CRUSH: the same rate reduction at 48 and 96 kHz", "[crackle][crush]")
{
    // CRUSH at 1 holds each sample 12 samples at 48 kHz: 24 at 96 kHz
    for (double sr : { 48000.0, 96000.0 })
    {
        auto p = makeProc (sr);
        setParam (p->getAmountParameter(), 0.5f);
        onlyEffect (*p, CrackleDsp::crushKnob, 1.0f);
        setParam (p->getKnobParameter (CrackleDsp::mixKnob), 1.0f);
        p->snapToTargets();
        const auto in = gk::testsignals::sine (2, (int) (0.5 * sr), sr, 220.0, 0.3f);
        const auto out = processBlocks (*p, in, { 512 });
        // the most common run length of equal consecutive samples
        std::map<int, int> runs;
        int run = 1;
        for (int i = (int) (0.2 * sr); i < out.getNumSamples(); ++i)
        {
            if (juce::exactlyEqual (out.getSample (0, i), out.getSample (0, i - 1)))
                ++run;
            else
            {
                ++runs[run];
                run = 1;
            }
        }
        int best = 0, bestCount = 0;
        for (auto [len, count] : runs)
            if (count > bestCount)
            {
                best = len;
                bestCount = count;
            }
        CAPTURE (sr, best);
        CHECK (best == juce::roundToInt (12.0 * sr / 48000.0));
    }
}

TEST_CASE ("Presets: picking the current one again gives its settings back; a restored state is kept", "[crackle][preset]")
{
    auto p = makeProc (48000.0, 1);
    const float wow = p->getKnobParameter (CrackleDsp::wowKnob).getValue();
    const float grain = p->getAmountParameter().getValue();
    setParam (p->getKnobParameter (CrackleDsp::wowKnob), 0.05f);
    setParam (p->getAmountParameter(), 0.9f);
    setParam (p->getAutoParameter (CrackleDsp::crushKnob), 0.0f);
    p->choosePreset (1); // the menu: the same preset
    CHECK (p->getKnobParameter (CrackleDsp::wowKnob).getValue() == Catch::Approx (wow));
    CHECK (p->getAmountParameter().getValue() == Catch::Approx (grain));
    CHECK (p->getAutoParameter (CrackleDsp::crushKnob).get());
    // another one still goes through the parameter
    p->choosePreset (3);
    CHECK (p->getPresetParameter().getIndex() == 3);

    // a state with tweaks on top of preset 3 comes back tweaked
    setParam (p->getKnobParameter (CrackleDsp::radioKnob), 0.66f);
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = makeProc (48000.0, 0);
    q->setStateInformation (state.getData(), (int) state.getSize());
    CHECK (q->getPresetParameter().getIndex() == 3);
    CHECK (q->getKnobParameter (CrackleDsp::radioKnob).getValue() == Catch::Approx (0.66f).margin (0.002));
}

TEST_CASE ("NOISE ONLY: the added noises alone, not saved; off again with the window", "[crackle][solo]")
{
    const double sr = 48000.0;
    const auto in = music (sr, 1.5);
    auto normal = makeProc (sr, 1, 5u), solo = makeProc (sr, 1, 5u);
    for (auto* p : { normal.get(), solo.get() })
    {
        setParam (p->getAmountParameter(), 0.5f);
        p->snapToTargets();
    }
    solo->getCrackleDsp().setNoiseOnly (true);
    const auto on = processBlocks (*normal, in, { 512 });
    const auto so = processBlocks (*solo, in, { 512 });
    const int from = (int) (0.5 * sr), to = in.getNumSamples();
    const double eNormal = energy (on, from, to), eSolo = energy (so, from, to);
    CAPTURE (eNormal, eSolo);
    CHECK (eSolo > 0.0);
    CHECK (eSolo < 0.01 * eNormal); // the music is gone, the noise stays (-20 dB and more under the music)

    // not a parameter, not in the state
    juce::MemoryBlock state;
    solo->getStateInformation (state);
    CrackleProcessor fresh;
    fresh.setStateInformation (state.getData(), (int) state.getSize());
    CHECK_FALSE (fresh.getCrackleDsp().isNoiseOnly());

    // the editor's button, and closing the window turns it off
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (fresh.createEditor());
        auto& editor = dynamic_cast<crackle::CrackleEditor&> (*ed);
        editor.clickNoiseOnly();
        CHECK (fresh.getCrackleDsp().isNoiseOnly());
        CHECK (editor.isNoiseOnlyShown());
        const auto seed = fresh.getCrackleDsp().getSeed();
        editor.clickNewDust();
        CHECK (fresh.getCrackleDsp().getSeed() != seed);
    }
    CHECK_FALSE (fresh.getCrackleDsp().isNoiseOnly());
}

TEST_CASE ("AUTO lights: hit areas at least 18 px tall", "[crackle][ui]")
{
    CrackleProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto& editor = dynamic_cast<crackle::CrackleEditor&> (*ed);
    editor.setPanelOpen (true);
    std::vector<juce::Component*> all;
    collect (editor, all);
    int lights = 0;
    for (auto* c : all)
        if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (c); t != nullptr && t->getTooltip().startsWith ("AUTO:"))
        {
            ++lights;
            CHECK (c->getHeight() >= 18);
            CHECK (c->getWidth() >= 24);
        }
    CHECK (lights == CrackleDsp::numEffects);
}

TEST_CASE ("RADIO AUTO: off, the RADIO knob is heard; the presets leave RADIO on AUTO", "[crackle][radio]")
{
    // Up to 0.2.0 the engine read 8 AUTO switches: RADIO followed GRAIN whatever
    // its knob said.
    const double sr = 48000.0;
    const auto in = music (sr, 2.0);
    auto render = [&] (float radio)
    {
        auto p = makeProc (sr, 0);
        setParam (p->getAmountParameter(), 0.5f);
        onlyEffect (*p, CrackleDsp::radioKnob, radio);
        return processBlocks (*p, in, { 512 });
    };
    const auto off = render (0.0f), on = render (1.0f);
    double diff = 0.0;
    const int from = (int) (0.5 * sr), to = in.getNumSamples();
    for (int ch = 0; ch < 2; ++ch)
        for (int i = from; i < to; ++i)
        {
            const double d = (double) on.getSample (ch, i) - off.getSample (ch, i);
            diff += d * d;
        }
    INFO ("RADIO 1 vs 0, AUTO off: " << 10.0 * std::log10 (diff / energy (off, from, to) + 1e-30) << " dB of change");
    CHECK (diff > 0.1 * energy (off, from, to));

    // the presets keep the sound they had: RADIO follows GRAIN
    auto probe = makeProc (sr, 0);
    for (int i = 0; i < (int) probe->getPresets().size(); ++i)
    {
        auto p = makeProc (sr, i);
        INFO (p->getPresets()[i].name);
        CHECK (p->getAutoParameter (CrackleDsp::radioKnob).get());
    }
}
