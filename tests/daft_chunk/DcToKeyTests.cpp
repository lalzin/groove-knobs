// DAFT CHUNK - TO KEY (0.2.1): the whole sample transposed to another key by
// the smallest interval (-6..+5, a tritone down), its mode kept. Off: the
// sound as before, bit for bit. FREE: transposed at its own length; TEMPO:
// stretched and transposed; VINYL: the speed's pitch taken back. The slices'
// PITCH adds on top; the WAV / KIT exports are transposed; toggled while a
// note plays: no NaN, no click (a 3 ms crossfade into the new audio); saved
// with the session; greyed out without a clear key.

#include "DaftChunkProcessor.h"
#include "DcSignals.h"
#include "Exporter.h"
#include "GkTestUtils.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <functional>
#include <thread>

using namespace daftchunk;
using gktest::setParam;

namespace
{
using dctest::sr;
using E = DaftChunkEngine;

constexpr int toC = 1, toEb = 4, toA = 10; // TO KEY choices (0: off, 1..12 = C..B)

struct HostAt final : juce::AudioPlayHead
{
    double bpm = 120.0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setIsPlaying (false);
        p.setPpqPosition (0.0);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        return p;
    }
};

juce::AudioBuffer<float> toBuffer (const std::vector<float>& x)
{
    juce::AudioBuffer<float> b (2, (int) x.size());
    for (int c = 0; c < 2; ++c)
        b.copyFrom (c, 0, x.data(), (int) x.size());
    return b;
}

/** 2 s of a tone at 220 Hz (A3): a sine with a little of its harmonics (a clear A). */
std::vector<float> toneA (bool pureSine = false)
{
    std::vector<float> x ((size_t) (2.0 * sr));
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double ph = dctest::twoPi * 220.0 * (double) i / sr;
        x[i] = 0.4f * (float) (pureSine ? std::sin (ph) : std::sin (ph) + 0.3 * std::sin (2.0 * ph) + 0.15 * std::sin (3.0 * ph)) / (pureSine ? 1.0f : 1.3f);
    }
    return x;
}

/** The tone loaded "at 120 BPM": 4 slices of a beat (0.5 s), ONE SHOT, no effects. */
std::unique_ptr<DaftChunkProcessor> toneKit (const std::vector<float>& x, HostAt* host = nullptr, bool realtime = false)
{
    auto p = std::make_unique<DaftChunkProcessor>();
    p->setNonRealtime (! realtime);
    p->prepareToPlay (sr, 256);
    setParam (p->getKnobParameter (E::pumpKnob), 0.0f);
    setParam (p->getKnobParameter (E::crushKnob), 0.0f);
    setParam (p->getChoiceParameter (E::sweepChoice), (float) E::sweepOff);
    setParam (p->getChoiceParameter (E::playChoice), (float) E::oneShot);
    p->setPlayHead (host);
    p->loadAudio (toBuffer (x), sr, "tone");
    p->waitForAnalysis();
    p->setBpm (120.0);
    p->setFirstBeat (0.0);
    p->setMode (SliceMode::grid);
    p->setDivision (4);
    REQUIRE (p->getKit()->slices.size() == 4);
    juce::AudioBuffer<float> b (2, 256);
    juce::MidiBuffer m;
    p->processBlock (b, m); // (the host's tempo known)
    p->stretchNow();
    return p;
}

/** Renders `total` samples with note-ons {sample, note}; `beforeBlock` runs before each block. */
juce::AudioBuffer<float> play (DaftChunkProcessor& p, const std::vector<std::pair<int, int>>& notes, int total,
                               const std::function<void (int)>& beforeBlock = {}, int block = 256)
{
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    for (int pos = 0; pos < total; pos += block)
    {
        if (beforeBlock)
            beforeBlock (pos);
        const int n = std::min (block, total - pos);
        juce::AudioBuffer<float> b (2, n);
        b.clear();
        juce::MidiBuffer midi;
        for (const auto& [at, note] : notes)
            if (at >= pos && at < pos + n)
                midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 127), at - pos);
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

