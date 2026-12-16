// DAFT CHUNK - the plug-in (spec 1, 2 and 9): loading (WAV, FLAC, missing,
// longer than 60 s), the slices played from C1 exactly as cut (with their
// fades), no allocation in processBlock, the cuts moved by hand, the session
// saved and restored (settings and hand cuts), the kit swapped while the
// audio runs.

#include "DaftChunkProcessor.h"
#include "DcSignals.h"
#include "GkTestUtils.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <atomic>
#include <new>
#include <thread>

using namespace daftchunk;
using gktest::setParam;

// --- allocation counter (only counts while `countAllocations` is set, on this thread)
thread_local bool dcCountAllocations = false; // (also used by DcGeneratorTests.cpp)
std::atomic<int> dcAllocations { 0 };
namespace
{
thread_local bool& countAllocations = dcCountAllocations;
std::atomic<int>& allocations = dcAllocations;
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
using dctest::sr;

juce::AudioBuffer<float> toBuffer (const std::vector<float>& x, int channels = 2)
{
    juce::AudioBuffer<float> b (channels, (int) x.size());
    for (int c = 0; c < channels; ++c)
        b.copyFrom (c, 0, x.data(), (int) x.size());
    return b;
}

std::unique_ptr<DaftChunkProcessor> loaded (const std::vector<float>& x, double hostRate = sr)
{
    auto p = std::make_unique<DaftChunkProcessor>();
    p->setNonRealtime (true);
    p->prepareToPlay (hostRate, 512);
    // the slices as they are: no output effect (the default preset pumps)
    setParam (p->getKnobParameter (DaftChunkEngine::pumpKnob), 0.0f);
    setParam (p->getKnobParameter (DaftChunkEngine::crushKnob), 0.0f);
    setParam (p->getChoiceParameter (DaftChunkEngine::sweepChoice), (float) DaftChunkEngine::sweepOff);
    p->loadAudio (toBuffer (x), sr, "loop");
    p->waitForAnalysis();
    return p;
}

// the copies of the samples loaded: a folder of the tests' own (never ~/Music/Daft Chunk/Samples)
const bool testSampleLibrary = []
{
    sampleLibraryOverride() = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("gk_dc_test_samples_" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
    return true;
}();

juce::File writeWav (const std::vector<float>& x, const juce::String& name, bool flac = false)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name + (flac ? ".flac" : ".wav"));
    f.deleteFile();
    std::unique_ptr<juce::AudioFormat> fmt;
    if (flac)
        fmt = std::make_unique<juce::FlacAudioFormat>();
    else
        fmt = std::make_unique<juce::WavAudioFormat>();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (f);
    auto w = fmt->createWriterFor (stream, juce::AudioFormatWriterOptions {}.withSampleRate (sr).withNumChannels (2).withBitsPerSample (24));
    REQUIRE (w != nullptr);
    const auto b = toBuffer (x);
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

/** Renders `seconds` with note-ons at given sample positions. */
juce::AudioBuffer<float> play (DaftChunkProcessor& p, const std::vector<std::pair<int, int>>& notes, int total, int block = 256)
{
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    for (int pos = 0; pos < total; pos += block)
    {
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
} // namespace

TEST_CASE ("DC P1 a loop loaded: analysed, sliced, the tempo right", "[dc][plugin]")
{
    const auto x = dctest::drumLoop (122.0, 4, 0, 1u);
    auto p = loaded (x);
    REQUIRE (p->getSample() != nullptr);
    CHECK_FALSE (p->isAnalysing());
    CHECK (p->getBpm() == Catch::Approx (122.0).margin (0.01));
    CHECK (p->getKit()->slices.size() >= 16);
    CHECK (p->getKit()->slices.size() <= 64);
    CHECK (p->getStatus().isEmpty());
}

TEST_CASE ("DC P2 files: WAV and FLAC read, a missing file says so, longer than 60 s is cut", "[dc][plugin]")
{
    const auto x = dctest::drumLoop (118.0, 4, 1, 2u);
    for (bool flac : { false, true })
    {
        const auto f = writeWav (x, "dc_test_loop", flac);
        DaftChunkProcessor p;
        p.loadFile (f);
        p.waitForAnalysis();
        REQUIRE (p.getSample() != nullptr);
        CHECK (p.getSample()->audio.getNumSamples() == (int) x.size());
        CHECK (p.getSample()->name == "dc_test_loop");
        CHECK (p.getBpm() == Catch::Approx (118.0).margin (0.05));
        f.deleteFile();
    }
    {
        DaftChunkProcessor p;
        p.loadFile (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("no_such_sample.wav"));
        p.waitForAnalysis();
        CHECK (p.getSample() == nullptr);
        CHECK (p.getStatus().contains ("no_such_sample.wav"));
    }
    {
        const auto f = writeWav (dctest::drumLoop (120.0, 33, 0, 3u), "dc_test_long"); // 66 s
        DaftChunkProcessor p;
        p.loadFile (f);
        p.waitForAnalysis();
        REQUIRE (p.getSample() != nullptr);
        CHECK (p.getSample()->audio.getNumSamples() == (int) (60.0 * sr));
        CHECK (p.getStatus() == gk::tr ("Raccourci \xc3\xa0 60 s", "Trimmed to 60 s"));
        f.deleteFile();
    }
}

TEST_CASE ("DC P3 a note plays its slice, exactly as cut (C1 = slice 1)", "[dc][plugin]")
{
    const auto x = dctest::drumLoop (120.0, 2, 0, 4u);
    auto p = loaded (x);
    const auto kit = p->getKit();
    REQUIRE (kit->slices.size() > 4);
    for (int i : { 0, 3 })
    {
        const auto& s = kit->slices[(size_t) i];
        const auto expected = renderSlice (x.data(), (int64_t) x.size(), s, sr);
        const auto out = play (*p, { { 100, DaftChunkEngine::baseNote + i } }, (int) expected.size() + 400);
        double err = 0.0, ref = 0.0;
        for (size_t k = 0; k + 1 < expected.size(); ++k)
        {
            const float y = out.getSample (0, 100 + (int) k);
            const float e = expected[k] * 1.0f; // velocity 127 = 1
            err = std::max (err, (double) std::abs (y - e));
            ref = std::max (ref, (double) std::abs (e));
        }
        INFO ("slice " << i << " max error " << err << " of " << ref);
        CHECK (err < 0.02 * ref + 1.0e-4);
        // silent after it ends
        CHECK (out.getMagnitude (0, 100 + (int) expected.size() + 10, 200) < 1.0e-6f);
    }
}

TEST_CASE ("DC P4 a new note cuts the last one without a click; host at 48 kHz", "[dc][plugin][click]")
{
    const auto x = dctest::drumLoop (120.0, 2, 0, 5u);
    auto p = loaded (x, 48000.0);
    const auto out = play (*p, { { 0, 36 }, { 3000, 37 }, { 5000, 36 }, { 5100, 38 } }, 30000);
    // the steepest step of the output: no more than the source's own (resampled)
    float src = 0.0f, mine = 0.0f;
    for (size_t i = 1; i < x.size(); ++i)
        src = std::max (src, std::abs (x[i] - x[i - 1]));
    for (int i = 1; i < out.getNumSamples(); ++i)
        mine = std::max (mine, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));
    CHECK (mine <= src * 1.1f);
    CHECK (out.getMagnitude (0, 0, 30000) > 0.1f);
}

TEST_CASE ("DC P5 no allocation in processBlock", "[dc][plugin][rt]")
{
    const auto x = dctest::drumLoop (124.0, 2, 2, 6u);
    auto p = loaded (x);
    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer midi;
    midi.ensureSize (1024);
    p->getDsp().preview (2);
    countAllocations = true;
    allocations = 0;
    for (int k = 0; k < 200; ++k)
    {
        midi.clear();
        if (k % 7 == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, 36 + k % 12, (juce::uint8) 100), k % 300);
        b.clear();
        p->processBlock (b, midi);
    }
    countAllocations = false;
    CHECK (allocations.load() == 0);
}

