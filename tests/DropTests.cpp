// DROP: the knob back to the centre on the next beat / bar / 2 bars.

#include "TestHelpers.h"
#include <catch2/catch_approx.hpp>
#include <cstring>

using namespace fftest;
using ff::FrenchFilterProcessor;
namespace ts = gk::testsignals;

namespace
{
int presetIndex (const juce::String& name)
{
    const auto pm = FrenchFilterProcessor::loadBuiltInPresets();
    for (int i = 0; i < pm.size(); ++i)
        if (pm[i].name == name)
            return i;
    return -1;
}

/** A playing 4/4 transport, advanced by the test after each block. */
struct DropPlayHead final : public juce::AudioPlayHead
{
    double bpm = 120.0, sampleRate = 48000.0, startBeats = 0.0;
    bool playing = true, giveBarStart = true;
    juce::int64 samplePosition = 0;
    double ppqAt (juce::int64 s) const { return startBeats + (double) s / sampleRate * bpm / 60.0; }
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (playing);
        const double ppq = ppqAt (samplePosition);
        info.setPpqPosition (ppq);
        if (giveBarStart)
            info.setPpqPositionOfLastBarStart (4.0 * std::floor (ppq / 4.0));
        info.setTimeInSamples (samplePosition);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return info;
    }
};

std::unique_ptr<FrenchFilterProcessor> makeProc (double sr, int preset, float amount, int dropAt, int block = 512)
{
    auto p = std::make_unique<FrenchFilterProcessor>();
    setLayout (*p, 2);
    setParam (p->getPresetParameter(), (float) preset);
    setParam (p->getAmountParameter(), amount);
    setParam (p->getDropAtParameter(), (float) dropAt);
    p->prepareToPlay (sr, block);
    return p;
}

/** Runs `in` through `p` in blocks of `block`, the transport following;
    `before (blockIndex, pos)` runs before each block. */
Buffer run (FrenchFilterProcessor& p, DropPlayHead* head, const Buffer& in, int block, std::function<void (int, int)> before = {})
{
    p.setPlayHead (head);
    Buffer out (in);
    juce::MidiBuffer midi;
    int k = 0;
    for (int pos = 0; pos < out.getNumSamples(); pos += block, ++k)
    {
        const int n = juce::jmin (block, out.getNumSamples() - pos);
        if (head != nullptr)
            head->samplePosition = pos;
        if (before)
            before (k, pos);
        Buffer view (out.getArrayOfWritePointers(), out.getNumChannels(), pos, n);
        p.processBlock (view, midi);
    }
    p.setPlayHead (nullptr);
    return out;
}

void press (FrenchFilterProcessor& p) { setParam (p.getDropParameter(), 1.0f); }

bool sameRange (const Buffer& a, const Buffer& b, int from, int to)
{
    for (int ch = 0; ch < a.getNumChannels(); ++ch)
        if (std::memcmp (a.getReadPointer (ch, from), b.getReadPointer (ch, from), sizeof (float) * (size_t) (to - from)) != 0)
            return false;
    return true;
}

/** First sample from which `out` is exactly the input delayed by L, to the end (-1: never). */
int exactFrom (const Buffer& out, const Buffer& in, int L)
{
    const int n = out.getNumSamples();
    int first = n;
    for (int i = n - 1; i >= L; --i)
    {
        bool same = true;
        for (int ch = 0; ch < out.getNumChannels() && same; ++ch)
            same = juce::exactlyEqual (out.getSample (ch, i), in.getSample (ch, i - L));
        if (! same)
            break;
        first = i;
    }
    return first < n ? first : -1;
}

double diffRmsDb (const Buffer& out, const Buffer& in, int L, int from, int to)
{
    double e = 0.0;
    for (int ch = 0; ch < out.getNumChannels(); ++ch)
        for (int i = from; i < to; ++i)
        {
            const double d = (double) out.getSample (ch, i) - in.getSample (ch, i - L);
            e += d * d;
        }
    return 10.0 * std::log10 (juce::jmax (1.0e-30, e / (double) (out.getNumChannels() * (to - from))));
}
} // namespace

