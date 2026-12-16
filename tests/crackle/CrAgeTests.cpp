// Crackle AGE: the sound gets older (or cleaner) with the song. Off by
// default and bit-exact; GRAIN heard = the knob x the ramp, counted from PPQ 0
// (deterministic: scrub, loop); stopped or no position: the knob; the effects
// set by hand age too; no click when toggled while playing; saved.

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
constexpr double sr = 48000.0;
constexpr double bpm = 240.0; // 8 bars of 4/4 = 32 beats = 8 s

/** A host's transport: playing (or not), its PPQ given (or not). */
struct SongPlayHead final : public juce::AudioPlayHead
{
    double ppq = 0.0;
    bool playing = true, hasPpq = true;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (playing);
        if (hasPpq)
            info.setPpqPosition (ppq);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return info;
    }
};

std::unique_ptr<CrackleProcessor> makeProc (float grain = 0.6f)
{
    auto p = std::make_unique<CrackleProcessor>();
    p->getCrackleDsp().setSeed (crackle::Chain::legacySeed);
    setParam (p->getPresetParameter(), 0.0f);
    p->applyPreset (0);
    setParam (p->getAmountParameter(), grain);
    setLayout (*p, 2);
    p->setNonRealtime (true);
    p->prepareToPlay (sr, 512);
    return p;
}

Buffer music (double seconds)
{
    auto b = gk::testsignals::grooveLoop (sr, 112.0, (int) std::ceil (seconds * 112.0 / 240.0), true);
    b.setSize (2, (int) (seconds * sr), true, true, false);
    return b;
}

double beatsAt (int samplePos) { return samplePos / sr * bpm / 60.0; }

void setAge (CrackleProcessor& p, int index) { setParam (p.getAgeParameter(), (float) index); }

/** The energy (dB) of the change: the output minus the input, aligned on the latency, over [from, to) seconds. */
double changeDb (const Buffer& in, const Buffer& out, int latency, double from, double to)
{
    double e = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = (int) (from * sr); i < (int) (to * sr); ++i)
        {
            const double d = (double) out.getSample (ch, i) - (double) in.getSample (ch, i - latency);
            e += d * d;
        }
    return 10.0 * std::log10 (e + 1.0e-30);
}
} // namespace

//==============================================================================
TEST_CASE ("AGE: Off by default, appended after TYPE; playing changes nothing (bit-exact)", "[crackle][age]")
{
    auto a = makeProc(), b = makeProc();
    CHECK (a->getAgeParameter().getIndex() == 0);
    CHECK (a->getAgeParameter().choices.size() == 9);
    // the parameter list: AGE right after TYPE, before bypass (earlier ones keep their places)
    const auto& params = a->getParameters();
    int typeAt = -1, ageAt = -1, bypassAt = -1;
    for (int i = 0; i < params.size(); ++i)
        if (auto* wid = dynamic_cast<juce::AudioProcessorParameterWithID*> (params[i]))
        {
            if (wid->paramID == "type") typeAt = i;
            if (wid->paramID == "age") ageAt = i;
            if (wid->paramID == "bypass") bypassAt = i;
        }
    CHECK (ageAt == typeAt + 1);
    CHECK (bypassAt == ageAt + 1);

    // AGE Off, the host playing from the start of the song = no play head at all
    const auto in = music (3.0);
    SongPlayHead head;
    a->setPlayHead (&head);
    const auto outA = processBlocks (*a, in, { 512 }, [&] (int pos) { head.ppq = beatsAt (pos); });
    const auto outB = processBlocks (*b, in, { 512 });
    bool same = true;
    for (int ch = 0; ch < 2; ++ch)
        same = same && std::memcmp (outA.getReadPointer (ch), outB.getReadPointer (ch), sizeof (float) * (size_t) in.getNumSamples()) == 0;
    CHECK (same);
    CHECK_FALSE (a->isAging());
}