TEST_CASE ("DC P6 the cuts by hand: move, add, remove; the settings re-slice", "[dc][plugin]")
{
    const auto x = dctest::drumLoop (120.0, 2, 0, 7u);
    auto p = loaded (x);
    const auto n0 = p->getKit()->slices.size();
    const auto s2 = p->getKit()->slices[2];
    p->moveCut (2, s2.start + (int64_t) (0.05 * sr));
    CHECK (p->hasUserCuts());
    CHECK (std::abs (p->getKit()->slices[2].start - (s2.start + (int64_t) (0.05 * sr))) < (int64_t) (0.006 * sr));
    CHECK (p->getKit()->slices.size() == n0);
    // never past its neighbours
    p->moveCut (2, 0);
    CHECK (p->getKit()->slices[2].start > p->getKit()->slices[1].start);
    p->addCut ((p->getKit()->slices[4].start + p->getKit()->slices[4].end) / 2);
    CHECK (p->getKit()->slices.size() == n0 + 1);
    p->removeCut (1);
    CHECK (p->getKit()->slices.size() == n0);
    p->setMode (SliceMode::grid);
    CHECK_FALSE (p->hasUserCuts());
    p->setDivision (8);
    CHECK (p->getKit()->slices.size() == 16); // 2 bars of 1/8
    p->halveBpm();
    CHECK (p->getBpm() == Catch::Approx (60.0).margin (0.01));
    CHECK (p->getKit()->slices.size() == 8);
    p->setBpm (-1.0);
    CHECK (p->getBpm() == Catch::Approx (120.0).margin (0.01));
}