//==============================================================================
TEST_CASE ("20. Drop: boundaries of the next beat, bar and 2 bars", "[drop]")
{
    using P = FrenchFilterProcessor;
    // 4/4, host bar start given
    CHECK (P::nextDropBoundary (1.3, P::dropAtBeat, 4.0, 1.0, 0.0) == Catch::Approx (2.0));
    CHECK (P::nextDropBoundary (1.3, P::dropAtBar, 4.0, 1.0, 0.0) == Catch::Approx (4.0));
    CHECK (P::nextDropBoundary (1.3, P::dropAtTwoBars, 4.0, 1.0, 0.0) == Catch::Approx (8.0));
    CHECK (P::nextDropBoundary (5.0, P::dropAtTwoBars, 4.0, 1.0, 4.0) == Catch::Approx (8.0));  // bar 2: the phrase ends at bar 3
    CHECK (P::nextDropBoundary (9.5, P::dropAtTwoBars, 4.0, 1.0, 8.0) == Catch::Approx (16.0)); // bar 3: two bars to go
    // pressed right on a boundary: the next one
    CHECK (P::nextDropBoundary (4.0, P::dropAtBar, 4.0, 1.0, 4.0) == Catch::Approx (8.0));
    CHECK (P::nextDropBoundary (3.0, P::dropAtBeat, 4.0, 1.0, 0.0) == Catch::Approx (4.0));
    // 6/8: a beat is an eighth note, a bar 3 quarter notes; bars from the host's bar start
    CHECK (P::nextDropBoundary (1.2, P::dropAtBeat, 3.0, 0.5, 0.0) == Catch::Approx (1.5));
    CHECK (P::nextDropBoundary (4.0, P::dropAtBar, 3.0, 0.5, 3.0) == Catch::Approx (6.0));
    // no bar start from the host: bars counted from 0
    CHECK (P::nextDropBoundary (6.5, P::dropAtBar, 4.0, 1.0, -1.0) == Catch::Approx (8.0));
}

TEST_CASE ("20b. Drop: nothing armed (or pressed at the centre, or cancelled) = the old output, bit-exact", "[drop]")
{
    const double sr = 48000.0;
    const int preset = presetIndex ("Filtered Disco");
    REQUIRE (preset >= 0);
    const auto in = ts::grooveLoop (sr, 120.0, 2, true);

    // knob automation (LP side, then the centre, then HP), as a host would play it
    auto automate = [] (FrenchFilterProcessor& p, int k)
    {
        if (k == 20)
            setParam (p.getAmountParameter(), 0.5f);
        if (k == 60)
            setParam (p.getAmountParameter(), 0.8f);
    };

    DropPlayHead h1, h2;
    h1.sampleRate = h2.sampleRate = sr;
    h1.startBeats = h2.startBeats = 0.25;
    auto ref = makeProc (sr, preset, 0.2f, FrenchFilterProcessor::dropAtBar);
    const auto expected = run (*ref, &h1, in, 512, [&] (int k, int) { automate (*ref, k); });

    auto p = makeProc (sr, preset, 0.2f, FrenchFilterProcessor::dropAtBar);
    const auto out = run (*p, &h2, in, 512, [&] (int k, int)
    {
        automate (*p, k);
        if (k == 30) // at the centre: nothing to drop
            press (*p);
        if (k == 32)
        {
            p->applyDropActions(); // the switch goes back off
            CHECK_FALSE (p->getDropParameter().get());
            setParam (p->getDropAtParameter(), (float) FrenchFilterProcessor::dropAtBeat);
        }
        if (k == 61) // armed (a bar ahead) ...
            press (*p);
        if (k == 62)
        {
            CHECK (p->isDropArmed());
            p->applyDropActions();
        }
        if (k == 63) // ... and cancelled before the beat
            press (*p);
        if (k == 64)
        {
            CHECK_FALSE (p->isDropArmed());
            p->applyDropActions();
        }
    });
    CHECK (p->getDropCount() == 0);
    CHECK (sameRange (out, expected, 0, out.getNumSamples()));
}