TEST_CASE ("AGE 8 bars: GRAIN rises from 0 to the knob over 8 bars from PPQ 0, then stays", "[crackle][age]")
{
    auto p = makeProc (0.6f);
    // every effect on AUTO (GRAIN does it all), no makeup: the change measured is the effects'
    for (int k = CrackleDsp::firstEffect; k < CrackleDsp::firstEffect + CrackleDsp::numEffects; ++k)
        setParam (p->getAutoParameter (k), 1.0f);
    p->setMakeupEnabled (false);
    setAge (*p, 1);
    SongPlayHead head;
    p->setPlayHead (&head);
    const auto in = music (10.0);
    const int L = p->getLatencySamples();
    float worst = 0.0f;
    int checked = 0;
    const auto out = processBlocks (*p, in, { 512 }, [&] (int pos)
    {
        // (the GRAIN heard at the end of the previous block, against the ramp there)
        if (pos > 0)
        {
            const float expected = 0.6f * (float) juce::jlimit (0.0, 1.0, beatsAt (pos) / 32.0);
            worst = juce::jmax (worst, std::abs (p->getFeatures().amount.load() - expected));
            ++checked;
        }
        head.ppq = beatsAt (pos);
    });
    INFO ("worst error of the GRAIN heard " << worst << " over " << checked << " blocks");
    CHECK (worst < 0.004f);
    CHECK (p->isAging());
    CHECK (p->getFeatures().amount.load() == Catch::Approx (0.6f).margin (1.0e-5)); // after the ramp: the knob

    // the transport starts at the top of the song: the first block is the input itself
    double first = 0.0;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = L; i < 512; ++i)
            first = juce::jmax (first, (double) std::abs (out.getSample (ch, i) - in.getSample (ch, i - L)));
    CHECK (first < 1.0e-6);
    // measured on the sound: the noises GRAIN adds (hiss, vinyl), alone (NOISE ONLY), grow bar after bar
    auto q = makeProc (0.6f);
    for (int k = CrackleDsp::firstEffect; k < CrackleDsp::firstEffect + CrackleDsp::numEffects; ++k)
        setParam (q->getAutoParameter (k), 1.0f);
    q->setMakeupEnabled (false);
    q->getCrackleDsp().setNoiseOnly (true);
    setAge (*q, 1);
    SongPlayHead qHead;
    q->setPlayHead (&qHead);
    const auto noises = processBlocks (*q, in, { 512 }, [&] (int pos) { qHead.ppq = beatsAt (pos); });
    Buffer silence (2, in.getNumSamples());
    silence.clear();
    // (from 0.5 s: under GRAIN 3 % the plug-in crossfades to the dry signal; hiss and vinyl plateau from GRAIN 0.35-0.6)
    const double early = changeDb (silence, noises, 0, 0.5, 1.0), middle = changeDb (silence, noises, 0, 2.5, 3.0), late = changeDb (silence, noises, 0, 9.0, 9.5);
    INFO ("noises added: GRAIN 0.05 " << early << " dB, 0.2 " << middle << " dB, after the ramp (0.6) " << late << " dB");
    CHECK (middle > early + 6.0);
    CHECK (late > middle + 3.0);
    CHECK (allFinite (out));
}

TEST_CASE ("AGE Clean 8 bars: from the knob down to clean, then the input itself", "[crackle][age]")
{
    auto p = makeProc (0.6f);
    setAge (*p, 5);
    SongPlayHead head;
    p->setPlayHead (&head);
    const auto in = music (10.0);
    float atStart = -1.0f, atHalf = -1.0f;
    const auto out = processBlocks (*p, in, { 512 }, [&] (int pos)
    {
        if (pos == 512)
            atStart = p->getFeatures().amount.load();
        if (pos == 512 * 188) // ~2 s, a quarter of the way
            atHalf = p->getFeatures().amount.load();
        head.ppq = beatsAt (pos);
    });
    CHECK (atStart == Catch::Approx (0.6f).margin (0.005));
    CHECK (atHalf == Catch::Approx (0.6f * (1.0f - (float) beatsAt (512 * 188) / 32.0f)).margin (0.005));
    CHECK (p->getFeatures().amount.load() == 0.0f);
    // clean again: the input, delayed
    const double rest = changeDb (in, out, p->getLatencySamples(), 9.0, 10.0);
    INFO ("change after the ramp " << rest << " dB");
    CHECK (rest < -200.0);
}