TEST_CASE ("DC P7 the session: the sample, the settings and the hand cuts come back", "[dc][plugin][state]")
{
    const auto x = dctest::drumLoop (126.0, 2, 1, 8u);
    const auto f = writeWav (x, "dc_test_state");
    juce::MemoryBlock state;
    std::vector<int64_t> starts;
    {
        DaftChunkProcessor p;
        p.loadFile (f);
        p.waitForAnalysis();
        p.setMode (SliceMode::mixed);
        p.setDivision (8);
        p.setSensitivity (0.7f);
        p.moveCut (3, p.getKit()->slices[3].start + 900);
        for (const auto& s : p.getKit()->slices)
            starts.push_back (s.start);
        setParam (p.getAmountParameter(), 0.66f);
        p.getStateInformation (state);
    }
    DaftChunkProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    q.waitForAnalysis();
    REQUIRE (q.getSample() != nullptr);
    CHECK (q.getSettings().mode == SliceMode::mixed);
    CHECK (q.getSettings().division == 8);
    CHECK (q.getSettings().sensitivity == Catch::Approx (0.7f));
    CHECK (q.hasUserCuts());
    REQUIRE (q.getKit()->slices.size() == starts.size());
    for (size_t i = 0; i < starts.size(); ++i)
        CHECK (q.getKit()->slices[i].start == starts[i]);
    CHECK (q.getAmountParameter().convertFrom0to1 (q.getAmountParameter().getValue()) == Catch::Approx (0.66f).margin (0.001));
    f.deleteFile();
}

TEST_CASE ("DC P8 the kit changes while the audio runs (no crash, no stale slice)", "[dc][plugin][rt]")
{
    const auto x = dctest::drumLoop (120.0, 2, 0, 9u);
    auto p = loaded (x);
    std::atomic<bool> stop { false };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> b (2, 128);
        juce::MidiBuffer midi;
        int k = 0;
        while (! stop.load())
        {
            midi.clear();
            midi.addEvent (juce::MidiMessage::noteOn (1, 36 + (k++ % 20), (juce::uint8) 100), 0);
            b.clear();
            p->processBlock (b, midi);
        }
    });
    for (int i = 0; i < 300; ++i)
    {
        const auto& sl = p->getKit()->slices;
        if (i % 3 == 0)
            p->setSensitivity ((float) (i % 10) / 10.0f);
        else if (sl.size() > 3)
            p->moveCut (1 + i % ((int) sl.size() - 2), sl[1].start + (i % 50) * 10);
    }
    stop = true;
    audio.join();
    CHECK (p->getKit() != nullptr);
}

namespace
{
using E = DaftChunkEngine;

/** Renders note-ons / note-offs: {sample, note, on}. */
juce::AudioBuffer<float> playEvents (DaftChunkProcessor& p, const std::vector<std::tuple<int, int, bool>>& events, int total, int block = 256)
{
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        juce::AudioBuffer<float> b (2, n);
        b.clear();
        juce::MidiBuffer midi;
        for (const auto& [at, note, on] : events)
            if (at >= pos && at < pos + n)
                midi.addEvent (on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 127) : juce::MidiMessage::noteOff (1, note), at - pos);
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c)
            out.copyFrom (c, pos, b, c, 0, n);
    }
    return out;
}

float rmsOf (const juce::AudioBuffer<float>& b, int from, int len) { return b.getRMSLevel (0, from, len); }

/** A held tone (a slice that lasts): 1 s of a 220 Hz saw, as one slice per 0.5 s on the grid. */
std::unique_ptr<DaftChunkProcessor> toneKit()
{
    std::vector<float> x ((size_t) (2.0 * sr));
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = 0.4f * (float) (2.0 * std::fmod (220.0 * (double) i / sr, 1.0) - 1.0);
    auto p = loaded (x);
    p->setMode (SliceMode::grid);
    p->setBpm (120.0);
    p->setFirstBeat (0.0);
    p->setDivision (4); // 4 slices of 0.5 s
    REQUIRE (p->getKit()->slices.size() == 4);
    return p;
}
} // namespace

TEST_CASE ("DC S1 envelope: GATE releases on note-off, ONE SHOT plays on", "[dc][plugin][sound]")
{
    auto p = toneKit();
    setParam (p->getKnobParameter (E::releaseKnob), 0.05f);
    // GATE: released at 0.1 s -> silent ~0.1 s later
    auto out = playEvents (*p, { { 0, 36, true }, { 4410, 36, false } }, 22050);
    CHECK (rmsOf (out, 1000, 2000) > 0.1f);
    CHECK (rmsOf (out, 4410 + 4410, 2000) < 0.003f);
    // ONE SHOT: the note-off changes nothing
    setParam (p->getChoiceParameter (E::playChoice), (float) E::oneShot);
    out = playEvents (*p, { { 0, 37, true }, { 4410, 37, false } }, 22050);
    CHECK (rmsOf (out, 4410 + 4410, 2000) > 0.1f);
}

TEST_CASE ("DC S2 attack, decay, sustain", "[dc][plugin][sound]")
{
    auto p = toneKit();
    setParam (p->getKnobParameter (E::attackKnob), 0.1f);
    setParam (p->getKnobParameter (E::decayKnob), 0.05f);
    setParam (p->getKnobParameter (E::sustainKnob), 0.25f);
    const auto out = playEvents (*p, { { 0, 36, true } }, 20000);
    const float early = rmsOf (out, 400, 400), peak = rmsOf (out, 4200, 400), held = rmsOf (out, 15000, 1000);
    CHECK (early < 0.2f * peak);               // still rising
    CHECK (held == Catch::Approx (0.25f * peak).epsilon (0.15)); // down to the sustain
}