TEST_CASE ("20c. Drop: lands exactly on the beat / bar / 2 bars, then the centre is bit-exact", "[drop]")
{
    const int preset = presetIndex ("Clean Cut"); // no room: the centre is the dry signal at once
    REQUIRE (preset >= 0);
    struct Case { int dropAt; double start, boundary; };
    const Case cases[] { { FrenchFilterProcessor::dropAtBeat, 1.3, 2.0 },
                         { FrenchFilterProcessor::dropAtBar, 1.3, 4.0 },
                         { FrenchFilterProcessor::dropAtTwoBars, 5.0, 8.0 } };
    for (double sr : { 44100.0, 48000.0 })
        for (const auto& c : cases)
            for (float amount : { 0.12f, 0.9f })
            {
                CAPTURE (sr, c.dropAt, amount);
                const auto in = ts::grooveLoop (sr, 120.0, 4, true);
                DropPlayHead head, refHead;
                head.sampleRate = refHead.sampleRate = sr;
                head.startBeats = refHead.startBeats = c.start;
                auto ref = makeProc (sr, preset, amount, c.dropAt);
                const auto filtered = run (*ref, &refHead, in, 480);

                auto p = makeProc (sr, preset, amount, c.dropAt);
                const int L = p->getLatencySamples();
                const int lead = p->dropLeadSamples();
                const int boundary = (int) std::ceil ((c.boundary - c.start) / (120.0 / 60.0 / sr) - 1.0e-6);
                bool sawArmed = false;
                const auto out = run (*p, &head, in, 480, [&] (int k, int pos)
                {
                    if (k == 1)
                        press (*p);
                    if (k > 1 && pos + 480 < boundary - lead)
                        sawArmed = sawArmed || p->isDropArmed();
                    if (pos > boundary + (int) (0.2 * sr) && p->getDropParameter().get())
                        p->applyDropActions(); // the message thread, a while later
                });
                CHECK (sawArmed);
                CHECK (p->getDropCount() == 1);
                CHECK_FALSE (p->isDropArmed());

                // untouched until the glide starts (dropLeadSamples before the boundary)
                int firstDiff = -1;
                for (int i = 0; i < boundary - lead && firstDiff < 0; ++i)
                    for (int ch = 0; ch < 2; ++ch)
                        if (! juce::exactlyEqual (out.getSample (ch, i), filtered.getSample (ch, i)))
                            firstDiff = i;
                CAPTURE (firstDiff, boundary, lead);
                CHECK (firstDiff < 0);
                CHECK (diffRmsDb (out, in, L, boundary - lead - (int) (0.2 * sr), boundary - lead) > -40.0);
                // from the boundary on: the dry signal, bit-exact
                const int exact = exactFrom (out, in, L);
                CHECK (exact >= 0);
                CHECK (exact <= boundary);
                CHECK (exact >= boundary - lead);
                CHECK (lead < (int) (0.016 * sr)); // a short glide

                // the knob parameter followed (message thread), the switch is off
                CHECK (juce::exactlyEqual (p->macroFor (p->getAmountParameter().getValue()), 0.0f));
                CHECK_FALSE (p->getDropParameter().get());
            }
}