/** The fundamental (Hz) of channel 0 in [from, from + len): the autocorrelation's first strong peak. */
double pitchOf (const juce::AudioBuffer<float>& b, int from, int len, double rate = sr)
{
    const float* x = b.getReadPointer (0) + from;
    const int minLag = (int) (rate / 1000.0), maxLag = (int) (rate / 60.0);
    std::vector<double> r ((size_t) maxLag + 2, 0.0);
    double best = 0.0;
    for (int lag = minLag; lag <= maxLag + 1; ++lag)
    {
        double s = 0.0, e0 = 0.0, e1 = 0.0;
        for (int i = 0; i + lag < len; ++i)
        {
            s += (double) x[i] * x[i + lag];
            e0 += (double) x[i] * x[i];
            e1 += (double) x[i + lag] * x[i + lag];
        }
        r[(size_t) lag] = s / std::sqrt (std::max (1.0e-12, e0 * e1));
        best = std::max (best, r[(size_t) lag]);
    }
    for (int lag = minLag + 1; lag <= maxLag; ++lag)
        if (r[(size_t) lag] > 0.9 * best && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] >= r[(size_t) lag + 1])
        {
            const double a = r[(size_t) lag - 1], c = r[(size_t) lag], d = r[(size_t) lag + 1];
            const double den = a - 2.0 * c + d;
            const double shift = std::abs (den) > 1.0e-12 ? 0.5 * (a - d) / den : 0.0;
            return rate / (lag + shift);
        }
    return 0.0;
}

int soundingLength (const juce::AudioBuffer<float>& b)
{
    int last = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > 1.0e-4f)
            last = i;
    return last;
}

double semitonesBetween (double hz, double ref) { return 12.0 * std::log2 (hz / ref); }
} // namespace

TEST_CASE ("DC K0 the key's confidence on typical sounds (prints)", "[.keyconf]")
{
    auto conf = [] (const std::vector<float>& x, const char* what)
    {
        const float* ch[] { x.data() };
        const auto a = analyse (ch, 1, (int64_t) x.size(), sr);
        std::printf ("%-28s %-6s confidence %.3f\n", what, a.key.name().toRawUTF8(), (double) a.key.confidence);
    };
    conf (toneA(), "tone A (3 harmonics)");
    conf (toneA (true), "sine A");
    for (int style = 0; style < 3; ++style)
        conf (dctest::drumLoop (122.0, 4, style, 12u + (unsigned) style), "drum loop");
    auto bassy = dctest::drumLoop (122.0, 2, 2, 12u);
    for (size_t i = 0; i < bassy.size(); ++i)
    {
        const double t = (double) i / sr;
        const int step = (int) (t / (60.0 / 122.0 / 2.0));
        const double f = (step % 8 < 4 ? 55.0 : 65.4) * (step % 2 == 0 ? 1.0 : 2.0);
        bassy[i] += 0.18f * (float) std::sin (dctest::twoPi * f * t);
    }
    conf (bassy, "drums + bass (screenshots)");
    std::vector<float> noise ((size_t) (4.0 * sr));
    juce::Random rng (3);
    for (auto& v : noise)
        v = 0.3f * (rng.nextFloat() * 2.0f - 1.0f);
    conf (noise, "white noise");
    // a file given (DC_KEY_FILES="a.wav;b.wav")
    if (const char* files = std::getenv ("DC_KEY_FILES"))
        for (const auto& path : juce::StringArray::fromTokens (files, ";", ""))
        {
            juce::String error;
            if (const auto s = decodeFile (juce::File (path), error))
            {
                std::vector<float> m ((size_t) s->audio.getNumSamples());
                for (int c = 0; c < s->audio.getNumChannels(); ++c)
                    for (size_t i = 0; i < m.size(); ++i)
                        m[i] += s->audio.getSample (c, (int) i) / (float) s->audio.getNumChannels();
                conf (m, juce::File (path).getFileName().toRawUTF8());
            }
        }
}

TEST_CASE ("DC K1 the interval: the smallest way, -6..+5, a tritone down", "[dc][tokey]")
{
    for (int from = 0; from < 12; ++from)
        for (int to = 0; to < 12; ++to)
        {
            const int k = DaftChunkProcessor::keyInterval (from, to);
            CHECK (k >= -6);
            CHECK (k <= 5);
            CHECK ((((from + k) % 12) + 12) % 12 == to);
        }
    CHECK (DaftChunkProcessor::keyInterval (9, 0) == 3);   // A -> C: +3
    CHECK (DaftChunkProcessor::keyInterval (0, 6) == -6);  // C -> F#: the tritone, down
    CHECK (DaftChunkProcessor::keyInterval (9, 3) == -6);  // A -> Eb
    CHECK (DaftChunkProcessor::keyInterval (0, 5) == 5);   // C -> F: up 5
    CHECK (DaftChunkProcessor::keyInterval (0, 7) == -5);  // C -> G: down 5
    CHECK (DaftChunkProcessor::keyInterval (4, 4) == 0);
}