TEST_CASE ("DC S3 POLY overlaps, COUPE cuts", "[dc][plugin][sound]")
{
    auto p = toneKit();
    setParam (p->getChoiceParameter (E::modeChoice), (float) E::poly);
    auto out = playEvents (*p, { { 0, 36, true }, { 2000, 37, true } }, 8000);
    const float both = rmsOf (out, 5000, 2000);
    setParam (p->getChoiceParameter (E::modeChoice), (float) E::cut);
    out = playEvents (*p, { { 0, 36, true }, { 2000, 37, true } }, 8000);
    const float one = rmsOf (out, 5000, 2000);
    CHECK (both > 1.2f * one);
}

TEST_CASE ("DC S4 a slice's own: reverse, pitch +12, fine start and end, filter", "[dc][plugin][sound]")
{
    const auto x = dctest::drumLoop (120.0, 2, 0, 13u);
    auto p = loaded (x);
    p->setMode (SliceMode::grid);
    p->setDivision (4);
    const auto s = p->getKit()->slices[1];
    const int len = (int) (s.end - s.start);
    auto lengthOf = [&] (const juce::AudioBuffer<float>& b)
    {
        int last = 0;
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (std::abs (b.getSample (0, i)) > 1.0e-5f)
                last = i;
        return last;
    };
    setParam (p->getChoiceParameter (E::playChoice), (float) E::oneShot);
    const auto plain = playEvents (*p, { { 0, 37, true } }, len + 2000);
    {
        // the lengths on a held tone (a drum slice ends in silence)
        auto t = toneKit();
        setParam (t->getChoiceParameter (E::playChoice), (float) E::oneShot);
        const int tl = (int) (t->getKit()->slices[1].end - t->getKit()->slices[1].start);
        CHECK (std::abs (lengthOf (playEvents (*t, { { 0, 37, true } }, tl + 2000)) - tl) < 200);
        SliceParams tp;
        tp.pitch = 12.0f;
        t->setSliceParams (1, tp);
        CHECK (std::abs (lengthOf (playEvents (*t, { { 0, 37, true } }, tl + 2000)) - tl / 2) < 200);
        tp = {};
        tp.start = 0.25f;
        tp.end = 0.25f;
        t->setSliceParams (1, tp);
        CHECK (std::abs (lengthOf (playEvents (*t, { { 0, 37, true } }, tl + 2000)) - tl / 2) < 200);
    }
    SliceParams sp;
    sp = {};
    sp.reverse = true;
    p->setSliceParams (1, sp);
    const auto rev = playEvents (*p, { { 0, 37, true } }, len + 2000);
    // reversed: the loud attack comes at the end
    CHECK (rmsOf (rev, len - 3000, 2500) > 2.0f * rmsOf (rev, 200, 2500));

    sp = {};
    sp.filter = -0.6f; // the slice's low-pass: ~320 Hz
    p->setSliceParams (1, sp);
    const auto dull = playEvents (*p, { { 0, 37, true } }, len + 2000);
    auto treble = [] (const juce::AudioBuffer<float>& b)
    {
        double e = 0.0;
        for (int i = 1; i < b.getNumSamples(); ++i)
            e += std::pow (b.getSample (0, i) - b.getSample (0, i - 1), 2.0);
        return e;
    };
    CHECK (treble (dull) < 0.1 * treble (plain));
    CHECK (p->getSliceParams (0).isDefault());
    p->applyToAllSlices (1);
    CHECK (p->getSliceParams (0).filter == Catch::Approx (-0.6f));
    // the right side: a high-pass (the lows go)
    sp = {};
    sp.filter = 0.6f; // ~1.3 kHz high-pass
    p->setSliceParams (1, sp);
    const auto thin = playEvents (*p, { { 0, 37, true } }, len + 2000);
    auto lows = [] (const juce::AudioBuffer<float>& b)
    {
        double e = 0.0, lp = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            lp += 0.01 * (b.getSample (0, i) - lp); // ~70 Hz low-pass
            e += lp * lp;
        }
        return e;
    };
    CHECK (lows (thin) < 0.05 * lows (plain));
}

TEST_CASE ("DC S5 the session keeps the slices' own settings", "[dc][plugin][state]")
{
    const auto x = dctest::drumLoop (120.0, 2, 0, 14u);
    const auto f = writeWav (x, "dc_test_params");
    juce::MemoryBlock state;
    {
        DaftChunkProcessor p;
        p.loadFile (f);
        p.waitForAnalysis();
        SliceParams sp;
        sp.pitch = -5.0f;
        sp.gainDb = 3.0f;
        sp.reverse = true;
        sp.end = 0.2f;
        p.setSliceParams (2, sp);
        p.getStateInformation (state);
    }
    DaftChunkProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    q.waitForAnalysis();
    const auto sp = q.getSliceParams (2);
    CHECK (sp.pitch == Catch::Approx (-5.0f));
    CHECK (sp.gainDb == Catch::Approx (3.0f));
    CHECK (sp.reverse);
    CHECK (sp.end == Catch::Approx (0.2f));
    CHECK (q.getSliceParams (1).isDefault());
    f.deleteFile();
}

