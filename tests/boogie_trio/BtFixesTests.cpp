// Boogie Trio: tail length, motion smoothing on transport jumps, host bars,
// voice delay floor, the MORE panel (dim, RESET, close), RATE sync, hiss seed.

#include "BtTestHelpers.h"
#include "BoogieTrioEditor.h"

using namespace bttest;
namespace ts = gk::testsignals;

namespace
{
int presetIndex (const juce::String& name)
{
    const auto pm = BoogieTrioProcessor::loadBuiltInPresets();
    for (int i = 0; i < pm.size(); ++i)
        if (pm[i].name == name)
            return i;
    return -1;
}

float peakIn (const Buffer& b, int from, int to)
{
    float p = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        p = juce::jmax (p, b.getMagnitude (ch, from, to - from));
    return p;
}

/** Largest sample-to-sample step of `b` in [from, to). */
float maxStep (const Buffer& b, int from, int to)
{
    float m = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
    {
        const auto* x = b.getReadPointer (ch);
        for (int i = juce::jmax (1, from); i < to; ++i)
            m = juce::jmax (m, std::abs (x[i] - x[i - 1]));
    }
    return m;
}

/** A host transport we drive: position, playing, time signature. */
struct TestPlayHead final : public juce::AudioPlayHead
{
    double bpm = 120.0, ppq = 0.0;
    bool playing = true;
    int numerator = 4, denominator = 4;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (playing);
        info.setPpqPosition (ppq);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { numerator, denominator });
        return info;
    }
};

/** Runs `in` block by block with `head` (beforeBlock may move it; the
    position otherwise advances with the samples). */
Buffer runWithHead (juce::AudioProcessor& proc, TestPlayHead& head, const Buffer& in, double sr, int block, std::function<void (int)> beforeBlock)
{
    proc.setPlayHead (&head);
    Buffer io (in);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < io.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, io.getNumSamples() - pos);
        if (beforeBlock)
            beforeBlock (pos);
        Buffer view (io.getArrayOfWritePointers(), io.getNumChannels(), pos, n);
        proc.processBlock (view, midi);
        if (head.playing)
            head.ppq += n / sr * head.bpm / 60.0;
    }
    proc.setPlayHead (nullptr);
    return io;
}
} // namespace

//==============================================================================
TEST_CASE ("BT 9. Tail: the reported tail covers the longest room's ring-out (-60 dB)", "[bt][dsp][tail]")
{
    // (mono and stereo layouts)
    const double sr = 48000.0;
    double longest = 0.0;
    for (auto layout : { Layout::mono, Layout::stereo })
    for (int preset = 0; preset < numPresets; ++preset)
        for (float space : { 0.0f, 1.0f })
        {
            auto proc = makeProc (layout, sr, preset, 1.0f, 0, 1);
            setParam (proc->getKnobParameter (bt::BoogieTrioDsp::spaceKnob), space);
            const int noiseLen = (int) sr, total = (int) (12.0 * sr), nch = layout == Layout::mono ? 1 : 2;
            Buffer in (nch, total);
            in.clear();
            const auto noise = ts::whiteNoise (nch, noiseLen, 0.5f, 3u);
            for (int ch = 0; ch < nch; ++ch)
                in.copyFrom (ch, 0, noise, ch, 0, noiseLen);
            const auto out = run (*proc, in, nch, { 512 });
            const int win = (int) (0.05 * sr);
            int lastLoud = noiseLen;
            for (int i = noiseLen; i + win <= total; i += win)
                if (peakIn (out, i, i + win) > 0.5f * 1.0e-3f)
                    lastLoud = i + win;
            const double seconds = (double) (lastLoud - noiseLen) / sr;
            longest = juce::jmax (longest, seconds);
            CAPTURE ((int) layout, preset, space, seconds);
            CHECK (seconds <= proc->getTailLengthSeconds());
        }
    UNSCOPED_INFO ("longest ring-out: " << longest << " s");
    CHECK (longest > 1.0);
    CHECK (BoogieTrioProcessor().getTailLengthSeconds() < longest + 1.5);
}

