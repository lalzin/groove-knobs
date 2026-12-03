// HANDS UP - step 1: the roll engine (RAMP / FIXED / FREE) with the built-in
// snare, its timing on the host's grid, velocity, the WAV render.

#include "HandsUpBounce.h"
#include <catch2/catch_test_macros.hpp>
#include <cmath>

using hu::HandsUpDsp;
using hu::HandsUpProcessor;

// --- allocation counter (only counts while `countAllocations` is set, on this thread)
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
constexpr double sr = 48000.0;
using D = HandsUpDsp;

void set (juce::RangedAudioParameter& p, float plain) { p.setValueNotifyingHost (p.convertTo0to1 (plain)); }

struct Rig
{
    HandsUpProcessor proc;
    std::vector<D::HitRecord> hits;
    juce::AudioBuffer<float> out;

    Rig() { hits.reserve (20000); }

    Rig& choice (D::Choice c, int v)
    {
        set (proc.getChoice (c), (float) v);
        return *this;
    }
    Rig& knob (D::Knob k, float v)
    {
        set (proc.getKnob (k), v);
        return *this;
    }
    Rig& hype (float v)
    {
        set (proc.getHypeParameter(), v);
        return *this;
    }

    /** Plays `seq` (time stamps in samples) for `numSamples`; hits in `hits`. */
    void play (const juce::MidiMessageSequence& seq, int numSamples, double bpm = 124.0, bool playing = true)
    {
        proc.getHandsUpDsp().hitLog = &hits;
        gk::MidiRenderer::Options opt;
        opt.bpm = bpm;
        opt.transportPlaying = playing;
        out = gk::MidiRenderer::render (proc, seq, numSamples, sr, opt);
        proc.getHandsUpDsp().hitLog = nullptr;
    }

    /** A build note (C1) from `onSample` held `heldSamples`, then `after` more samples. */
    void hold (double onSample, double heldSamples, double after = 0.0, double bpm = 124.0, bool playing = true, int note = D::firstBuildNote)
    {
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 100), onSample);
        seq.addEvent (juce::MidiMessage::noteOff (1, note), onSample + heldSamples);
        play (seq, (int) std::ceil (onSample + heldSamples + after), bpm, playing);
    }
};

double samplesPerBeat (double bpm) { return 60.0 / bpm * sr; }
double barSamples (double bpm) { return 4.0 * samplesPerBeat (bpm); }

/** Largest distance (samples) of the hits from the grid of `div` beats. */
double worstGridError (const std::vector<D::HitRecord>& hits, double div, double bpm)
{
    double worst = 0.0;
    const double step = div * samplesPerBeat (bpm);
    for (const auto& h : hits)
    {
        const double k = std::round ((double) h.sample / step);
        worst = std::max (worst, std::abs ((double) h.sample - k * step));
    }
    return worst;
}
} // namespace

TEST_CASE ("HU 1 FIXED 1/16 at 124 BPM over 16 bars: every hit on the grid (< 1 ms)", "[hu][roll]")
{
    Rig r;
    r.choice (D::rollChoice, 1).choice (D::fixedDivChoice, 2);
    r.hold (0.0, 16 * barSamples (124.0), 0.5 * sr);
    REQUIRE (r.hits.size() == 16 * 16);
    const double step = 0.25 * samplesPerBeat (124.0);
    double worst = 0.0;
    for (size_t k = 0; k < r.hits.size(); ++k)
        worst = std::max (worst, std::abs ((double) r.hits[k].sample - (double) k * step));
    INFO ("worst " << worst << " samples");
    CHECK (worst <= 1.0);
    CHECK (worst < 0.001 * sr);
}