namespace
{
/** A host transport at a fixed tempo. */
struct FixedPlayHead final : juce::AudioPlayHead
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

/** Zero crossings per second of channel 0 in [from, from + len). */
double crossingRate (const juce::AudioBuffer<float>& b, int from, int len)
{
    int n = 0;
    for (int i = from + 1; i < from + len; ++i)
        if ((b.getSample (0, i - 1) < 0.0f) != (b.getSample (0, i) < 0.0f))
            ++n;
    return n * sr / len;
}

int soundingLength (const juce::AudioBuffer<float>& b)
{
    int last = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
        if (std::abs (b.getSample (0, i)) > 1.0e-4f)
            last = i;
    return last;
}

/** A 220 Hz saw, 2 s, "at 120 BPM": 4 slices of a beat. */
std::unique_ptr<DaftChunkProcessor> toneAt120 (FixedPlayHead& ph)
{
    std::vector<float> x ((size_t) (2.0 * sr));
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = 0.4f * (float) (2.0 * std::fmod (220.0 * (double) i / sr, 1.0) - 1.0);
    auto p = loaded (x);
    p->setPlayHead (&ph);
    p->setBpm (120.0);
    p->setFirstBeat (0.0);
    p->setMode (SliceMode::grid);
    p->setDivision (4);
    setParam (p->getChoiceParameter (E::playChoice), (float) E::oneShot);
    juce::AudioBuffer<float> b (2, 256);
    juce::MidiBuffer m;
    p->processBlock (b, m); // (the engine sees the host's tempo)
    return p;
}
} // namespace

TEST_CASE ("DC T1 TEMPO: the slices at the host's tempo, the same pitch", "[dc][plugin][sync]")
{
    FixedPlayHead ph;
    ph.bpm = 126.0;
    auto p = toneAt120 (ph);
    CHECK (p->getHostBpm() == Catch::Approx (126.0));
    p->stretchNow();
    const auto kit = p->getKit();
    REQUIRE (kit->stretched != nullptr);
    CHECK (kit->timeScale == Catch::Approx (120.0 / 126.0).epsilon (0.001));
    CHECK (kit->playBpm == Catch::Approx (126.0).epsilon (0.001));
    const int beat = (int) (sr * 60.0 / 126.0);
    const auto out = playEvents (*p, { { 0, 37, true } }, beat + 4000);
    CHECK (std::abs (soundingLength (out) - beat) < 300);                 // a beat at 126
    CHECK (crossingRate (out, 2000, 12000) == Catch::Approx (440.0).epsilon (0.02)); // still 220 Hz (2 crossings a period)
}

TEST_CASE ("DC T2 VINYLE: faster and higher; LIBRE: as it is; no host tempo: as it is", "[dc][plugin][sync]")
{
    FixedPlayHead ph;
    ph.bpm = 126.0;
    auto p = toneAt120 (ph);
    p->setSync (E::vinyl);
    p->stretchNow();
    CHECK (p->getKit()->stretched == nullptr);
    const int beat120 = (int) (sr * 0.5);
    auto out = playEvents (*p, { { 0, 37, true } }, beat120 + 4000);
    CHECK (std::abs (soundingLength (out) - (int) (beat120 * 120.0 / 126.0)) < 300);
    CHECK (crossingRate (out, 2000, 12000) == Catch::Approx (440.0 * 126.0 / 120.0).epsilon (0.02));

    p->setSync (E::free);
    p->stretchNow();
    out = playEvents (*p, { { 0, 37, true } }, beat120 + 4000);
    CHECK (std::abs (soundingLength (out) - beat120) < 300);
    CHECK (crossingRate (out, 2000, 12000) == Catch::Approx (440.0).epsilon (0.02));

    // TEMPO without a host tempo (the standalone app, no transport): as it is
    p->setSync (E::tempo);
    p->setPlayHead (nullptr);
    {
        juce::AudioBuffer<float> b (2, 256);
        juce::MidiBuffer m;
        p->processBlock (b, m);
    }
    p->stretchNow();
    CHECK (p->getKit()->stretched == nullptr);
    out = playEvents (*p, { { 0, 37, true } }, beat120 + 4000);
    CHECK (std::abs (soundingLength (out) - beat120) < 300);
}

TEST_CASE ("DC T3 the host's tempo changes: stretched again", "[dc][plugin][sync]")
{
    FixedPlayHead ph;
    ph.bpm = 100.0;
    auto p = toneAt120 (ph);
    p->stretchNow();
    CHECK (p->getKit()->timeScale == Catch::Approx (1.2).epsilon (0.001));
    ph.bpm = 130.0;
    juce::AudioBuffer<float> b (2, 256);
    juce::MidiBuffer m;
    p->processBlock (b, m);
    p->stretchNow();
    CHECK (p->getKit()->timeScale == Catch::Approx (120.0 / 130.0).epsilon (0.001));
    // the sample's tempo set by hand: stretched from it
    p->setBpm (65.0);
    p->stretchNow();
    CHECK (p->getKit()->timeScale == Catch::Approx (65.0 / 130.0).epsilon (0.001));
}