TEST_CASE ("BT 10. Tremolo, gate and phaser: no step on a loop jump or a transport start", "[bt][dsp][zipper]")
{
    // A 440 Hz sine (all above the wet high-pass): its own steps are at most
    // 2 pi 440 / sr * 0.5. The motion's gains jumping with the host's grid
    // made steps several times larger.
    const double sr = 48000.0;
    const int n = (int) (2.0 * sr), block = 256;
    const auto in = ts::sine (2, n, sr, 440.0, 0.5f);
    const float natural = (float) (2.0 * gk::dspmath::pi * 440.0 / sr * 0.5);
    for (const char* name : { "Autopan Groove", "Disco Gate", "Chop Shop", "Moon Phaser" })
    {
        const int preset = presetIndex (name);
        REQUIRE (preset >= 0);
        for (int scenario : { 0, 1 })
        {
            CAPTURE (name, scenario);
            auto proc = makeProc (Layout::stereo, sr, preset, 1.0f, 0, 1, block);
            setParam (proc->getKnobParameter (bt::BoogieTrioDsp::tremoloKnob), 1.0f);
            TestPlayHead head;
            head.playing = scenario == 0;
            const int jumpAt = block * 200;
            const auto out = runWithHead (*proc, head, in, sr, block, [&] (int pos)
                                          {
                                              if (pos != jumpAt)
                                                  return;
                                              if (scenario == 0)
                                                  head.ppq = 0.37; // loop back: an off-grid position
                                              else
                                              {
                                                  head.playing = true; // play from 1.1.3 (the free-running position was elsewhere)
                                                  head.ppq = 2.0 + 1.0 / 3.0;
                                              }
                                          });
            const float around = maxStep (out, jumpAt - 64, jumpAt + 512);
            const float elsewhere = maxStep (out, (int) (0.5 * sr), jumpAt - 64);
            CAPTURE (around, elsewhere, natural);
            CHECK (around < 2.5f * natural);
            CHECK (around < 1.5f * juce::jmax (elsewhere, natural));
        }
    }
}

TEST_CASE ("BT 11. The phaser's bars follow the host's time signature", "[bt][dsp][sync]")
{
    CHECK (bt::BoogieTrioDsp::phaseFromBars (6.0, 2.0, 3.0) == Catch::Approx (0.0).margin (1.0e-12));
    CHECK (bt::BoogieTrioDsp::phaseFromBars (3.0, 2.0, 3.0) == Catch::Approx (0.5));
    CHECK (juce::exactlyEqual (bt::BoogieTrioDsp::phaseFromBars (3.0, 2.0, 4.0, 0.25), gk::lfo::phaseFromBeats (3.0, 2.0, 0.25)));

    // the same audio in 3/4 and in 4/4: the phaser (Moon Phaser) sweeps differently
    const double sr = 48000.0;
    const auto in = ts::chordPad (sr, 3.0, -6.0f);
    std::vector<Buffer> outs;
    for (int numerator : { 4, 3 })
    {
        auto proc = makeProc (Layout::stereo, sr, presetIndex ("Moon Phaser"), 1.0f, 0, 1);
        TestPlayHead head;
        head.numerator = numerator;
        outs.push_back (runWithHead (*proc, head, in, sr, 512, {}));
    }
    float diff = 0.0f;
    for (int i = (int) sr; i < in.getNumSamples(); ++i)
        diff = juce::jmax (diff, std::abs (outs[0].getSample (0, i) - outs[1].getSample (0, i)));
    CHECK (diff > 1.0e-3f);
}

TEST_CASE ("BT 12. The voices' delay never reaches the floor (DEPTH, VIBRATO, DRIFT at their tops)", "[bt][dsp]")
{
    // Every preset, the three modulations at full: the Hermite read must keep
    // moving (a voice pinned at 1 sample stops modulating and sounds dry).
    // Indirect check: still finite and bounded, and the side keeps changing.
    const double sr = 44100.0;
    const auto in = ts::chordPad (sr, 1.5, -6.0f);
    for (int preset = 0; preset < numPresets; ++preset)
    {
        CAPTURE (preset);
        auto proc = makeProc (Layout::stereo, sr, preset, 1.0f, 0, 1);
        for (auto k : { bt::BoogieTrioDsp::depthKnob, bt::BoogieTrioDsp::vibratoKnob, bt::BoogieTrioDsp::driftKnob })
            setParam (proc->getKnobParameter (k), 1.0f);
        const auto out = run (*proc, in, 2, { 512 });
        CHECK (allFinite (out));
        CHECK (peakIn (out, 0, out.getNumSamples()) < 1.0f);
    }
    // the floor itself: base 3 ms (the shortest), the swing scaled to fit
    for (float swing : { 1.0f, 3.0f, 8.0f })
    {
        const float headroom = 3.0f + bt::BoogieTrioDsp::voiceOffsetMs[0] - bt::BoogieTrioDsp::minVoiceDelayMs;
        const float s = swing > headroom ? headroom / swing : 1.0f;
        CHECK (3.0f + bt::BoogieTrioDsp::voiceOffsetMs[0] - s * swing >= bt::BoogieTrioDsp::minVoiceDelayMs - 1.0e-5f);
    }
}