TEST_CASE ("AGE: the same GRAIN at the same place after a scrub or a loop", "[crackle][age]")
{
    const auto in = music (10.0);
    auto straight = makeProc(), scrubbed = makeProc();
    for (auto* p : { straight.get(), scrubbed.get() })
        setAge (*p, 1);
    SongPlayHead h1, h2;
    straight->setPlayHead (&h1);
    scrubbed->setPlayHead (&h2);
    // straight: 0 -> beat 20 (5 s)
    const int n = (int) (5.0 * sr);
    Buffer a (2, n);
    for (int ch = 0; ch < 2; ++ch)
        a.copyFrom (ch, 0, in, ch, 0, n);
    processBlocks (*straight, a, { 512 }, [&] (int pos) { h1.ppq = beatsAt (pos); });
    // scrubbed: plays 0 -> beat 28, jumps back to beat 12, plays to beat 20
    const int jumpAt = (int) (7.0 * sr), back = (int) (3.0 * sr);
    Buffer b (2, jumpAt + (n - back));
    for (int ch = 0; ch < 2; ++ch)
        b.copyFrom (ch, 0, in, ch, 0, b.getNumSamples());
    processBlocks (*scrubbed, b, { 512 }, [&] (int pos) { h2.ppq = beatsAt (pos < jumpAt ? pos : back + (pos - jumpAt)); });
    INFO ("straight " << straight->getFeatures().amount.load() << ", scrubbed " << scrubbed->getFeatures().amount.load());
    CHECK (scrubbed->getFeatures().amount.load() == Catch::Approx (straight->getFeatures().amount.load()).margin (1.0e-4));

    // a host loop over bars 1-4: each pass the same GRAIN at the same beat
    auto looped = makeProc();
    setAge (*looped, 1);
    SongPlayHead h3;
    looped->setPlayHead (&h3);
    std::vector<float> pass[3];
    const int loopLen = (int) (4.0 * sr); // 16 beats
    processBlocks (*looped, music (12.0), { 512 }, [&] (int pos)
    {
        if (pos > 0 && (pos % loopLen) > 12288) // (once the 20 ms ramp after the jump has settled)
            pass[(size_t) juce::jmin (2, (pos - 1) / loopLen)].push_back (looped->getFeatures().amount.load());
        h3.ppq = beatsAt (pos % loopLen);
    });
    REQUIRE (pass[1].size() > 100);
    float worst = 0.0f;
    for (size_t i = 0; i < juce::jmin (pass[0].size(), pass[1].size()); ++i)
        worst = juce::jmax (worst, std::abs (pass[0][i] - pass[1][i]));
    INFO ("loop passes differ by " << worst);
    CHECK (worst < 1.0e-4f);
}

TEST_CASE ("AGE: stopped, or no song position: GRAIN is the knob", "[crackle][age]")
{
    for (int mode : { 0, 1 })
    {
        auto p = makeProc (0.6f);
        setAge (*p, 2);
        SongPlayHead head;
        head.ppq = 4.0; // early in the song: aging would give 0.6 x 4/64
        head.playing = mode == 1;
        head.hasPpq = mode == 0;
        p->setPlayHead (&head);
        processBlocks (*p, music (0.5), { 512 });
        INFO ((mode == 0 ? "stopped" : "playing without a position"));
        CHECK (p->getFeatures().amount.load() == Catch::Approx (0.6f).margin (1.0e-5));
        CHECK_FALSE (p->isAging());
    }
}

TEST_CASE ("AGE: the effects set by hand age too, the AUTO ones follow the GRAIN heard", "[crackle][age]")
{
    auto p = makeProc (0.9f);
    setParam (p->getAutoParameter (CrackleDsp::wowKnob), 1.0f);
    setParam (p->getAutoParameter (CrackleDsp::flutterKnob), 1.0f);
    setParam (p->getAutoParameter (CrackleDsp::crushKnob), 0.0f);
    setParam (p->getKnobParameter (CrackleDsp::crushKnob), 0.8f);
    setAge (*p, 1);
    SongPlayHead head;
    p->setPlayHead (&head);
    const int half = (int) (4.0 * sr); // beat 16 of 32
    float crushHalf = -1.0f, wowHalf = -1.0f;
    processBlocks (*p, music (4.5), { 512 }, [&] (int pos)
    {
        if (pos >= half && crushHalf < 0.0f)
        {
            crushHalf = p->getCrackleDsp().getTelemetry().crush.load();
            wowHalf = p->getCrackleDsp().getTelemetry().wow.load();
        }
        head.ppq = beatsAt (pos);
    });
    CHECK (crushHalf == Catch::Approx (0.4f).margin (0.01));                                         // by hand: 0.8 x the ramp
    const float g = 0.9f * 0.5f;
    CHECK (wowHalf == Catch::Approx (juce::jmax (crackle::grain::wow (g), crackle::grain::flutter (g))).margin (0.01)); // AUTO: its curve at the GRAIN heard
}