TEST_CASE ("DC P9 the session reloads its own sound: the file replaced since (a host's temporary file, a new take under the same name) changes nothing", "[dc][plugin][state]")
{
    const auto a = dctest::drumLoop (120.0, 4, 1, 31u), b = dctest::drumLoop (96.0, 4, 2, 77u);
    const auto f = writeWav (a, "dc_test_session_sample");
    DaftChunkProcessor p;
    p.loadFile (f);
    p.waitForAnalysis();
    REQUIRE (p.getSample() != nullptr);
    REQUIRE (p.getSampleHash().length() == 16);
    const juce::File copy (p.getSampleCopy());
    REQUIRE (copy.existsAsFile());
    CHECK (copy.isAChildOf (sampleLibrary()));
    CHECK (copy.getSize() == f.getSize());
    CHECK (contentHash (copy) == p.getSampleHash());
    const int len = p.getSample()->audio.getNumSamples();
    const float probe = p.getSample()->audio.getSample (0, len / 3);
    juce::MemoryBlock state;
    p.getStateInformation (state);

    // the same name, another sound
    writeWav (b, "dc_test_session_sample");
    REQUIRE (contentHash (f) != p.getSampleHash());
    {
        DaftChunkProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        q.waitForAnalysis();
        REQUIRE (q.getSample() != nullptr);
        CHECK (q.getSample()->audio.getNumSamples() == len);
        CHECK (q.getSample()->audio.getSample (0, len / 3) == probe);
        CHECK (q.getSample()->name == "dc_test_session_sample"); // (its own name, not the copy's)
        CHECK (q.getBpm() == Catch::Approx (120.0).margin (0.05));
        CHECK (q.getStatus().isEmpty());
        // saved again: still the same copy
        juce::MemoryBlock again;
        q.getStateInformation (again);
        DaftChunkProcessor r;
        r.setStateInformation (again.getData(), (int) again.getSize());
        r.waitForAnalysis();
        REQUIRE (r.getSample() != nullptr);
        CHECK (r.getSample()->audio.getSample (0, len / 3) == probe);
    }

    // the copy deleted too: the file as it is now, and it says so
    copy.deleteFile();
    {
        DaftChunkProcessor q;
        q.setStateInformation (state.getData(), (int) state.getSize());
        q.waitForAnalysis();
        REQUIRE (q.getSample() != nullptr);
        CHECK (q.getStatus().startsWith (gk::tr ("Ce fichier a chang\xc3\xa9 depuis l'enregistrement de la session", "This file changed since the session was saved")));
        CHECK (q.getBpm() == Catch::Approx (96.0).margin (0.05));
    }
    f.deleteFile();
}

TEST_CASE ("DC P10 a session saved before the copies: the file reloaded as before, then kept; one copy per sound", "[dc][plugin][state]")
{
    const auto a = dctest::drumLoop (110.0, 4, 0, 5u);
    const auto f = writeWav (a, "dc_test_old_session");
    // an old session: only the path
    juce::ValueTree old ("state");
    {
        DaftChunkProcessor p;
        p.loadFile (f);
        p.waitForAnalysis();
        juce::MemoryBlock state;
        p.getStateInformation (state);
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        REQUIRE (xml != nullptr);
        auto tree = juce::ValueTree::fromXml (*xml);
        std::function<void (juce::ValueTree)> strip = [&] (juce::ValueTree t)
        {
            t.removeProperty ("sampleHash", nullptr);
            t.removeProperty ("sampleCopy", nullptr);
            for (auto child : t)
                strip (child);
        };
        strip (tree);
        juce::File (p.getSampleCopy()).deleteFile();
        juce::MemoryBlock oldState;
        juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), oldState);
        DaftChunkProcessor q;
        q.setStateInformation (oldState.getData(), (int) oldState.getSize());
        q.waitForAnalysis();
        REQUIRE (q.getSample() != nullptr);
        CHECK (q.getStatus().isEmpty());
        CHECK (juce::File (q.getSampleCopy()).existsAsFile()); // kept from now on
    }
    // the same sound loaded twice: one copy
    const auto before = sampleLibrary().getNumberOfChildFiles (juce::File::findFiles);
    DaftChunkProcessor p;
    p.loadFile (f);
    p.waitForAnalysis();
    CHECK (sampleLibrary().getNumberOfChildFiles (juce::File::findFiles) == before);
    // a copy loaded: not copied again
    DaftChunkProcessor q;
    q.loadFile (juce::File (p.getSampleCopy()));
    q.waitForAnalysis();
    CHECK (q.getSampleCopy() == p.getSampleCopy());
    CHECK (sampleLibrary().getNumberOfChildFiles (juce::File::findFiles) == before);
    f.deleteFile();
}

namespace
{
/** A session's saved properties (the extra state's), by name. */
juce::ValueTree stateTree (DaftChunkProcessor& p)
{
    juce::MemoryBlock state;
    p.getStateInformation (state);
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    return juce::ValueTree::fromXml (*xml);
}

juce::var savedProperty (const juce::ValueTree& t, const juce::Identifier& name)
{
    if (t.hasProperty (name))
        return t.getProperty (name);
    for (auto child : t)
        if (auto v = savedProperty (child, name); ! v.isVoid())
            return v;
    return {};
}

void restore (DaftChunkProcessor& p, const juce::ValueTree& tree)
{
    juce::MemoryBlock block;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), block);
    p.setStateInformation (block.getData(), (int) block.getSize());
}
} // namespace