TEST_CASE ("DC K2 off by default: the sound as before, bit for bit; no clear key: nothing transposed", "[dc][tokey]")
{
    const auto x = toneA();
    auto p = toneKit (x);
    CHECK (p->getToKey() == E::toKeyOff);
    REQUIRE (p->hasReliableKey());
    CHECK (p->getSample()->analysis.key.tonic == 9); // A
    CHECK (p->getKit()->stretched == nullptr);
    CHECK (p->getKit()->transpose == 0.0);
    // the slice as cut (as DC P3)
    const auto& s = p->getKit()->slices[1];
    const auto expected = renderSlice (x.data(), (int64_t) x.size(), s, sr);
    const auto out = play (*p, { { 100, E::baseNote + 1 } }, (int) expected.size() + 400);
    float err = 0.0f;
    for (size_t k = 0; k + 1 < expected.size(); ++k)
        err = std::max (err, std::abs (out.getSample (0, 100 + (int) k) - expected[k]));
    CHECK (err < 0.02f * 0.4f);
    // TO KEY on the sample's own key (A): nothing to do, the same samples as off
    p->setToKey (toA);
    p->stretchNow();
    CHECK (p->getKit()->stretched == nullptr);
    const auto same = play (*p, { { 100, E::baseNote + 1 } }, (int) expected.size() + 400);
    float d = 0.0f;
    for (int i = 0; i < out.getNumSamples(); ++i)
        d = std::max (d, std::abs (out.getSample (0, i) - same.getSample (0, i)));
    CHECK (d == 0.0f);

    // a drum loop: no clear key, TO KEY set but nothing changes (the output identical)
    const auto drums = dctest::drumLoop (120.0, 2, 0, 5u);
    auto a = std::make_unique<DaftChunkProcessor>(), b = std::make_unique<DaftChunkProcessor>();
    for (auto* q : { a.get(), b.get() })
    {
        q->setNonRealtime (true);
        q->prepareToPlay (sr, 256);
        q->loadAudio (toBuffer (drums), sr, "drums");
        q->waitForAnalysis();
    }
    INFO ("drum loop key " << a->getSample()->analysis.key.name() << " confidence " << a->getSample()->analysis.key.confidence);
    CHECK_FALSE (a->hasReliableKey());
    b->setToKey (toC);
    b->stretchNow();
    CHECK (b->getKeyShift() == 0);
    CHECK_FALSE (b->isKeyShifting());
    CHECK (b->getKit()->stretched == nullptr);
    const auto oa = play (*a, { { 0, 36 }, { 9000, 38 } }, 30000), ob = play (*b, { { 0, 36 }, { 9000, 38 } }, 30000);
    float diff = 0.0f;
    for (int i = 0; i < oa.getNumSamples(); ++i)
        diff = std::max (diff, std::abs (oa.getSample (0, i) - ob.getSample (0, i)));
    CHECK (diff == 0.0f);
}

TEST_CASE ("DC K3 FREE: transposed by the interval, the length kept; the slice's PITCH adds on top", "[dc][tokey]")
{
    const auto x = toneA();
    auto p = toneKit (x);
    setParam (p->getChoiceParameter (E::syncChoice), (float) E::free);
    const int beat = (int) (sr * 0.5);
    for (const auto& [choice, semis] : { std::pair<int, int> { toC, 3 }, { toEb, -6 }, { toA, 0 } })
    {
        p->setToKey (choice);
        p->stretchNow();
        CHECK (p->getKeyShift() == semis);
        const auto kit = p->getKit();
        CHECK (kit->timeScale == 1.0);
        CHECK (kit->transpose == Catch::Approx ((double) semis).margin (1.0e-9));
        CHECK ((kit->stretched != nullptr) == (semis != 0));
        if (kit->stretched != nullptr)
            CHECK (kit->stretched->getNumSamples() == (int) x.size()); // the same length
        const auto out = play (*p, { { 0, E::baseNote + 1 } }, beat + 4000);
        const double hz = pitchOf (out, 4000, 8192);
        INFO ("TO KEY " << choice << ": " << hz << " Hz");
        CHECK (semitonesBetween (hz, 220.0) == Catch::Approx ((double) semis).margin (0.1));
        CHECK (std::abs (soundingLength (out) - beat) < 300); // a beat, as before
    }
    // the slice's own PITCH on top: +3 then +2 = +5
    p->setToKey (toC);
    p->stretchNow();
    SliceParams sp;
    sp.pitch = 2.0f;
    p->setSliceParams (1, sp);
    const auto out = play (*p, { { 0, E::baseNote + 1 } }, 12000);
    CHECK (semitonesBetween (pitchOf (out, 3000, 8192), 220.0) == Catch::Approx (5.0).margin (0.1));
}