TEST_CASE ("AGE: switched on and off while the music plays: no click, no NaN", "[crackle][age]")
{
    const auto in = music (3.0);
    auto run = [&] (bool toggle)
    {
        auto p = makeProc (0.7f);
        setParam (p->getKnobParameter (CrackleDsp::noiseKnob), 0.0f); // (the noises are crackles by design)
        for (int k : { (int) CrackleDsp::dropoutKnob, (int) CrackleDsp::crushKnob })
        {
            setParam (p->getAutoParameter (k), 0.0f);
            setParam (p->getKnobParameter (k), 0.0f);
        }
        auto head = std::make_shared<SongPlayHead>();
        p->setPlayHead (head.get());
        auto out = processBlocks (*p, in, { 128 }, [&] (int pos)
        {
            head->ppq = 12.0 + beatsAt (pos); // mid-ramp: AGE moves GRAIN by ~0.4
            const bool on = toggle && ((pos / (int) (0.4 * sr)) % 2) == 1;
            setAge (*p, on ? 1 : 0);
        });
        p->setPlayHead (nullptr);
        return out;
    };
    const auto still = run (false), toggled = run (true);
    CHECK (allFinite (toggled));
    const double a = zipperBurstDb (still.getReadPointer (0), (int) (0.3 * sr), still.getNumSamples(), sr);
    const double b = zipperBurstDb (toggled.getReadPointer (0), (int) (0.3 * sr), toggled.getNumSamples(), sr);
    INFO ("HF bursts: toggled " << b << " dB, held " << a << " dB");
    CHECK (b < std::max (a + 6.0, -100.0));
}

TEST_CASE ("AGE: saved and restored; a 0.2.0 session (no AGE) comes back Off", "[crackle][age]")
{
    auto p = makeProc();
    setAge (*p, 7); // Clean 32 bars
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = makeProc();
    q->setStateInformation (state.getData(), (int) state.getSize());
    CHECK (q->getAgeParameter().getIndex() == 7);
    CHECK (q->getAgeParameter().getCurrentChoiceName() == "Clean 32 bars");

    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    REQUIRE (xml->hasAttribute ("age"));
    xml->removeAttribute ("age");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);
    auto r = std::make_unique<CrackleProcessor>();
    r->setStateInformation (old.getData(), (int) old.getSize());
    CHECK (r->getAgeParameter().getIndex() == 0);
}

TEST_CASE ("AGE: its button names the choice; the knob shows the GRAIN heard while aging", "[crackle][age][ui]")
{
    auto p = makeProc (0.6f);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    auto* editor = dynamic_cast<crackle::CrackleEditor*> (ed.get());
    REQUIRE (editor != nullptr);
    CHECK (editor->getAgeLabel() == "AGE OFF");
    editor->refreshAgedMark();
    CHECK (editor->getShownAgedGrain() < 0.0f);
    setAge (*p, 3);
    CHECK (editor->getAgeLabel() == "AGE 32");
    setAge (*p, 8);
    CHECK (editor->getAgeLabel() == "CLEAN 64");
    setAge (*p, 1);
    SongPlayHead head;
    p->setPlayHead (&head);
    processBlocks (*p, music (2.0), { 512 }, [&] (int pos) { head.ppq = beatsAt (pos); });
    editor->refreshAgedMark();
    CHECK (editor->getShownAgedGrain() == Catch::Approx (0.6f * 8.0f / 32.0f).margin (0.01));
    p->setPlayHead (nullptr);
}