TEST_CASE ("DC P11 a session without its sample: the one loaded before is gone (not heard, not saved), the session's cuts and loops kept for it", "[dc][plugin][state]")
{
    const auto a = dctest::drumLoop (124.0, 2, 0, 41u), b = dctest::drumLoop (100.0, 2, 1, 42u);
    const auto fa = writeWav (a, "dc_test_missing_a");
    // the session: sample A, hand cuts, a slice's settings, a loop
    juce::ValueTree saved;
    {
        DaftChunkProcessor p;
        p.loadFile (fa);
        p.waitForAnalysis();
        REQUIRE (p.getSample() != nullptr);
        p.moveCut (2, p.getKit()->slices[2].start + 700);
        SliceParams sp;
        sp.pitch = 7.0f;
        p.setSliceParams (1, sp);
        REQUIRE (p.rollDice() >= 0);
        saved = stateTree (p);
        juce::File (p.getSampleCopy()).deleteFile(); // (the copy gone too)
    }
    // the file gone
    const auto moved = fa.getSiblingFile ("dc_test_missing_a_moved.wav");
    moved.deleteFile();
    REQUIRE (fa.moveFileTo (moved));

    // a Daft Chunk playing sample B, a loop on it, then the session restored
    auto p = std::make_unique<DaftChunkProcessor>();
    p->prepareToPlay (sr, 512);
    p->loadFile (writeWav (b, "dc_test_missing_b"));
    p->waitForAnalysis();
    REQUIRE (p->rollDice() >= 0);
    if (p->getPlayingIdea() < 0)
        p->togglePlay (p->getSelectedIdea());
    REQUIRE (p->getPlayingIdea() >= 0);
    restore (*p, saved);
    p->waitForAnalysis();
    CHECK (p->getSample() == nullptr); // (B was still loaded, its loops on it)
    CHECK (p->getKit() == nullptr);
    CHECK (p->getPlayingIdea() < 0);
    CHECK (p->isSampleMissing());
    CHECK (p->getStatus().startsWith (gk::tr ("Fichier introuvable", "File not found")));
    {
        // nothing heard
        juce::AudioBuffer<float> blk (2, 512);
        blk.clear();
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 127), 0);
        p->processBlock (blk, midi);
        CHECK (blk.getMagnitude (0, 512) == 0.0f);
    }
    // saved again: the session as it was (its sample, cuts, slice settings, loops)
    const auto again = stateTree (*p);
    for (const char* name : { "samplePath", "sampleHash", "userCuts", "sampleLength", "sliceParams", "ideas" })
    {
        INFO (name);
        CHECK (savedProperty (again, name).toString() == savedProperty (saved, name).toString());
    }

    // "Locate...": the moved file, the session's cuts and settings back on it
    p->locateFile (moved);
    p->waitForAnalysis();
    REQUIRE (p->getSample() != nullptr);
    CHECK_FALSE (p->isSampleMissing());
    CHECK (p->getStatus().isEmpty());
    CHECK (p->hasUserCuts());
    CHECK (savedProperty (stateTree (*p), "userCuts").toString() == savedProperty (saved, "userCuts").toString());
    CHECK (p->getSliceParams (1).pitch == Catch::Approx (7.0f));
    CHECK (p->getIdea (p->getSelectedIdea()).used);

    // located on a file of another length: sliced afresh
    {
        auto q = std::make_unique<DaftChunkProcessor>();
        restore (*q, saved);
        REQUIRE (q->isSampleMissing());
        q->locateFile (writeWav (b, "dc_test_missing_b"));
        q->waitForAnalysis();
        REQUIRE (q->getSample() != nullptr);
        CHECK_FALSE (q->hasUserCuts());
        CHECK (q->getSliceParams (1).isDefault());
    }

    // a session with no sample at all: none either (not the one loaded before)
    {
        DaftChunkProcessor empty;
        const auto none = stateTree (empty);
        auto q = std::make_unique<DaftChunkProcessor>();
        q->loadFile (writeWav (b, "dc_test_missing_b"));
        q->waitForAnalysis();
        REQUIRE (q->getSample() != nullptr);
        restore (*q, none);
        q->waitForAnalysis();
        CHECK (q->getSample() == nullptr);
        CHECK_FALSE (q->isSampleMissing());
        // a sample still being analysed when the session comes: dropped
        q->loadFile (writeWav (b, "dc_test_missing_b"));
        restore (*q, none);
        q->waitForAnalysis();
        CHECK (q->getSample() == nullptr);
        CHECK (q->getKit() == nullptr);
    }
    moved.deleteFile();
    fa.getSiblingFile ("dc_test_missing_b.wav").deleteFile();
}

TEST_CASE ("DC P12 a sample given as audio (not a file) forgets the last sample's locked slices, as a file does", "[dc][plugin]")
{
    auto p = loaded (dctest::drumLoop (120.0, 2, 0, 51u));
    p->toggleLock (2);
    REQUIRE (p->isLocked (2));
    p->loadAudio (toBuffer (dctest::drumLoop (110.0, 2, 1, 52u)), sr, "other");
    p->waitForAnalysis();
    REQUIRE (p->getSample() != nullptr);
    CHECK_FALSE (p->isLocked (2));
}