TEST_CASE ("20d. Drop: transport stopped or no host position = at once", "[drop]")
{
    const double sr = 48000.0;
    const int preset = presetIndex ("Clean Cut");
    const auto in = ts::grooveLoop (sr, 120.0, 1, true);
    for (int mode = 0; mode < 2; ++mode)
    {
        CAPTURE (mode);
        DropPlayHead head;
        head.sampleRate = sr;
        head.playing = false;
        auto p = makeProc (sr, preset, 0.2f, FrenchFilterProcessor::dropAtTwoBars);
        const int pressAt = 10 * 512;
        const auto out = run (*p, mode == 0 ? &head : nullptr, in, 512, [&] (int k, int)
        {
            if (k == 10)
                press (*p);
        });
        CHECK (p->getDropCount() == 1);
        const int exact = exactFrom (out, in, p->getLatencySamples());
        CHECK (exact >= pressAt);
        CHECK (exact <= pressAt + p->dropLeadSamples());
        // until the message thread sets the knob, the frame holds the centre
        CHECK_FALSE (juce::exactlyEqual (p->macroFor (p->getAmountParameter().getValue()), 0.0f));
        p->applyDropActions();
        CHECK (juce::exactlyEqual (p->macroFor (p->getAmountParameter().getValue()), 0.0f));
    }
}

TEST_CASE ("20e. Drop: no click, no NaN (sine, noise, every block size)", "[drop]")
{
    const double sr = 48000.0;
    const int preset = presetIndex ("Clean Cut");
    const int n = (int) (2.0 * sr);
    Buffer sine (2, n);
    for (int i = 0; i < n; ++i)
        for (int ch = 0; ch < 2; ++ch)
            sine.setSample (ch, i, 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / sr));

    // reference: the same knob brought back by hand at once (the frame's own ramp)
    auto handProc = makeProc (sr, preset, 0.1f, FrenchFilterProcessor::dropAtBar);
    DropPlayHead handHead;
    handHead.sampleRate = sr;
    handHead.startBeats = 1.3;
    const auto hand = run (*handProc, &handHead, sine, 512, [&] (int, int pos)
    {
        if (pos <= (int) (1.35 * sr) && pos + 512 > (int) (1.35 * sr))
            setParam (handProc->getAmountParameter(), 0.5f);
    });
    const double handBurst = zipperBurstDb (hand.getReadPointer (0), (int) (0.1 * sr), n, sr);

    for (int block : { 32, 480, 512, 4096 })
    {
        CAPTURE (block);
        auto p = makeProc (sr, preset, 0.1f, FrenchFilterProcessor::dropAtBar, block);
        DropPlayHead head;
        head.sampleRate = sr;
        head.startBeats = 1.3; // the bar at 4.0: 1.35 s in
        const auto out = run (*p, &head, sine, block, [&] (int k, int) { if (k == 2) press (*p); });
        CHECK (p->getDropCount() == 1);
        CHECK (allFinite (out));
        const double burst = zipperBurstDb (out.getReadPointer (0), (int) (0.1 * sr), n, sr);
        CAPTURE (burst, handBurst);
        CHECK (burst < -80.0); // the suite's anti-zipper threshold (test 3)
    }

    // noise through every preset: finite, under the ceiling
    const auto noise = ts::whiteNoise (2, (int) (2.0 * sr), 0.5f, 7u);
    for (int pr = 0; pr < FrenchFilterProcessor::loadBuiltInPresets().size(); ++pr)
    {
        CAPTURE (pr);
        auto p = makeProc (sr, pr, 0.95f, FrenchFilterProcessor::dropAtBeat);
        DropPlayHead head;
        head.sampleRate = sr;
        const auto out = run (*p, &head, noise, 512, [&] (int k, int) { if (k == 3) press (*p); });
        CHECK (p->getDropCount() == 1);
        CHECK (allFinite (out));
        CHECK (out.getMagnitude (0, out.getNumSamples()) <= 1.0f);
    }
}