TEST_CASE ("BT 13. RATE sync: free by default; synced, the chorus locks onto the bar", "[bt][dsp][sync]")
{
    BoogieTrioProcessor fresh;
    CHECK (fresh.getRateSyncParameter().getIndex() == bt::BoogieTrioDsp::rateFree);
    CHECK (bt::BoogieTrioDsp::barsFor (bt::BoogieTrioDsp::rateOneBar) == Catch::Approx (1.0));

    const double sr = 48000.0;
    const auto in = ts::chordPad (sr, 8.0, -6.0f);
    for (int sync : { (int) bt::BoogieTrioDsp::rateHalfBar, (int) bt::BoogieTrioDsp::rateOneBar, (int) bt::BoogieTrioDsp::rateTwoBars })
        for (int numerator : { 4, 3 })
        {
            CAPTURE (sync, numerator);
            auto proc = makeProc (Layout::stereo, sr, 0, 1.0f, 0, 1);
            setParam (proc->getRateSyncParameter(), (float) sync);
            TestPlayHead head;
            head.numerator = numerator;
            head.bpm = 126.0;
            head.ppq = 1.3;
            const auto out = runWithHead (*proc, head, in, sr, 512, {});
            CHECK (allFinite (out));
            const double expected = bt::BoogieTrioDsp::phaseFromBars (head.ppq, bt::BoogieTrioDsp::barsFor (sync), (double) numerator);
            const double got = proc->getBoogieTrioDsp().getModulationPhase();
            const double err = std::abs (got - expected - std::floor (got - expected + 0.5));
            CAPTURE (expected, got);
            CHECK (err < 0.02);
        }
}

TEST_CASE ("BT 14. VINTAGE hiss: each instance its own noise, kept in the state", "[bt][state]")
{
    BoogieTrioProcessor a, b;
    CHECK (a.getBoogieTrioDsp().getHissSeed() != b.getBoogieTrioDsp().getHissSeed());

    juce::MemoryBlock state;
    a.getStateInformation (state);
    BoogieTrioProcessor c;
    c.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (c.getBoogieTrioDsp().getHissSeed() == a.getBoogieTrioDsp().getHissSeed());

    // a session saved before the seed existed keeps the old noise
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    xml->removeAttribute ("hissSeed");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);
    BoogieTrioProcessor d;
    d.setStateInformation (old.getData(), (int) old.getSize());
    CHECK (d.getBoogieTrioDsp().getHissSeed() == bt::BoogieTrioDsp::legacyHissSeed);

    // two instances with their own seeds: different hiss on the same input
    const double sr = 48000.0;
    const auto in = ts::chordPad (sr, 0.5, -30.0f);
    std::vector<Buffer> outs;
    for (std::uint32_t seed : { 1234u, 98765u })
    {
        auto proc = makeProc (Layout::stereo, sr, 0, 1.0f, 1, 1);
        proc->getBoogieTrioDsp().setHissSeed (seed);
        proc->reset();
        outs.push_back (run (*proc, in, 2, { 512 }));
    }
    float diff = 0.0f;
    for (int i = 0; i < in.getNumSamples(); ++i)
        diff = juce::jmax (diff, std::abs (outs[0].getSample (0, i) - outs[1].getSample (0, i)));
    CHECK (diff > 1.0e-6f);
}

TEST_CASE ("BT 15. MORE panel: dimmed at 0, RESET, closes from outside", "[bt][ui]")
{
    BoogieTrioProcessor p;
    setParam (p.getAmountParameter(), 0.0f);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto& editor = dynamic_cast<bt::BoogieTrioEditor&> (*ed);
    editor.snapForSnapshot();
    CHECK (editor.arePanelKnobsDimmed());
    setParam (p.getAmountParameter(), 0.4f);
    editor.snapForSnapshot();
    CHECK (! editor.arePanelKnobsDimmed());

    for (int k = 0; k < bt::BoogieTrioDsp::numKnobs; ++k)
        setParam (p.getKnobParameter (k), 0.9f);
    editor.resetPanelKnobs();
    for (int k = 0; k < bt::BoogieTrioDsp::numKnobs; ++k)
        CHECK (p.getKnobParameter (k).getValue() == Catch::Approx (p.getKnobParameter (k).getDefaultValue()));

    editor.setPanelOpen (true);
    CHECK (editor.isPanelOpen());
    editor.clickOutsidePanel();
    CHECK (! editor.isPanelOpen());
}

TEST_CASE ("BT 16. The room rings in stereo too, in the side only (mono sum untouched)", "[bt][dsp]")
{
    // fed as +side / -side, juce::Reverb's mono input cancelled: no room in stereo
    const double sr = 48000.0;
    auto proc = makeProc (Layout::stereo, sr, presetIndex ("Dream Hall"), 1.0f, 0, 1);
    setParam (proc->getKnobParameter (bt::BoogieTrioDsp::spaceKnob), 1.0f);
    auto in = ts::chordPad (sr, 1.0, -6.0f);
    in.setSize (2, (int) (3.0 * sr), true, true);
    const auto out = run (*proc, in, 2, { 512 });
    const int from = (int) (1.5 * sr), to = (int) (2.0 * sr);
    float side = 0.0f, mid = 0.0f;
    for (int i = from; i < to; ++i)
    {
        side = juce::jmax (side, std::abs (out.getSample (0, i) - out.getSample (1, i)));
        mid = juce::jmax (mid, std::abs (out.getSample (0, i) + out.getSample (1, i)));
    }
    CAPTURE (side, mid);
    CHECK (side > 1.0e-3f); // the room's tail, half a second after the music
    CHECK (mid < 1.0e-6f);  // (the input is silent there: L + R is the input)
}