TEST_CASE ("DC P13 Collect sample: a copy of the sound the session plays, into a folder (once); audio without a file written as a WAV", "[dc][plugin]")
{
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("gk_dc_collect_" + juce::String (juce::Random::getSystemRandom().nextInt (1 << 30)));
    const auto x = dctest::drumLoop (122.0, 2, 0, 61u);
    const auto f = writeWav (x, "dc_test_collect");
    {
        DaftChunkProcessor p;
        juce::String error;
        CHECK (p.collectSample (folder, error) == juce::File()); // nothing loaded
        CHECK (error.isNotEmpty());
        p.loadFile (f);
        p.waitForAnalysis();
        REQUIRE (p.getSample() != nullptr);
        const auto written = p.collectSample (folder, error);
        REQUIRE (written.existsAsFile());
        CHECK (written.getParentDirectory() == folder);
        CHECK (written.getFileName() == "dc_test_collect.wav");
        CHECK (contentHash (written) == p.getSampleHash());
        // again: the same file, not a second one
        CHECK (p.collectSample (folder, error) == written);
        CHECK (folder.getNumberOfChildFiles (juce::File::findFiles) == 1);
        // the original replaced since: still the session's sound (Daft Chunk's copy)
        writeWav (dctest::drumLoop (90.0, 2, 2, 62u), "dc_test_collect");
        const auto second = p.collectSample (folder, error);
        CHECK (second == written);
    }
    {
        auto p = loaded (x); // (audio, no file)
        juce::String error;
        const auto written = p->collectSample (folder, error);
        REQUIRE (written.existsAsFile());
        CHECK (written.getFileName() == "loop.wav");
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (written));
        REQUIRE (reader != nullptr);
        CHECK ((int) reader->lengthInSamples == (int) x.size());
        CHECK (reader->sampleRate == Catch::Approx (sr));
    }
    folder.deleteRecursively();
    f.deleteFile();
}

TEST_CASE ("DC T4 offline (a bounce): the analysis and the TEMPO stretch done before the block, right after a load or a tempo change; in real time the timer does it", "[dc][plugin][sync]")
{
    FixedPlayHead ph;
    ph.bpm = 126.0;
    auto p = toneAt120 (ph); // (offline: its first block already)
    // stretched at once, no waiting for the timer (it never ran here)
    REQUIRE (p->getKit()->stretched != nullptr);
    CHECK (p->getKit()->timeScale == Catch::Approx (120.0 / 126.0).epsilon (0.001));
    // the host's tempo changes: the very next block plays the new stretch
    ph.bpm = 100.0;
    const int beat = (int) (sr * 60.0 / 100.0);
    const auto out = playEvents (*p, { { 0, 37, true } }, beat + 4000);
    CHECK (p->getKit()->timeScale == Catch::Approx (1.2).epsilon (0.001));
    CHECK (std::abs (soundingLength (out) - beat) < 300); // a beat at 100
    {
        // exactly what waiting for the stretch gives (the old way: the timer, then play)
        FixedPlayHead ph100;
        ph100.bpm = 100.0;
        auto ref = toneAt120 (ph100);
        ref->stretchNow();
        const auto expected = playEvents (*ref, { { 0, 37, true } }, beat + 4000);
        float worst = 0.0f;
        for (int i = 0; i < out.getNumSamples(); ++i)
            worst = std::max (worst, std::abs (out.getSample (0, i) - expected.getSample (0, i)));
        INFO ("largest difference " << worst);
        CHECK (worst < 1.0e-4f);
    }

    // a sample loaded, then rendered at once: analysed and stretched first
    {
        std::vector<float> x ((size_t) (2.0 * sr));
        for (size_t i = 0; i < x.size(); ++i)
            x[i] = 0.4f * (float) (2.0 * std::fmod (220.0 * (double) i / sr, 1.0) - 1.0);
        auto q = std::make_unique<DaftChunkProcessor>();
        q->setNonRealtime (true);
        q->prepareToPlay (sr, 512);
        q->setPlayHead (&ph);
        q->loadAudio (toBuffer (x), sr, "tone");
        juce::AudioBuffer<float> blk (2, 256);
        juce::MidiBuffer midi;
        q->processBlock (blk, midi);
        REQUIRE (q->getSample() != nullptr);
        REQUIRE (q->getKit() != nullptr);
        CHECK_FALSE (q->isAnalysing());
        if (std::abs (q->getBpm() / 100.0 - 1.0) > 0.001)
        {
            REQUIRE (q->getKit()->stretched != nullptr);
            CHECK (q->getKit()->timeScale == Catch::Approx (juce::jlimit (0.25, 4.0, q->getBpm() / 100.0)).epsilon (0.001));
        }
        q->setPlayHead (nullptr);
    }

    // in real time nothing waits on the audio thread: the timer stretches later
    p->setNonRealtime (false);
    ph.bpm = 130.0;
    {
        juce::AudioBuffer<float> blk (2, 256);
        juce::MidiBuffer midi;
        p->processBlock (blk, midi);
    }
    CHECK (p->getKit()->timeScale == Catch::Approx (1.2).epsilon (0.001)); // (still the last one)
    p->stretchNow();
    CHECK (p->getKit()->timeScale == Catch::Approx (120.0 / 130.0).epsilon (0.001));
}