TEST_CASE ("20f. Drop: a hand move during the drop wins; the host loop re-aims it", "[drop]")
{
    const double sr = 48000.0;
    const int preset = presetIndex ("Clean Cut");
    const auto in = ts::grooveLoop (sr, 120.0, 4, true);

    // dropped, then the knob is turned to HP before the message thread centred it
    {
        auto p = makeProc (sr, preset, 0.2f, FrenchFilterProcessor::dropAtBeat);
        DropPlayHead head;
        head.sampleRate = sr;
        head.startBeats = 0.5; // the beat at 1.0: 0.25 s in
        run (*p, &head, in, 512, [&] (int, int pos)
        {
            if (pos == 512 * 2)
                press (*p);
            if (pos == 512 * 40)
                setParam (p->getAmountParameter(), 0.8f);
            if (pos == 512 * 41)
                p->applyDropActions(); // must not centre the knob the user just moved
        });
        CHECK (p->getDropCount() == 1);
        CHECK (p->getAmountParameter().getValue() == Catch::Approx (0.8f));
        CHECK (p->getFeatures().amount.load() > 0.5f); // the frame follows the knob again
    }

    // armed, then the host jumps back (a loop): the drop waits for the next bar of the new position
    {
        auto p = makeProc (sr, preset, 0.2f, FrenchFilterProcessor::dropAtBar);
        DropPlayHead head;
        head.sampleRate = sr;
        head.startBeats = 2.0;
        int jumpedAt = -1;
        p->setPlayHead (&head);
        juce::MidiBuffer midi;
        Buffer block (2, 512);
        juce::int64 pos = 0;
        for (int k = 0; k < 200 && p->getDropCount() == 0; ++k)
        {
            if (k == 1)
                press (*p);
            if (k == 20 && jumpedAt < 0)
            {
                jumpedAt = k;
                head.startBeats = -2.0; // relocated a bar earlier
                CHECK (p->isDropArmed());
            }
            head.samplePosition = pos;
            block.clear();
            p->processBlock (block, midi);
            if (p->getDropCount() > 0)
            {
                // fired just before the next bar of the new timeline (0.0), not at the old one (4.0)
                const double ppqEnd = head.ppqAt (pos + 512);
                CHECK (ppqEnd >= -0.02);
                CHECK (head.ppqAt (pos) < 0.0);
            }
            pos += 512;
        }
        p->setPlayHead (nullptr);
        CHECK (p->getDropCount() == 1);
    }
}

TEST_CASE ("20g. Drop: parameters, state save / restore, old sessions", "[drop][state]")
{
    FrenchFilterProcessor a;
    // appended: amount, preset, freeTail, drop, dropAt, bypass
    const auto& params = a.getParameters();
    juce::StringArray ids;
    for (auto* prm : params)
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (prm))
            ids.add (withId->paramID);
    CHECK (ids.joinIntoString (",") == "amount,preset,freeTail,drop,dropAt,bypass");
    CHECK_FALSE (a.getDropParameter().get());
    CHECK (a.getDropAtParameter().getIndex() == FrenchFilterProcessor::dropAtBar);
    CHECK (a.getDropAtParameter().choices.joinIntoString ("|") == "Beat|Bar|2 Bars");

    setParam (a.getDropAtParameter(), 2.0f);
    setParam (a.getDropParameter(), 1.0f); // saved while pressed
    setParam (a.getAmountParameter(), 0.2f);
    juce::MemoryBlock state;
    a.getStateInformation (state);

    FrenchFilterProcessor b;
    setLayout (b, 2);
    b.prepareToPlay (48000.0, 512);
    b.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (b.getDropAtParameter().getIndex() == 2);
    CHECK_FALSE (b.getDropParameter().get());
    Buffer buf (2, 512);
    buf.clear();
    juce::MidiBuffer midi;
    b.processBlock (buf, midi);
    CHECK (b.getDropCount() == 0); // a restored session never drops by itself
    CHECK_FALSE (b.isDropArmed());

    // a 0.2.0 session (no drop / dropAt): the defaults
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    xml->removeAttribute ("drop");
    xml->removeAttribute ("dropAt");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);
    FrenchFilterProcessor c;
    setParam (c.getDropAtParameter(), 0.0f);
    c.setStateInformation (old.getData(), (int) old.getSize());
    CHECK (c.getDropAtParameter().getIndex() == FrenchFilterProcessor::dropAtBar);
    CHECK_FALSE (c.getDropParameter().get());
}