TEST_CASE ("DC K4 TEMPO: stretched to the host's tempo and transposed; VINYL: the speed's pitch taken back", "[dc][tokey][sync]")
{
    HostAt host;
    host.bpm = 126.0;
    const auto x = toneA();
    auto p = toneKit (x, &host);
    REQUIRE (p->getSync() == E::tempo);
    p->setToKey (toC);
    p->stretchNow();
    {
        const auto kit = p->getKit();
        REQUIRE (kit->stretched != nullptr);
        CHECK (kit->timeScale == Catch::Approx (120.0 / 126.0).epsilon (0.001));
        CHECK (kit->transpose == Catch::Approx (3.0));
        const int beat = (int) (sr * 60.0 / 126.0);
        const auto out = play (*p, { { 0, E::baseNote + 1 } }, beat + 4000);
        CHECK (std::abs (soundingLength (out) - beat) < 300); // a beat at 126
        CHECK (semitonesBetween (pitchOf (out, 3000, 8192), 220.0) == Catch::Approx (3.0).margin (0.1));
    }
    // VINYL: faster (a beat at 126 by speed), and still in C (the speed's +0.84 st taken back)
    p->setSync (E::vinyl);
    p->stretchNow();
    {
        const auto kit = p->getKit();
        REQUIRE (kit->stretched != nullptr);
        CHECK (kit->timeScale == 1.0);
        CHECK (kit->transpose == Catch::Approx (3.0 - 12.0 * std::log2 (126.0 / 120.0)).margin (1.0e-6));
        const int beat120 = (int) (sr * 0.5);
        const auto out = play (*p, { { 0, E::baseNote + 1 } }, beat120 + 4000);
        CHECK (std::abs (soundingLength (out) - (int) (beat120 * 120.0 / 126.0)) < 300);
        CHECK (semitonesBetween (pitchOf (out, 3000, 8192), 220.0) == Catch::Approx (3.0).margin (0.1));
    }
    // off again in VINYL: as before (the speed moves the pitch, nothing stretched)
    p->setToKey (E::toKeyOff);
    p->stretchNow();
    CHECK (p->getKit()->stretched == nullptr);
    const auto out = play (*p, { { 0, E::baseNote + 1 } }, 12000);
    CHECK (semitonesBetween (pitchOf (out, 3000, 8192), 220.0) == Catch::Approx (12.0 * std::log2 (126.0 / 120.0)).margin (0.1));
}

TEST_CASE ("DC K5 toggled while a note plays: no NaN, no click, the note goes on in the new key", "[dc][tokey][click]")
{
    const auto x = toneA (true); // a sine: any jump shows
    auto p = toneKit (x, nullptr, true);
    float srcStep = 0.0f;
    for (size_t i = 1; i < x.size(); ++i)
        srcStep = std::max (srcStep, std::abs (x[i] - x[i - 1]));
    const auto out = play (*p, { { 0, E::baseNote } }, 20000,
                           [&] (int pos)
                           {
                               if (pos == 5120)
                               {
                                   p->setToKey (toC); // +3
                                   p->stretchNow();
                               }
                               else if (pos == 12800)
                               {
                                   p->setToKey (E::toKeyOff);
                                   p->stretchNow();
                               }
                           });
    float step = 0.0f;
    bool finite = true;
    for (int i = 1; i < 20000; ++i)
    {
        finite = finite && std::isfinite (out.getSample (0, i));
        step = std::max (step, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));
    }
    CHECK (finite);
    INFO ("largest step " << step << ", the source's " << srcStep);
    CHECK (step < 2.0f * srcStep); // (a hard cut would jump by up to 0.4, 30 times more)
    // the note goes on: in the new key, then back
    CHECK (out.getRMSLevel (0, 6000, 6000) > 0.8f * out.getRMSLevel (0, 0, 5000));
    CHECK (semitonesBetween (pitchOf (out, 1000, 4096), 220.0) == Catch::Approx (0.0).margin (0.1));
    CHECK (semitonesBetween (pitchOf (out, 6000, 4096), 220.0) == Catch::Approx (3.0).margin (0.1));
    CHECK (semitonesBetween (pitchOf (out, 14000, 4096), 220.0) == Catch::Approx (0.0).margin (0.1));
}