TEST_CASE ("HU 2 RAMP STEP over 8 bars: 1/4, 1/8, 1/16, 1/32, two bars each, on the grid", "[hu][roll]")
{
    Rig r; // defaults: RAMP STEP, AUTO RISE 8 bars, top 1/32
    r.hold (0.0, 8 * barSamples (124.0), 0.5 * sr);
    REQUIRE (r.hits.size() == 8 + 16 + 32 + 64);
    CHECK (worstGridError (r.hits, 1.0 / 8.0, 124.0) <= 1.0);
    // per pair of bars, the number of hits and their interval
    const int expected[] = { 8, 16, 32, 64 };
    for (int stage = 0; stage < 4; ++stage)
    {
        int n = 0;
        for (const auto& h : r.hits)
        {
            const double bar = (double) h.sample / barSamples (124.0);
            if (bar >= stage * 2 - 2.0e-5 && bar < stage * 2 + 2 - 2.0e-5) // (a hit may round to the sample before its bar line)
                ++n;
        }
        INFO ("stage " << stage);
        CHECK (n == expected[stage]);
    }
}

TEST_CASE ("HU 3 RAMP to 1/64 on a one-bar build: the steps fall on the beats", "[hu][roll]")
{
    Rig r;
    r.choice (D::riseChoice, 1).choice (D::rampTopChoice, 1);
    r.hold (0.0, barSamples (128.0), 0.2 * sr, 128.0);
    // beat 1: 1/4, beat 2: 1/8, beat 3: 1/16, beat 4: 1/32 (1/64 is reached at the end)
    CHECK (r.hits.size() == 1 + 2 + 4 + 8);
    CHECK (worstGridError (r.hits, 1.0 / 8.0, 128.0) <= 1.0);
}

TEST_CASE ("HU 4 RAMP SMOOTH: the interval shrinks from a beat to 1/32, then the roll is back on the grid", "[hu][roll]")
{
    Rig r;
    r.choice (D::rampStyleChoice, 1).choice (D::riseChoice, 3); // 4 bars
    r.hold (0.0, 5 * barSamples (124.0), 0.2 * sr);              // one more bar at the top
    REQUIRE (r.hits.size() > 40);
    const double spb = samplesPerBeat (124.0);
    // first interval about a beat, the intervals never grow (rounding apart)
    // while it speeds up; back on the grid, the first gap is half to one and
    // a half 1/32 (no flam)
    CHECK (std::abs ((double) (r.hits[1].sample - r.hits[0].sample) / spb - 1.0) < 0.1);
    const double end = 4.0 * barSamples (124.0), top = spb / 8.0;
    for (size_t i = 2; i < r.hits.size(); ++i)
    {
        const double gap = (double) (r.hits[i].sample - r.hits[i - 1].sample);
        if ((double) r.hits[i].sample < end)
            CHECK (gap <= (double) (r.hits[i - 1].sample - r.hits[i - 2].sample) + 2.0);
        else
        {
            CHECK (gap >= 0.5 * top - 1.0);
            CHECK (gap <= 1.5 * top + 1.0);
        }
    }
    // the last bar: 1/32 on the grid
    std::vector<D::HitRecord> last;
    for (const auto& h : r.hits)
        if ((double) h.sample > 4.05 * barSamples (124.0))
            last.push_back (h);
    REQUIRE (last.size() >= 30);
    CHECK (worstGridError (last, 1.0 / 8.0, 124.0) <= 1.0);
}

TEST_CASE ("HU 5 FIXED: triplet, dotted and 1/128 intervals", "[hu][roll]")
{
    const double spb = samplesPerBeat (124.0);
    struct Case
    {
        int division, feel;
        double beats;
    };
    for (const auto& c : { Case { 1, 1, 1.0 / 3.0 }, Case { 1, 2, 0.75 }, Case { 5, 0, 1.0 / 32.0 }, Case { 0, 0, 1.0 } })
    {
        INFO ("division " << c.division << " feel " << c.feel);
        Rig r;
        r.choice (D::rollChoice, 1).choice (D::fixedDivChoice, c.division).choice (D::feelChoice, c.feel);
        r.hold (0.0, 2 * barSamples (124.0), 0.2 * sr);
        REQUIRE (r.hits.size() >= 3);
        CHECK ((int) r.hits.size() == (int) std::ceil (8.0 / c.beats - 1.0e-9));
        for (size_t k = 0; k < r.hits.size(); ++k)
            CHECK (std::abs ((double) r.hits[k].sample - (double) k * c.beats * spb) <= 1.0);
    }
}

TEST_CASE ("HU 6 SWING 66 %: every second sixteenth a third of the interval late", "[hu][roll]")
{
    Rig r;
    r.choice (D::rollChoice, 1).choice (D::fixedDivChoice, 2).knob (D::swingKnob, 2.0f / 3.0f);
    r.hold (0.0, barSamples (124.0), 0.2 * sr);
    REQUIRE (r.hits.size() == 16);
    const double step = 0.25 * samplesPerBeat (124.0);
    for (size_t k = 0; k < r.hits.size(); ++k)
    {
        const double expected = (double) k * step + (k % 2 == 1 ? step / 3.0 : 0.0);
        CHECK (std::abs ((double) r.hits[k].sample - expected) <= 1.0);
    }
}

TEST_CASE ("HU 7 FREE 32 Hz: a hit every 1/32 s from the note, whatever the tempo", "[hu][roll]")
{
    Rig r;
    r.choice (D::rollChoice, 2).knob (D::freeRateKnob, 32.0f);
    r.hold (1000.0, sr, 0.2 * sr);
    REQUIRE (r.hits.size() == 32);
    CHECK (r.hits[0].sample == 1000);
    for (size_t k = 1; k < r.hits.size(); ++k)
        CHECK (std::abs ((double) (r.hits[k].sample - r.hits[k - 1].sample) - sr / 32.0) <= 1.0);
}

TEST_CASE ("HU 8 velocity rises from 40 % to 100 % with the build, human variation within +/-5 %", "[hu][roll]")
{
    SECTION ("human 0: exactly the build")
    {
        Rig r;
        r.knob (D::humanKnob, 0.0f).choice (D::riseChoice, 3); // 4 bars
        r.hold (0.0, 5 * barSamples (124.0), 0.2 * sr);
        REQUIRE (! r.hits.empty());
        CHECK (std::abs (r.hits.front().velocity - 0.4f) < 0.001f);
        CHECK (std::abs (r.hits.back().velocity - 1.0f) < 0.001f);
        for (size_t i = 1; i < r.hits.size(); ++i)
            CHECK (r.hits[i].velocity >= r.hits[i - 1].velocity - 1.0e-6f);
    }
    SECTION ("human 5 %")
    {
        Rig r;
        r.choice (D::riseChoice, 3);
        r.hold (0.0, 4 * barSamples (124.0), 0.2 * sr);
        const double total = 16.0 * samplesPerBeat (124.0);
        double maxDev = 0.0;
        for (const auto& h : r.hits)
        {
            const double base = 0.4 + 0.6 * std::min (1.0, (double) h.sample / total);
            maxDev = std::max (maxDev, std::abs (h.velocity / base - 1.0));
        }
        CHECK (maxDev <= 0.0501);
        CHECK (maxDev > 0.02); // it does vary
    }
}

TEST_CASE ("HU 9 transport stopped: the grid starts at the note", "[hu][roll]")
{
    Rig r;
    r.choice (D::rollChoice, 1).choice (D::fixedDivChoice, 0); // 1/4
    r.hold (1234.0, 4 * samplesPerBeat (124.0) - 10.0, 0.2 * sr, 124.0, false);
    REQUIRE (r.hits.size() == 4);
    for (size_t k = 0; k < 4; ++k)
        CHECK (std::abs ((double) r.hits[k].sample - (1234.0 + (double) k * samplesPerBeat (124.0))) <= 1.0);
}