TEST_CASE ("DC K6 TO KEY moved while the audio runs (no crash, no NaN)", "[dc][tokey][rt]")
{
    auto p = toneKit (toneA(), nullptr, true);
    std::atomic<bool> stop { false }, bad { false };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> b (2, 128);
        juce::MidiBuffer midi;
        int k = 0;
        while (! stop.load())
        {
            midi.clear();
            if (k++ % 8 == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 36 + (k / 8) % 4, (juce::uint8) 100), 0);
            b.clear();
            p->processBlock (b, midi);
            for (int i = 0; i < b.getNumSamples(); ++i)
                if (! std::isfinite (b.getSample (0, i)) || std::abs (b.getSample (0, i)) > 2.0f)
                    bad = true;
        }
    });
    for (int i = 0; i < 40; ++i)
    {
        p->setToKey (i % 13);
        if (i % 3 == 0)
            p->stretchNow();
    }
    p->stretchNow();
    stop = true;
    audio.join();
    CHECK_FALSE (bad.load());
    CHECK (p->getKit()->transpose == Catch::Approx ((double) p->getKeyShift()));
}

TEST_CASE ("DC K7 the exports: the WAV of a loop and the KIT's slices are transposed", "[dc][tokey][export]")
{
    HostAt host;
    host.bpm = 120.0;
    auto p = toneKit (toneA(), &host);
    p->getAmountParameter().setValueNotifyingHost (0.0f); // CHOP 0: the slices in order, no pitch steps
    REQUIRE (p->rollDice() >= 0);
    const int idea = p->getSelectedIdea();
    const auto dry = exporter::render (*p, idea, 120.0, sr);
    p->setToKey (toC);
    p->stretchNow();
    const auto wet = exporter::render (*p, idea, 120.0, sr);
    REQUIRE (dry.getNumSamples() == wet.getNumSamples()); // the same length (N bars)
    // a stretch of the loop where one slice holds
    double best = 0.0;
    for (int at = 2000; at + 8192 < dry.getNumSamples(); at += 11025)
    {
        const double a = pitchOf (dry, at, 4096), b = pitchOf (wet, at, 4096);
        if (a > 0.0 && b > 0.0)
            best = std::max (best, -std::abs (semitonesBetween (b, a) - 3.0));
    }
    CHECK (best > -0.1);

    const auto files = exporter::writeKit (*p, idea);
    REQUIRE (files.size() >= 2);
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (files[1].createInputStream().release(), true));
        REQUIRE (r != nullptr);
        juce::AudioBuffer<float> b ((int) r->numChannels, (int) r->lengthInSamples);
        r->read (&b, 0, b.getNumSamples(), 0, true, true);
        CHECK (b.getNumSamples() > 8192);
        CHECK (semitonesBetween (pitchOf (b, 2000, 4096), 220.0) == Catch::Approx (3.0).margin (0.1));
    }
    files[0].getParentDirectory().deleteRecursively();
}

TEST_CASE ("DC K8 the session keeps TO KEY (by name); a session without it: off", "[dc][tokey][state]")
{
    juce::MemoryBlock state;
    {
        auto p = toneKit (toneA());
        p->setToKey (toEb);
        p->getStateInformation (state);
    }
    {
        DaftChunkProcessor q;
        q.setNonRealtime (true);
        q.prepareToPlay (sr, 256);
        q.setStateInformation (state.getData(), (int) state.getSize());
        q.waitForAnalysis();
        CHECK (q.getToKey() == toEb);
        // (the session's sample: given as audio in the test, not a file: load it again)
        q.loadAudio (toBuffer (toneA()), sr, "tone");
        q.waitForAnalysis();
        q.stretchNow();
        CHECK (q.getKit()->transpose == Catch::Approx (-6.0));
    }
    {
        // a 0.2.0 session: no "tokey"
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        REQUIRE (xml != nullptr);
        REQUIRE (xml->hasAttribute ("tokey"));
        CHECK (xml->getStringAttribute ("tokey") == "Eb");
        xml->removeAttribute ("tokey");
        juce::MemoryBlock old;
        juce::AudioProcessor::copyXmlToBinary (*xml, old);
        DaftChunkProcessor q;
        q.setToKey (toC);
        q.setStateInformation (old.getData(), (int) old.getSize());
        CHECK (q.getToKey() == E::toKeyOff);
    }
}