TEST_CASE ("HU 10 a note 20 ms late still plays its beat at once, then the grid; the release stops the roll; other notes do nothing", "[hu][roll]")
{
    const double spb = samplesPerBeat (124.0);
    {
        Rig r;
        r.choice (D::rollChoice, 1).choice (D::fixedDivChoice, 1); // 1/8
        const double late = spb + 0.020 * sr;
        r.hold (late, 2.0 * spb, sr);
        REQUIRE (r.hits.size() >= 3);
        CHECK (std::abs ((double) r.hits[0].sample - late) <= 1.0);           // at once
        CHECK (std::abs ((double) r.hits[1].sample - 1.5 * spb) <= 1.0);      // then the grid
        CHECK ((double) r.hits.back().sample < late + 2.0 * spb);             // nothing after the release
        CHECK (r.hits.size() == 5);                                           // 1 (late), 1.5, 2, 2.5, 3 (the release is 20 ms after)
    }
    {
        Rig r;
        r.hold (0.0, 2.0 * spb, 0.2 * sr, 124.0, true, 60); // C3: not a build note
        CHECK (r.hits.empty());
        CHECK (r.out.getMagnitude (0, r.out.getNumSamples()) < 1.0e-9f);
    }
}

TEST_CASE ("HU 11 AUTO RISE off: HYPE sets the RAMP step", "[hu][roll]")
{
    for (const auto& [hype, div] : { std::pair { 0.0f, 1.0 }, std::pair { 0.3f, 0.5 }, std::pair { 0.6f, 0.25 }, std::pair { 1.0f, 0.125 } })
    {
        INFO ("hype " << hype);
        Rig r;
        r.choice (D::riseChoice, 0).hype (hype);
        r.hold (0.0, barSamples (124.0), 0.2 * sr);
        CHECK ((int) r.hits.size() == (int) std::lround (4.0 / div));
        CHECK (worstGridError (r.hits, div, 124.0) <= 1.0);
    }
}

TEST_CASE ("HU 12 no allocation in processBlock during a build", "[hu][rt]")
{
    HandsUpProcessor proc;
    set (proc.getChoice (D::rampTopChoice), 1.0f);
    juce::AudioProcessor::BusesLayout layout;
    layout.outputBuses.add (juce::AudioChannelSet::stereo());
    proc.setBusesLayout (layout);
    proc.prepareToPlay (sr, 512);
    gk::OfflinePlayHead ph;
    ph.bpm = 124.0;
    ph.sampleRate = sr;
    proc.setPlayHead (&ph);
    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer midi;
    midi.ensureSize (256);
    allocations = 0;
    for (int i = 0; i < 2000; ++i) // ~21 s: the whole 8-bar build and more
    {
        midi.clear();
        if (i == 3)
            midi.addEvent (juce::MidiMessage::noteOn (1, D::firstBuildNote, (juce::uint8) 100), 17);
        if (i == 1900)
            midi.addEvent (juce::MidiMessage::noteOff (1, D::firstBuildNote), 5);
        ph.samplePosition = (juce::int64) i * 512;
        countAllocations = true;
        proc.processBlock (b, midi);
        countAllocations = false;
    }
    proc.setPlayHead (nullptr);
    CHECK (allocations.load() == 0);
    CHECK (proc.getHandsUpDsp().telemetry.hits.load() > 100);
}

TEST_CASE ("HU 13 the WAV render: exactly N bars + the tail, the snare sounds and does not clip", "[hu][render]")
{
    for (int bars : { 2, 4, 8, 16 })
    {
        INFO (bars << " bars");
        HandsUpProcessor proc;
        const auto audio = hu::bounce::renderBuild (proc, bars, 124.0, sr, 1.0);
        CHECK (audio.getNumSamples() == (int) std::llround ((bars + 1) * barSamples (124.0)));
        CHECK (audio.getNumChannels() == 2);
        const float peak = audio.getMagnitude (0, audio.getNumSamples());
        CHECK (peak > 0.12f);
        CHECK (peak < 0.9f); // headroom: the safety clipper never works
    }
    HandsUpProcessor proc;
    const auto audio = hu::bounce::renderBuild (proc, 2, 124.0, sr, 1.0);
    const auto f = juce::File::createTempFile (".wav");
    REQUIRE (hu::bounce::writeWav (audio, sr, f));
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatReader> rd (wav.createReaderFor (f.createInputStream().release(), true));
    REQUIRE (rd != nullptr);
    CHECK (rd->bitsPerSample == 24);
    CHECK (rd->lengthInSamples == audio.getNumSamples());
    rd.reset();
    f.deleteFile();
}
