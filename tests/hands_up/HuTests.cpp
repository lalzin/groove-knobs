// HANDS UP: the roll engine (RAMP / FIXED / FREE / SEQ) and its timing on
// the host's grid, velocity, the drop (DROP ON BAR, GAP, no click), the
// DOWNLIFTER, the pads, CHOP, the presets, the state, the WAV render.

#include "HandsUpBounce.h"
#include "HypeMascot.h"
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <set>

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
    Rig& sw (D::Switch k, bool on)
    {
        set (proc.getSwitch (k), on ? 1.0f : 0.0f);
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

TEST_CASE ("HU 10 a note 20 ms late still plays its beat at once, then the grid; the release stops the roll; every key plays", "[hu][roll]")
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
    // the whole keyboard: C3 and up a build (and its drop), below a downlifter (no drop)
    for (int note : { 0, 30, 47, 59, 60, 61, 84, 127 })
    {
        INFO ("note " << note);
        Rig r;
        r.hold (0.0, 2.0 * spb, 0.2 * sr, 124.0, true, note);
        CHECK (! r.hits.empty());
        CHECK ((r.proc.getHandsUpDsp().telemetry.drops.load() == 1) == (note >= D::splitNote));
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
        CHECK (peak < 1.0f); // the safety clipper never works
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

namespace
{
/** Index of the first sample after `from` whose level goes over `thr`. */
int firstAbove (const juce::AudioBuffer<float>& b, int from, float thr)
{
    for (int i = from; i < b.getNumSamples(); ++i)
        for (int c = 0; c < b.getNumChannels(); ++c)
            if (std::abs (b.getSample (c, i)) > thr)
                return i;
    return -1;
}
float maxStep (const juce::AudioBuffer<float>& b, int from, int to)
{
    float m = 0.0f;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = juce::jmax (1, from); i < to; ++i)
            m = juce::jmax (m, std::abs (b.getSample (c, i) - b.getSample (c, i - 1)));
    return m;
}
} // namespace

TEST_CASE ("HU 14 DROP ON BAR: the drop falls exactly on the next beat 1, wherever the note ends", "[hu][drop]")
{
    const double bar = barSamples (124.0), spb = samplesPerBeat (124.0);
    for (double endBars : { 1.37, 2.02, 2.99, 3.5 })
    {
        for (int gap : { 0, 2, 3 })
        {
            INFO ("note ends at bar " << endBars << ", gap " << gap);
            Rig r;
            r.sw (D::dropOnBarSwitch, true).choice (D::gapChoice, gap).choice (D::impactChoice, 0);
            r.hold (0.0, endBars * bar, 1.5 * bar);
            const auto& t = r.proc.getHandsUpDsp().telemetry;
            const double expected = std::ceil (endBars) * bar;
            REQUIRE (t.drops.load() == 1);
            CHECK (std::abs ((double) t.lastDropSample.load() - expected) <= 1.0);
            // the cut: a gap before the drop (or the release, if later)
            const double cut = std::max (endBars * bar, expected - D::gapBeatsFor (gap) * spb);
            CHECK (std::abs ((double) t.lastCutSample.load() - cut) <= 1.0);
            // no hit after the cut
            for (const auto& h : r.hits)
                CHECK ((double) h.sample <= cut + 1.0);
        }
    }
    // released 10 ms after a bar line: that bar line was meant, the drop is now
    Rig r;
    r.sw (D::dropOnBarSwitch, true);
    const double late = 2.0 * bar + 0.010 * sr;
    r.hold (0.0, late, bar);
    CHECK (std::abs ((double) r.proc.getHandsUpDsp().telemetry.lastDropSample.load() - late) <= 1.0);
}

TEST_CASE ("HU 15 GAP: complete silence between the cut and the drop (tails too), sound again after", "[hu][drop]")
{
    const double bar = barSamples (124.0), spb = samplesPerBeat (124.0);
    Rig r;
    r.choice (D::gapChoice, 3).choice (D::impactChoice, 1).hype (1.0f); // 1/4 note of gap, crash on the drop
    r.hold (0.0, 2.0 * bar, bar);
    const auto& t = r.proc.getHandsUpDsp().telemetry;
    const auto cut = (int) t.lastCutSample.load(), drop = (int) t.lastDropSample.load();
    CHECK (std::abs (cut - 2.0 * bar) <= 1.0);
    CHECK (std::abs (drop - (2.0 * bar + spb)) <= 1.0);
    const int ramp = (int) (0.005 * sr) + 2;
    CHECK (r.out.getMagnitude (cut + ramp, drop - cut - ramp) < 1.0e-6f);
    // the crash comes on the drop
    const int back = firstAbove (r.out, cut + ramp, 0.01f);
    CHECK (back >= drop);
    CHECK (back < drop + (int) (0.003 * sr));
    // with "tails kept", the reverb rings through the gap
    Rig k;
    k.choice (D::gapChoice, 3).sw (D::keepTailsSwitch, true).hype (1.0f);
    k.hold (0.0, 2.0 * bar, bar);
    CHECK (k.out.getMagnitude (cut + ramp, drop - cut - ramp) > 1.0e-3f);
}

TEST_CASE ("HU 16 no click at the release nor in the gap: the cut is a 5 ms ramp", "[hu][drop]")
{
    const double bar = barSamples (124.0);
    for (int gap : { 0, 1, 3 })
    {
        INFO ("gap " << gap);
        Rig r;
        // FREE at 64 Hz, everything up: the densest signal at the cut
        r.choice (D::rollChoice, 2).knob (D::freeRateKnob, 64.0f).choice (D::gapChoice, gap).choice (D::impactChoice, 0).hype (1.0f);
        r.hold (0.0, 1.5 * bar, bar);
        const auto cut = (int) r.proc.getHandsUpDsp().telemetry.lastCutSample.load();
        const int ms = (int) (0.001 * sr);
        const float before = maxStep (r.out, cut - 100 * ms, cut);
        const float at = maxStep (r.out, cut, cut + 8 * ms);
        CHECK (before > 0.0f);
        CHECK (at <= before * 1.05f);
        // the level falls to the tails within the ramp
        if (gap > 0)
            CHECK (r.out.getMagnitude (cut + 6 * ms, 2 * ms) < 1.0e-6f);
    }
}

TEST_CASE ("HU 17 DOWNLIFTER (C2): the roll slows down, the effects go down, no drop", "[hu][down]")
{
    const double bar = barSamples (124.0), spb = samplesPerBeat (124.0);
    Rig r;
    r.choice (D::downLengthChoice, 1); // 2 bars
    r.hold (0.0, 3.0 * bar, bar, 124.0, true, D::firstDownNote);
    REQUIRE (r.hits.size() > 10);
    // 1/32 first (two bars, four stages: half a bar each), 1/4 at the end
    CHECK (std::abs ((double) (r.hits[1].sample - r.hits[0].sample) - spb / 8.0) <= 1.0);
    std::vector<double> gaps;
    for (size_t i = 1; i < r.hits.size(); ++i)
        gaps.push_back ((double) (r.hits[i].sample - r.hits[i - 1].sample));
    for (size_t i = 1; i < gaps.size(); ++i)
        CHECK (gaps[i] >= gaps[i - 1] - 1.0);
    CHECK (std::abs (gaps.back() - spb) <= 1.0);
    // velocity goes down
    CHECK (r.hits.back().velocity < r.hits.front().velocity);
    // it stops at its end (2 bars) though the note is held
    CHECK ((double) r.hits.back().sample < 2.0 * bar);
    CHECK (r.proc.getHandsUpDsp().telemetry.drops.load() == 0);
}

TEST_CASE ("HU 18 the sequencer: its steps and velocities replace RAMP, rests are silent", "[hu][seq]")
{
    Rig r;
    auto& dsp = r.proc.getHandsUpDsp();
    for (int s = 0; s < 16; ++s)
        dsp.setStep (1, s, s % 4 == 0 ? 1.0f : (s % 4 == 2 ? 0.5f : 0.0f));
    r.sw (D::seqSwitch, true).choice (D::seqPatternChoice, 1).choice (D::fixedDivChoice, 2).knob (D::humanKnob, 0.0f);
    r.hold (0.0, 2.0 * barSamples (124.0), 0.2 * sr);
    REQUIRE (r.hits.size() == 16); // 8 per bar
    const double step = samplesPerBeat (124.0) / 4.0;
    for (size_t k = 0; k < r.hits.size(); ++k)
    {
        const auto idx = (long long) std::llround ((double) r.hits[k].sample / step);
        CHECK (std::abs ((double) r.hits[k].sample - (double) idx * step) <= 1.0);
        CHECK (idx % 2 == 0);
        if (k + 1 < r.hits.size() && idx % 4 == 0 && (idx + 2) % 4 == 2)
            CHECK (r.hits[k + 1].velocity < r.hits[k].velocity); // the 0.5 step after a full one
    }
    juce::Random rng (7);
    dsp.randomisePattern (2, rng);
    CHECK (dsp.getStep (2, 0) > 0.8f); // the downbeat always plays
}

TEST_CASE ("HU 23 the step generator: every style plays its downbeat, each its own shape", "[hu][seq]")
{
    HandsUpDsp dsp;
    juce::Random rng (11);
    for (int style = 0; style < HandsUpDsp::numGenStyles; ++style)
        for (int run = 0; run < 20; ++run)
        {
            INFO ("style " << style << " run " << run);
            dsp.generatePattern (3, style, rng);
            int on = 0;
            for (int s = 0; s < 16; ++s)
            {
                const float v = dsp.getStep (3, s);
                CHECK (v >= 0.0f);
                CHECK (v <= 1.0f);
                on += v > 0.0f ? 1 : 0;
            }
            CHECK (dsp.getStep (3, 0) > 0.0f);
            CHECK (on >= 3);
            if (style == HandsUpDsp::genFour)
                for (int s = 0; s < 16; s += 4)
                    CHECK (dsp.getStep (3, s) >= 0.9f);
            if (style == HandsUpDsp::genCrescendo)
            {
                CHECK (on == 16);
                CHECK (dsp.getStep (3, 15) > dsp.getStep (3, 1));
            }
        }
    dsp.fillPattern (3, false);
    for (int s = 0; s < 16; ++s)
        CHECK (juce::exactlyEqual (dsp.getStep (3, s), 0.0f));
    dsp.fillPattern (3, true);
    CHECK (juce::exactlyEqual (dsp.getStep (3, 7), 1.0f));
}

TEST_CASE ("HU 19 the pads: any key plays the pads switched on", "[hu][pads]")
{
    for (int note : { 62, 72, 37 })
    {
        INFO ("note " << note);
        Rig r;
        r.sw ((D::Switch) (D::firstPadSwitch + 1), true); // SNARE + CLAP
        r.hold (0.0, samplesPerBeat (124.0) * 2.0, 0.2 * sr, 124.0, true, note);
        REQUIRE (! r.hits.empty());
        CHECK (r.hits.front().pads == 3);
        auto& t = r.proc.getHandsUpDsp().telemetry;
        for (int p = 0; p < 3; ++p)
            CHECK ((t.padHits[(size_t) p].load() > 0) == (p < 2));
    }
    // two notes held: one build, the drop waits for the last one
    Rig r;
    juce::MidiMessageSequence seq;
    const double spb = samplesPerBeat (124.0);
    seq.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0.0);
    seq.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100), spb);
    seq.addEvent (juce::MidiMessage::noteOff (1, 64), 2.0 * spb);
    seq.addEvent (juce::MidiMessage::noteOff (1, 67), 3.0 * spb);
    r.play (seq, (int) (5.0 * spb));
    CHECK (r.hits.back().pads == 1);
    CHECK (std::abs ((double) r.proc.getHandsUpDsp().telemetry.lastDropSample.load() - 3.0 * spb) <= 1.0);
}

TEST_CASE ("HU 20 a dropped sample plays on its pad; CHOP takes the strongest transient", "[hu][pads]")
{
    // a quiet hum with one snap at 1.3 s
    std::vector<float> song ((size_t) (3.0 * sr));
    for (size_t i = 0; i < song.size(); ++i)
        song[i] = 0.05f * (float) std::sin (2.0 * 3.14159265358979 * 110.0 * (double) i / sr);
    const auto snap = (size_t) (1.3 * sr);
    juce::Random rng (3);
    for (size_t i = 0; i < (size_t) (0.05 * sr); ++i)
        song[snap + i] += (rng.nextFloat() * 2.0f - 1.0f) * (float) std::exp (-(double) i / (0.01 * sr));
    const auto slice = HandsUpProcessor::chopSlice (song, sr, 0.25);
    CHECK (slice.size() == (size_t) (0.25 * sr));
    // the slice starts 2 ms before the snap (within a 5 ms window)
    float firstLoud = -1.0f;
    for (size_t i = 0; i < slice.size(); ++i)
        if (std::abs (slice[i]) > 0.2f)
        {
            firstLoud = (float) i / (float) sr;
            break;
        }
    CHECK (firstLoud >= 0.0f);
    CHECK (firstLoud < 0.008f);

    Rig r;
    r.proc.setSample (3, slice, sr, "snap");
    r.sw (D::firstPadSwitch, false).sw ((D::Switch) (D::firstPadSwitch + 3), true).hype (0.0f).choice (D::riseChoice, 0);
    for (int sw = D::hpfSwitch; sw <= D::riserSwitch; ++sw)
        r.sw ((D::Switch) sw, false);
    r.hold (0.0, 2.0 * samplesPerBeat (124.0), 0.2 * sr);
    CHECK (r.proc.getHandsUpDsp().hasUserSample (3));
    CHECK (r.out.getMagnitude (0, r.out.getNumSamples()) > 0.1f);
    // the pad without a sample is silent
    Rig e;
    e.choice (D::impactChoice, 0).sw (D::firstPadSwitch, false).sw ((D::Switch) (D::firstPadSwitch + 3), true).hype (0.0f).choice (D::riseChoice, 0);
    for (int sw = D::hpfSwitch; sw <= D::riserSwitch; ++sw)
        e.sw ((D::Switch) sw, false);
    e.hold (0.0, 2.0 * samplesPerBeat (124.0), 0.2 * sr);
    CHECK (e.out.getMagnitude (0, e.out.getNumSamples()) < 1.0e-6f);
}

TEST_CASE ("HU 21 the state keeps the patterns and the samples; the 22 presets set their parameters", "[hu][state]")
{
    HandsUpProcessor a;
    a.getHandsUpDsp().setStep (2, 5, 0.25f);
    a.getHandsUpDsp().setChance (3, 7, 0.4f);
    std::vector<float> x (1000);
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = (float) std::sin ((double) i * 0.1) * 0.5f;
    a.setSample (1, x, 44100.0, "sine");
    juce::MemoryBlock mb;
    a.getStateInformation (mb);
    HandsUpProcessor b;
    b.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (std::abs (b.getHandsUpDsp().getStep (2, 5) - 0.25f) < 0.001f);
    CHECK (std::abs (b.getHandsUpDsp().getChance (3, 7) - 0.4f) < 0.001f);
    CHECK (b.getHandsUpDsp().getChance (3, 6) == 1.0f);
    CHECK (b.getSampleName (1) == "sine");
    CHECK (b.getHandsUpDsp().hasUserSample (1));

    HandsUpProcessor p;
    CHECK (p.getPresets().size() == 42);
    set (p.getKnob (D::volumeKnob), -6.0f);
    set (p.getPresetParameter(), 9.0f); // Robot Roll (the message thread: applied at once)
    CHECK (p.getChoice (D::rollChoice).getIndex() == 2);
    CHECK (std::abs (p.getKnob (D::freeRateKnob).convertFrom0to1 (p.getKnob (D::freeRateKnob).getValue()) - 32.0f) < 0.01f);
    CHECK (std::abs (p.getKnob (D::volumeKnob).convertFrom0to1 (p.getKnob (D::volumeKnob).getValue()) + 6.0f) < 0.01f); // the player's
    set (p.getPresetParameter(), 3.0f); // Clap Party
    CHECK (p.getChoice (D::rollChoice).getIndex() == 1);
    CHECK (p.getSwitch (D::firstPadSwitch).get()); // its off-beat line (since the lines)
    CHECK (p.getSwitch ((D::Switch) (D::firstPadSwitch + 1)).get());
}

TEST_CASE ("HU 22 RENDER: every preset, exactly N bars + the tail, the drop on bar N, no clipping", "[hu][render]")
{
    HandsUpProcessor proc;
    for (int i = 0; i < proc.getPresets().size(); ++i)
    {
        set (proc.getPresetParameter(), (float) i);
        INFO (proc.currentPresetName());
        HandsUpProcessor::RenderSettings rs;
        rs.bars = 2;
        rs.tailBars = 1.0;
        rs.bpm = 128.0;
        rs.sampleRate = sr;
        rs.downlifter = proc.getChoice (D::renderModeChoice).getIndex() == 1;
        const auto audio = proc.renderOffline (rs);
        CHECK (audio.getNumSamples() == (int) std::llround (3.0 * barSamples (128.0)));
        const float peak = audio.getMagnitude (0, audio.getNumSamples());
        CHECK (peak < 1.0f);
        CHECK (peak > 0.01f); // Chop Rise without a sample: the riser and the noise
    }
    CHECK (HandsUpProcessor::renderFileName ("Hey Hey Hey", 124.0, 8) == "HandsUp_Hey_Hey_Hey_124bpm_8bars.wav");
    CHECK (HandsUpProcessor::renderFileName ("Hands Up", 127.5, 4) == "HandsUp_Hands_Up_127.50bpm_4bars.wav");
    // the tail options
    for (int tail : { 0, 1, 2, 3 })
    {
        HandsUpProcessor::RenderSettings rs;
        rs.bars = 2;
        rs.tailBars = D::renderTailBarsFor (tail);
        rs.bpm = 124.0;
        rs.sampleRate = sr;
        CHECK (proc.renderOffline (rs).getNumSamples() == (int) std::llround ((2.0 + rs.tailBars) * barSamples (124.0)));
    }
}



TEST_CASE ("HU 24 Hype: the 32 poses of both sheets load, all the same size")
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto frames = hu::HypeMascot::loadFrames();
    REQUIRE (frames.size() == (size_t) hu::HypeMascot::numAllFrames);
    for (const auto& f : frames)
    {
        CHECK (f.getWidth() == frames.front().getWidth());
        CHECK (f.getHeight() == frames.front().getHeight());
    }
}

namespace
{
/** Upward zero crossings per second of the left channel over [from, from + len). */
double crossingsPerSecond (const juce::AudioBuffer<float>& b, int from, int len)
{
    const float* x = b.getReadPointer (0);
    int n = 0;
    for (int i = from + 1; i < from + len; ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f)
            ++n;
    return n / (len / sr);
}

double rms (const juce::AudioBuffer<float>& b, int from, int len)
{
    double e = 0.0;
    const float* x = b.getReadPointer (0);
    for (int i = from; i < from + len; ++i)
        e += (double) x[i] * x[i];
    return std::sqrt (e / juce::jmax (1, len));
}
} // namespace

TEST_CASE ("HU 25 the steps' chance: 0 % never plays, 100 % always, 50 % about half", "[hu][seq]")
{
    for (float c : { 0.0f, 0.5f, 1.0f })
    {
        Rig r;
        auto& dsp = r.proc.getHandsUpDsp();
        dsp.fillPattern (0, true);
        for (int s = 1; s < 16; ++s)
            dsp.setChance (0, s, c);
        r.sw (D::seqSwitch, true).choice (D::fixedDivChoice, 2).choice (D::riseChoice, 0);
        r.hold (0.0, 16.0 * barSamples (124.0) - 100.0, 0.1 * sr);
        INFO (c);
        const int n = (int) r.hits.size();
        if (c == 0.0f)
            CHECK (n == 16); // the downbeats only
        else if (c == 1.0f)
            CHECK (n == 256);
        else
        {
            CHECK (n > 16 + 90);
            CHECK (n < 16 + 150);
        }
    }
    // the generator gives some ghost notes a chance below 100 %, never the downbeat
    HandsUpProcessor p;
    juce::Random rng (11);
    int below = 0;
    for (int k = 0; k < 20; ++k)
    {
        p.getHandsUpDsp().generatePattern (0, D::genBroken, rng);
        CHECK (p.getHandsUpDsp().getChance (0, 0) == 1.0f);
        for (int s = 0; s < 16; ++s)
            below += p.getHandsUpDsp().getChance (0, s) < 1.0f ? 1 : 0;
    }
    CHECK (below > 0);
    p.getHandsUpDsp().fillPattern (0, false);
    for (int s = 0; s < 16; ++s)
        CHECK (p.getHandsUpDsp().getChance (0, s) == 1.0f);
}

TEST_CASE ("HU 26 LENGTH chains the patterns: 32 steps = the pattern then the next, 64 = all four", "[hu][seq]")
{
    for (int lengthIndex : { 0, 1, 2 })
    {
        Rig r;
        auto& dsp = r.proc.getHandsUpDsp();
        for (int a = 0; a < 4; ++a)
        {
            dsp.fillPattern (a, false);
            for (int k = 0; k <= a; ++k)
                dsp.setStep (a, k * 4, 1.0f); // pattern A: 1 hit, B: 2, C: 3, D: 4
        }
        r.sw (D::seqSwitch, true).choice (D::fixedDivChoice, 2).choice (D::riseChoice, 0).choice (D::seqPatternChoice, 1)
            .choice (D::seqLengthChoice, lengthIndex);
        r.hold (0.0, 4.0 * barSamples (124.0) - 100.0, 0.1 * sr);
        // four bars from B: 16 steps = B B B B; 32 = B C B C; 64 = B C D A
        const int expected[] { 2 + 2 + 2 + 2, 2 + 3 + 2 + 3, 2 + 3 + 4 + 1 };
        INFO (lengthIndex);
        CHECK ((int) r.hits.size() == expected[lengthIndex]);
        for (const auto& h : r.hits)
        {
            const double beats = (double) h.sample / samplesPerBeat (124.0);
            CHECK (std::abs (beats - std::round (beats)) * samplesPerBeat (124.0) <= 1.0); // on the beats
        }
    }
}

TEST_CASE ("HU 27 the riser's KEY: G sounds a fifth above C; NOTE follows the key played", "[hu][fx]")
{
    // k = 0: KEY C; 1: KEY G; 2: NOTE, C3 played; 3: NOTE, G3 played; 4: NOTE, C4 played (an octave up)
    double hz[5] {};
    for (int k = 0; k < 5; ++k)
    {
        Rig r;
        r.choice (D::riseChoice, 1).choice (D::riserKeyChoice, k == 0 ? 1 : (k == 1 ? 8 : 0))
            .knob (D::riserVoicesKnob, 1.0f).knob (D::riserDetuneKnob, 0.0f)
            .sw (D::firstPadSwitch, false).sw (D::noiseSwitch, false).sw (D::hpfSwitch, false).sw (D::reverbSwitch, false).sw (D::pitchSwitch, false);
        r.hold (0.0, barSamples (124.0), 0.0, 124.0, true, k == 3 ? 67 : (k == 4 ? 72 : 60));
        const int len = (int) (0.2 * barSamples (124.0));
        hz[k] = crossingsPerSecond (r.out, (int) (0.6 * barSamples (124.0)), len);
    }
    REQUIRE (hz[0] > 20.0);
    CHECK (std::abs (hz[1] / hz[0] - std::exp2 (7.0 / 12.0)) < 0.04);
    CHECK (std::abs (hz[2] / hz[0] - 1.0) < 0.03);
    CHECK (std::abs (hz[3] / hz[0] - std::exp2 (7.0 / 12.0)) < 0.04);
    CHECK (std::abs (hz[4] / hz[0] - 2.0) < 0.06);
}

TEST_CASE ("HU 33 the riser plays the key: octaves, a glide to a key added while holding, back to the one held", "[hu][fx]")
{
    // C3 held from 0; G3 pressed at 0.5 s, released at 1.0 s
    auto riserAt = [] (double seconds)
    {
        Rig r;
        r.choice (D::riserKeyChoice, 0);
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0.0);
        seq.addEvent (juce::MidiMessage::noteOn (1, 67, (juce::uint8) 100), 0.5 * sr);
        seq.addEvent (juce::MidiMessage::noteOff (1, 67), 1.0 * sr);
        seq.addEvent (juce::MidiMessage::noteOff (1, 60), 2.0 * sr);
        r.play (seq, (int) (seconds * sr));
        return (double) r.proc.getHandsUpDsp().telemetry.riserHz.load();
    };
    const double c3 = riserAt (0.4);
    const double octave = 16.3516 * std::exp2 (3.0);
    CHECK (std::abs (c3 / octave - 1.0) < 0.01);                          // C3 = OCTAVE's C
    const double gliding = riserAt (0.52), g3 = riserAt (0.9), back = riserAt (1.6);
    CHECK (gliding > c3 * 1.02);                                          // on its way...
    CHECK (gliding < c3 * std::exp2 (7.0 / 12.0) * 0.98);                 // ...not there yet
    CHECK (std::abs (g3 / c3 - std::exp2 (7.0 / 12.0)) < 0.01);           // G3
    CHECK (std::abs (back / c3 - 1.0) < 0.01);                            // back to C3, still held
    CHECK (D::riserSemisFor (72, 3) - D::riserSemisFor (60, 3) == 12.0);  // C4: an octave up
    CHECK (D::riserSemisFor (48, 3) == D::riserSemisFor (60, 3));         // the downlifter's C2 = OCTAVE too
    CHECK (D::riserSemisFor (36, 3) == D::riserSemisFor (60, 3) - 12.0);
}

TEST_CASE ("HU 34 pressure: channel pressure and the mod wheel push the build", "[hu][fx]")
{
    double build[3] {};
    for (int k = 0; k < 3; ++k)
    {
        Rig r;
        r.choice (D::riseChoice, 0).hype (0.1f);
        juce::MidiMessageSequence seq;
        seq.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0.0);
        if (k == 1)
            seq.addEvent (juce::MidiMessage::channelPressureChange (1, 127), 0.1 * sr);
        if (k == 2)
            seq.addEvent (juce::MidiMessage::controllerEvent (1, 1, 64), 0.1 * sr);
        r.play (seq, (int) (0.5 * sr));
        build[k] = r.proc.getHandsUpDsp().telemetry.build.load();
    }
    INFO (build[0] << " " << build[1] << " " << build[2]);
    CHECK (build[0] < 0.15);
    CHECK (build[1] > 0.97);                               // full pressure: the top
    CHECK (build[2] > build[0] + 0.3);                     // half the wheel: half the way up
    CHECK (build[2] < build[1]);
}

TEST_CASE ("HU 35 RELEASE FX: CUT is clean, ECHO repeats, BRAKE slows down then stops, SPIN plays back; the drop is at the release", "[hu][drop]")
{
    const double off = 2.0 * barSamples (124.0) + 0.37 * samplesPerBeat (124.0);
    const int beat = (int) samplesPerBeat (124.0);
    double early[4] {}, echoes[4] {}, late[4] {};
    for (int fx = 0; fx < 4; ++fx)
    {
        Rig r;
        r.choice (D::releaseFxChoice, fx).choice (D::impactChoice, 0).choice (D::riseChoice, 3)
            .sw (D::reverbSwitch, false).sw ((D::Switch) (D::firstPadSwitch + 1), true);
        const auto clock0 = r.proc.getHandsUpDsp().telemetry.sampleClock.load();
        r.hold (0.0, off, 3.0 * samplesPerBeat (124.0));
        INFO ("fx " << fx);
        const auto drop = (double) (r.proc.getHandsUpDsp().telemetry.lastDropSample.load() - clock0);
        CHECK (std::abs (drop - off) <= 2.0);
        early[fx] = rms (r.out, (int) off + (int) (0.05 * sr), (int) (0.15 * sr)); // 50 to 200 ms after
        echoes[fx] = rms (r.out, (int) off + (int) (0.7 * beat), beat / 4);        // the first echo (a dotted 1/8)
        late[fx] = rms (r.out, (int) off + (int) (2.6 * beat), beat / 4);
    }
    INFO (early[0] << " " << early[1] << " " << early[2] << " " << early[3]);
    CHECK (early[0] < 1.0e-3);                 // CUT: silence at once
    CHECK (echoes[1] > 20.0 * (echoes[0] + 1.0e-5)); // ECHO: it comes back
    CHECK (early[2] > 0.01);                   // BRAKE: still sounding, slowing
    CHECK (late[2] < 1.0e-3);                  // ... and stopped
    CHECK (early[3] > 0.01);                   // SPIN: the backspin
    CHECK (late[3] < 1.0e-3);
}

TEST_CASE ("HU 36 PAD ROLL: a held pad rolls on the host's grid, with or without a build", "[hu][roll]")
{
    for (int div : { 1, 2, 4 })
    {
        Rig r;
        r.choice (D::padRollChoice, div);
        r.proc.getHandsUpDsp().setPadHold (0b0010); // pad 2, off: it plays anyway
        r.play ({}, (int) (2.0 * barSamples (124.0)));
        const int expected = (int) std::round (8.0 / D::padRollBeatsFor (div));
        INFO ("div " << div);
        const int n = r.proc.getHandsUpDsp().telemetry.padRollHits.load();
        CHECK (std::abs (n - expected) <= 1);
        CHECK (r.proc.getHandsUpDsp().telemetry.padHits[1].load() == n);
        CHECK (r.proc.getHandsUpDsp().telemetry.padHits[0].load() == 0);
        CHECK (rms (r.out, 0, r.out.getNumSamples()) > 0.005);
        r.proc.getHandsUpDsp().setPadHold (0);
    }
}

TEST_CASE ("HU 32 the riser and noise types sound different; every preset has its own riser and noise", "[hu][fx]")
{
    // brightness: the energy of the first difference over the energy (a sine is dark, a saw bright)
    auto brightness = [] (const juce::AudioBuffer<float>& b, int from, int len)
    {
        const float* x = b.getReadPointer (0);
        double e = 0.0, d = 0.0;
        for (int i = from + 1; i < from + len; ++i)
        {
            e += (double) x[i] * x[i];
            d += (double) (x[i] - x[i - 1]) * (x[i] - x[i - 1]);
        }
        return d / juce::jmax (1.0e-12, e);
    };
    auto render = [] (int riserType, int noiseType, bool riser)
    {
        auto r = std::make_unique<Rig>();
        r->choice (D::riseChoice, 1).choice (D::riserTypeChoice, riserType).choice (D::noiseTypeChoice, noiseType)
            .sw (D::firstPadSwitch, false).sw (D::hpfSwitch, false).sw (D::reverbSwitch, false).sw (D::pitchSwitch, false)
            .sw (riser ? D::noiseSwitch : D::riserSwitch, false);
        r->hold (0.0, barSamples (124.0));
        return r;
    };
    const int from = (int) (0.6 * barSamples (124.0)), len = (int) (0.3 * barSamples (124.0));
    const auto saw = render (D::riserSupersaw, 0, true), sine = render (D::riserSine, 0, true), square = render (D::riserSquare, 0, true);
    CHECK (brightness (sine->out, from, len) < 0.5 * brightness (saw->out, from, len));
    CHECK (std::abs (rms (square->out, from, len) - rms (saw->out, from, len)) > 0.01 * rms (saw->out, from, len));
    const auto wash = render (0, D::noiseWash, false), dark = render (0, D::noiseDark, false), sweep = render (0, D::noiseSweep, false);
    CHECK (brightness (dark->out, from, len) < 0.5 * brightness (wash->out, from, len));
    CHECK (std::abs (brightness (sweep->out, from, len) - brightness (wash->out, from, len)) > 0.1 * brightness (wash->out, from, len));
    // GATED (with the roll on: FIXED 1/16, no pads): loud right after the hits, near silent before the next
    {
        Rig r;
        r.choice (D::riseChoice, 1).choice (D::noiseTypeChoice, D::noiseGated).choice (D::rollChoice, 1).choice (D::fixedDivChoice, 1)
            .sw (D::firstPadSwitch, false).sw (D::riserSwitch, false).sw (D::reverbSwitch, false).sw (D::hpfSwitch, false);
        r.hold (0.0, barSamples (124.0));
        REQUIRE (r.hits.size() > 4);
        const auto& h = r.hits[(size_t) r.hits.size() - 2];
        const int w = (int) (0.01 * sr);
        CHECK (rms (r.out, (int) h.sample + 20, w) > 4.0 * rms (r.out, (int) r.hits.back().sample - w - 4, w));
    }
    // the presets: no two share their riser and noise settings, none drops on the bar or after a gap
    HandsUpProcessor p;
    std::set<juce::String> seen;
    for (int i = 0; i < p.getPresets().size(); ++i)
    {
        set (p.getPresetParameter(), (float) i);
        INFO (p.currentPresetName());
        auto knob = [&p] (int k) { return juce::String (p.getKnob (k).convertFrom0to1 (p.getKnob (k).getValue()), 2); };
        const auto sig = juce::String (p.getChoice (D::riserTypeChoice).getIndex()) + "/" + juce::String (p.getChoice (D::noiseTypeChoice).getIndex())
                         + "/" + knob (D::riserOctaveKnob) + "/" + knob (D::riserVoicesKnob) + "/" + knob (D::riserDetuneKnob) + "/" + knob (D::pumpKnob)
                         + "/" + juce::String (p.getChoice (D::riserCurveChoice).getIndex()) + "/" + juce::String (p.getChoice (D::noiseCurveChoice).getIndex())
                         + "/" + knob (D::riserAmountKnob) + "/" + knob (D::noiseAmountKnob);
        CHECK (seen.insert (sig).second);
        CHECK (! p.getSwitch (D::dropOnBarSwitch).get());
        CHECK (p.getChoice (D::gapChoice).getIndex() == 0);
    }
}

TEST_CASE ("HU 28 PUMP ducks the noise right after each hit, then lets it back", "[hu][fx]")
{
    double ratio[2] {};
    for (int k = 0; k < 2; ++k)
    {
        Rig r;
        r.choice (D::riseChoice, 0).choice (D::rollChoice, 1).choice (D::fixedDivChoice, 0).hype (1.0f).knob (D::pumpKnob, k == 0 ? 0.0f : 1.0f)
            .sw (D::firstPadSwitch, false).sw (D::riserSwitch, false).sw (D::reverbSwitch, false).sw (D::hpfSwitch, false);
        r.hold (0.0, 4.0 * barSamples (124.0));
        REQUIRE (r.hits.size() >= 12);
        double after = 0.0, before = 0.0;
        const int w = (int) (0.01 * sr);
        for (size_t i = 4; i + 1 < r.hits.size(); ++i)
        {
            after += rms (r.out, (int) r.hits[i].sample + (int) (0.004 * sr), w);
            before += rms (r.out, (int) r.hits[i + 1].sample - w - 8, w);
        }
        ratio[k] = after / before;
    }
    CHECK (ratio[0] > 0.8);  // no pump: as loud after a hit as before the next
    CHECK (ratio[1] < 0.45); // pump: ducked right after the hit
}

TEST_CASE ("HU 29 MIDI: one note per hit and pad, on the hits' ticks, the tempo in the file", "[hu][render]")
{
    HandsUpProcessor proc;
    set (proc.getSwitch ((D::Switch) (D::firstPadSwitch + 1)), 1.0f); // snare + clap
    HandsUpProcessor::RenderSettings rs;
    rs.bars = 2;
    rs.tailBars = 1.0;
    rs.bpm = 120.0;
    rs.sampleRate = sr;
    std::vector<D::HitRecord> hits;
    hits.reserve (20000);
    proc.renderOffline (rs, &hits);
    REQUIRE (hits.size() >= 6);
    const auto file = HandsUpProcessor::hitsToMidi (hits, rs.bpm, rs.sampleRate);
    REQUIRE (file.getNumTracks() == 1);
    const auto* seq = file.getTrack (0);
    int ons = 0, snare = 0, clap = 0;
    bool tempo = false;
    for (int i = 0; i < seq->getNumEvents(); ++i)
    {
        const auto& m = seq->getEventPointer (i)->message;
        if (m.isTempoMetaEvent())
            tempo = std::abs (m.getTempoSecondsPerQuarterNote() - 0.5) < 1.0e-6;
        if (! m.isNoteOn())
            continue;
        ++ons;
        snare += m.getNoteNumber() == 38 ? 1 : 0;
        clap += m.getNoteNumber() == 39 ? 1 : 0;
        CHECK (seq->getEventPointer (i)->noteOffObject != nullptr);
    }
    CHECK (tempo);
    CHECK (ons == 2 * (int) hits.size());
    CHECK (snare == (int) hits.size());
    CHECK (clap == (int) hits.size());
    // the first hit on tick 0, the second where its sample says (960 a beat)
    const double second = (double) hits[1].sample / (60.0 / 120.0 * sr) * 960.0;
    int seen = 0;
    for (int i = 0; i < seq->getNumEvents() && seen < 3; ++i)
        if (const auto& m = seq->getEventPointer (i)->message; m.isNoteOn() && m.getNoteNumber() == 38)
        {
            CHECK (std::abs (m.getTimeStamp() - (seen == 0 ? 0.0 : second)) < 1.0);
            ++seen;
            if (seen == 2)
                break;
        }
}

TEST_CASE ("HU 30 the new presets: their patterns, chances, key, pump and length", "[hu][state]")
{
    HandsUpProcessor p;
    auto find = [&p] (const juce::String& name)
    {
        for (int i = 0; i < p.getPresets().size(); ++i)
            if (p.getPresets()[i].name == name)
                return i;
        return -1;
    };
    set (p.getPresetParameter(), (float) find ("Dice Roll"));
    CHECK (p.getSwitch (D::seqSwitch).get());
    CHECK (p.getChoice (D::seqLengthChoice).getIndex() == 2);
    CHECK (p.getHandsUpDsp().getLaneStep (1, 0, 4) == 1.0f);  // the clap's backbeat
    CHECK (p.getHandsUpDsp().getLaneStep (0, 3, 15) == 1.0f); // the snare's last roll
    set (p.getPresetParameter(), (float) find ("Golden Key"));
    CHECK (p.getChoice (D::riserKeyChoice).getIndex() == 0); // NOTE: the key played
    CHECK (p.getChoice (D::riserTypeChoice).getIndex() == D::riserSine);
    CHECK (p.getChoice (D::seqLengthChoice).getIndex() == 0); // back to its default
    set (p.getPresetParameter(), (float) find ("Pump It Up"));
    CHECK (std::abs (p.getKnob (D::pumpKnob).convertFrom0to1 (p.getKnob (D::pumpKnob).getValue()) - 0.8f) < 0.01f);
    CHECK (p.getHandsUpDsp().getLaneStep (3, 0, 0) == 1.0f); // its kick line
    set (p.getPresetParameter(), (float) find ("Four Bar Story"));
    CHECK (p.getChoice (D::seqLengthChoice).getIndex() == 2);
    CHECK (std::abs (p.getHandsUpDsp().getStep (3, 15) - 1.0f) < 0.001f);
    CHECK (p.getHandsUpDsp().getChance (0, 1) == 1.0f); // patterns without chances: always
    p.getHandsUpDsp().setLaneStep (2, 1, 3, 0.42f);
    set (p.getPresetParameter(), (float) find ("Golden Key"));
    CHECK (std::abs (p.getHandsUpDsp().getLaneStep (2, 1, 3) - 0.42f) < 0.001f); // a preset without lines keeps the player's
    for (const char* name : { "Dice Roll", "Pump It Up", "Golden Key", "Swing Clap", "Four Bar Story", "Trap Clusters",
                              "Disco Toms", "Group Claps", "Gated Pump", "Slow Burn" })
        CHECK (find (name) >= 12);
}

TEST_CASE ("HU 31 every preset: the drop falls at the release (no GAP, no ON BAR), not on the next beat", "[hu][drop]")
{
    HandsUpProcessor proc;
    for (int i = 0; i < proc.getPresets().size(); ++i)
    {
        set (proc.getPresetParameter(), (float) i);
        INFO (proc.currentPresetName());
        const bool onBar = proc.getSwitch (D::dropOnBarSwitch).get();
        const double gap = D::gapBeatsFor (proc.getChoice (D::gapChoice).getIndex());
        for (bool playing : { true, false })
        {
            // released 1.37 beats into bar 3: between two beats
            const double off = (2.0 * 4.0 + 1.37) * samplesPerBeat (124.0);
            juce::MidiMessageSequence seq;
            seq.addEvent (juce::MidiMessage::noteOn (1, D::firstBuildNote, (juce::uint8) 100), 0.0);
            seq.addEvent (juce::MidiMessage::noteOff (1, D::firstBuildNote), off);
            gk::MidiRenderer::Options opt;
            opt.bpm = 124.0;
            opt.transportPlaying = playing;
            const auto clock0 = proc.getHandsUpDsp().telemetry.sampleClock.load();
            gk::MidiRenderer::render (proc, seq, (int) (off + 2.0 * barSamples (124.0)), sr, opt);
            const auto drop = (double) (proc.getHandsUpDsp().telemetry.lastDropSample.load() - clock0);
            if (onBar)
                continue;
            CHECK (std::abs (drop - (off + gap * samplesPerBeat (124.0))) <= 2.0);
        }
    }
}

TEST_CASE ("HU 37 the pads' sounds are LALZIN's samples, no voice; impacts without a voice", "[hu][sounds]")
{
    namespace s = hu::sounds;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int i = 0; i < s::count; ++i)
        {
            CAPTURE (sr, s::info (i).name);
            const auto v = s::render (i, sr);
            REQUIRE (v.size() > (size_t) (0.05 * sr));
            float peak = 0.0f;
            bool finite = true;
            for (auto x : v)
            {
                peak = std::max (peak, std::abs (x));
                finite = finite && std::isfinite (x);
            }
            CHECK (finite);
            CHECK (std::abs (peak - 0.89f) < 0.01f);
            // the length follows the rate (resampled, not sped up)
            const auto ref = s::render (i, 48000.0);
            CHECK (std::abs ((double) v.size() / sr - (double) ref.size() / 48000.0) < 0.002);
        }
    for (int k = 1; k < s::numImpacts; ++k)
    {
        CAPTURE (k);
        CHECK (! s::renderImpact (k, 44100.0).empty());
    }
    // the reverse impact ends at its loudest
    const auto r = s::renderImpact (s::impactReverse, 48000.0);
    float early = 0.0f, late = 0.0f;
    for (size_t i = 0; i < r.size() / 4; ++i)
        early = std::max (early, std::abs (r[i]));
    for (size_t i = r.size() - r.size() / 8; i < r.size(); ++i)
        late = std::max (late, std::abs (r[i]));
    CHECK (late > 4.0f * early);
    juce::StringArray names;
    for (int i = 0; i <= s::count; ++i)
        names.add (s::info (i).name);
    for (const char* w : { "Hey", "Ho", "Yeah", "Woo", "Uh" })
        CHECK (! names.contains (w));
}

TEST_CASE ("HU 38 MY SOUNDS: the user's library, filled by copying, read back on a pad", "[hu][mysounds]")
{
    const auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("hu_mysounds_test");
    tmp.deleteRecursively();
    const auto lib = tmp.getChildFile ("My Sounds");
    HandsUpProcessor::setMySoundsFolderForTests (lib);
    CHECK (HandsUpProcessor::mySounds().isEmpty());
    // a WAV of the user's somewhere else
    auto writeWav = [] (const juce::File& f, double hz)
    {
        f.getParentDirectory().createDirectory();
        juce::AudioBuffer<float> b (1, 24000);
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (0, i, 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0) * (1.0f - (float) i / 24000.0f));
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), 48000.0, 1, 24, {}, 0));
        REQUIRE (w != nullptr);
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    };
    const auto mine = tmp.getChildFile ("elsewhere/My Snare.wav");
    writeWav (mine, 200.0);
    const auto copy = HandsUpProcessor::addToMySounds (mine);
    CHECK (copy.isAChildOf (lib));
    CHECK (HandsUpProcessor::addToMySounds (mine) == copy); // not twice
    CHECK (HandsUpProcessor::addToMySounds (tmp.getChildFile ("elsewhere/notes.txt")) == juce::File());
    // a sub-folder the user made in the library
    writeWav (lib.getChildFile ("Toms/Big One.wav"), 90.0);
    const auto list = HandsUpProcessor::mySounds();
    REQUIRE (list.size() == 2);
    CHECK (list[0].getFileName() == "My Snare.wav");
    CHECK (list[1].getParentDirectory().getFileName() == "Toms");
    // on a pad
    HandsUpProcessor p;
    p.prepareToPlay (48000.0, 512);
    CHECK (p.loadSampleFile (1, list[1]).wasOk());
    CHECK (p.getSampleName (1) == "Big One");
    HandsUpProcessor::setMySoundsFolderForTests ({});
    tmp.deleteRecursively();
}

TEST_CASE ("HU 39 riser types, MIX levels, FX curves and START", "[hu][riser]")
{
    using D = hu::HandsUpDsp;
    namespace h = hu::hype;
    // every curve: 0 -> 0, 1 -> 1, in 0..1; START holds the effect at 0 until it
    for (int c = 0; c < h::numCurves; ++c)
    {
        CAPTURE (c);
        CHECK (std::abs (h::shape (0.0, h::curveFromIndex (c))) < 1.0e-9);
        CHECK (std::abs (h::shape (1.0, h::curveFromIndex (c)) - 1.0) < 1.0e-9);
        for (double x = 0.0; x <= 1.0; x += 0.01)
        {
            const double v = h::shape (x, h::curveFromIndex (c));
            CHECK ((v >= 0.0 && v <= 1.0));
        }
    }
    CHECK (h::fromStart (0.4, 0.5) == 0.0);
    CHECK (std::abs (h::fromStart (0.75, 0.5) - 0.5) < 1.0e-9);
    CHECK (h::fromStart (1.0, 0.5) == 1.0);

    // a 2-bar build with the riser alone (no pads, no noise), per riser type
    auto build = [] (std::function<void (hu::HandsUpProcessor&)> setup)
    {
        hu::HandsUpProcessor p;
        auto sw = [&] (int s, bool on) { p.getSwitch (s).setValueNotifyingHost (on ? 1.0f : 0.0f); };
        sw (D::firstPadSwitch, false);
        sw (D::noiseSwitch, false);
        p.getChoice (D::riseChoice).setValueNotifyingHost (p.getChoice (D::riseChoice).convertTo0to1 (2.0f)); // AUTO RISE 2 bars
        setup (p);
        hu::HandsUpProcessor::RenderSettings rs;
        rs.bars = 2;
        rs.bpm = 124.0;
        rs.sampleRate = 48000.0;
        rs.tailBars = 0.0;
        return p.renderOffline (rs);
    };
    auto choose = [] (juce::RangedAudioParameter& prm, float v) { prm.setValueNotifyingHost (prm.convertTo0to1 (v)); };
    std::vector<juce::AudioBuffer<float>> outs;
    for (int t = 0; t < D::numRiserTypes; ++t)
    {
        CAPTURE (t);
        auto a = build ([&] (hu::HandsUpProcessor& p) { choose (p.getChoice (D::riserTypeChoice), (float) t); });
        bool finite = true;
        for (int ch = 0; ch < a.getNumChannels(); ++ch)
            for (int i = 0; i < a.getNumSamples(); ++i)
                finite = finite && std::isfinite (a.getSample (ch, i));
        CHECK (finite);
        const float end = a.getRMSLevel (0, a.getNumSamples() * 3 / 4, a.getNumSamples() / 4);
        UNSCOPED_INFO ("type " << t << " top " << juce::Decibels::gainToDecibels (end) << " dB");
        CHECK (end > juce::Decibels::decibelsToGain (-30.0f)); // audible at the top
        CHECK (a.getMagnitude (0, a.getNumSamples()) < 1.0f);
        outs.push_back (std::move (a));
    }
    // all different
    for (size_t i = 1; i < outs.size(); ++i)
    {
        float d = 0.0f;
        for (int s = 0; s < outs[0].getNumSamples(); s += 7)
            d = std::max (d, std::abs (outs[i].getSample (0, s) - outs[i - 1].getSample (0, s)));
        CHECK (d > 0.01f);
    }
    // MIX: the riser at -60 dB is off; +6 dB louder than 0 dB
    auto level = [&] (float db)
    {
        auto a = build ([&] (hu::HandsUpProcessor& p) { choose (p.getKnob (D::riserLevelKnob), db); });
        return a.getRMSLevel (0, a.getNumSamples() * 3 / 4, a.getNumSamples() / 4);
    };
    CHECK (level (-60.0f) < 1.0e-5f);
    CHECK (level (6.0f) > 1.5f * level (0.0f));
    // START at 90 %: the riser is still silent halfway
    auto late = build ([&] (hu::HandsUpProcessor& p) { choose (p.getKnob (D::firstStartKnob + 4), 0.9f); });
    CHECK (late.getRMSLevel (0, late.getNumSamples() / 4, late.getNumSamples() / 4) < 1.0e-4f);
}

TEST_CASE ("HU 40 each pad its own line: its own rhythm, saved, from the presets", "[hu][seq][lines]")
{
    Rig r;
    auto& dsp = r.proc.getHandsUpDsp();
    dsp.fillPattern (0, false);
    for (int s : { 0, 8 })
        dsp.setLaneStep (0, 0, s, 1.0f); // the snare on 1 and 3
    for (int s : { 4, 12 })
        dsp.setLaneStep (1, 0, s, 1.0f); // the clap on 2 and 4
    dsp.setLaneStep (2, 0, 14, 1.0f);    // the tom: the pad is off, never heard
    r.sw (D::seqSwitch, true).sw ((D::Switch) (D::firstPadSwitch + 1), true).choice (D::fixedDivChoice, 2).choice (D::riseChoice, 0)
        .knob (D::humanKnob, 0.0f);
    r.hold (0.0, 2.0 * barSamples (124.0) - 100.0, 0.1 * sr);
    REQUIRE (r.hits.size() == 8);
    const double step = samplesPerBeat (124.0) / 4.0;
    for (const auto& h : r.hits)
    {
        const auto idx = (int) (std::llround ((double) h.sample / step) % 16);
        INFO (idx);
        CHECK (h.pads == (idx % 8 == 0 ? 1 : 2));
    }

    // the state keeps every line; an older state (no lines): line 1 for every pad
    dsp.setLaneChance (3, 2, 7, 0.4f);
    juce::MemoryBlock mb;
    r.proc.getStateInformation (mb);
    HandsUpProcessor b;
    b.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (b.getHandsUpDsp().getLaneStep (1, 0, 4) == 1.0f);
    CHECK (b.getHandsUpDsp().getLaneStep (1, 0, 0) == 0.0f);
    CHECK (b.getHandsUpDsp().getLaneStep (2, 0, 14) == 1.0f);
    CHECK (std::abs (b.getHandsUpDsp().getLaneChance (3, 2, 7) - 0.4f) < 0.001f);
    auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    auto pat = tree.getChildWithName ("patterns");
    REQUIRE (pat.isValid());
    for (int l = 1; l < 4; ++l)
        for (int a = 0; a < 4; ++a)
        {
            pat.removeProperty ("l" + juce::String (l) + "p" + juce::String (a), nullptr);
            pat.removeProperty ("l" + juce::String (l) + "c" + juce::String (a), nullptr);
        }
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), old);
    HandsUpProcessor c;
    c.setStateInformation (old.getData(), (int) old.getSize());
    for (int l = 1; l < 4; ++l)
        for (int s = 0; s < 16; ++s)
            CHECK (c.getHandsUpDsp().getLaneStep (l, 0, s) == c.getHandsUpDsp().getLaneStep (0, 0, s));

    // GENERATE: every line differs from line 1; the presets with SEQ give their
    // pads switched on lines of their own, never all the same
    juce::Random rng (5);
    dsp.generatePattern (1, D::genFour, rng);
    CHECK (dsp.getLaneStep (1, 1, 4) > 0.8f); // the backbeat
    CHECK (dsp.getLaneStep (3, 1, 0) > 0.8f);
    HandsUpProcessor p;
    int withLines = 0;
    for (int i = 0; i < p.getPresets().size(); ++i)
    {
        p.applyPreset (i);
        if (! p.getSwitch (D::seqSwitch).get())
            continue;
        int on = 0, differ = 0;
        for (int l = 0; l < 4; ++l)
            if (p.getSwitch ((D::Switch) (D::firstPadSwitch + l)).get())
            {
                ++on;
                for (int s = 0; s < 16; ++s)
                    if (p.getHandsUpDsp().getLaneStep (l, 0, s) != p.getHandsUpDsp().getLaneStep (0, 0, s))
                    {
                        ++differ;
                        break;
                    }
            }
        INFO (p.getPresets()[i].name);
        CHECK (on >= 2);
        CHECK (differ >= 1);
        ++withLines;
    }
    CHECK (withLines >= 15);
}

TEST_CASE ("HU 41 the preset arrows still step after an edit", "[hu][preset][editor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    hu::HandsUpProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (860, 660);
    ed->setVisible (true);
    auto find = [&] (const juce::String& title) -> juce::Button*
    {
        std::function<juce::Button* (juce::Component&)> walk = [&] (juce::Component& c) -> juce::Button*
        {
            if (auto* b = dynamic_cast<juce::Button*> (&c); b != nullptr && b->getTitle() == title)
                return b;
            for (auto* ch : c.getChildren())
                if (auto* r = walk (*ch))
                    return r;
            return nullptr;
        };
        return walk (*ed);
    };
    auto* next = find ("Next preset");
    auto* prev = find ("Previous preset");
    REQUIRE (next != nullptr);
    REQUIRE (prev != nullptr);
    auto& preset = p.getPresetParameter();
    for (int round = 0; round < 6; ++round)
    {
        // edit the preset: a knob, a switch, a step
        auto& k = p.getKnobParameter (0);
        k.setValueNotifyingHost (round % 2 == 0 ? 0.9f : 0.1f);
        p.getHandsUpDsp().setLaneStep (1, 0, 3, 1.0f);
        // the arrow is on top where it is drawn
        const auto centre = ed->getLocalPoint (next, next->getLocalBounds().getCentre());
        CHECK (ed->getComponentAt (centre) == next);
        const int before = preset.getIndex();
        next->onClick();
        CHECK (preset.getIndex() == (before + 1) % preset.choices.size());
    }
    const int before = preset.getIndex();
    prev->onClick();
    CHECK (preset.getIndex() == (before + preset.choices.size() - 1) % preset.choices.size());
}

TEST_CASE ("HU 42 the MIDI handle's clip plays the build on Hands Up itself", "[hu][midi]")
{
    hu::HandsUpProcessor p;
    for (int preset : { 0, 7, 23 })
    {
        p.getPresetParameter().setValueNotifyingHost (p.getPresetParameter().convertTo0to1 ((float) preset));
        hu::HandsUpProcessor::RenderSettings rs;
        rs.bars = 4;
        const auto file = p.buildToMidi (rs);
        REQUIRE (file.getNumTracks() == 1);
        int ons = 0, offs = 0;
        double offAt = 0.0;
        const auto& seq = *file.getTrack (0);
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            const auto& m = seq.getEventPointer (i)->message;
            if (m.isNoteOn())
            {
                ++ons;
                CHECK (m.getNoteNumber() >= hu::HandsUpDsp::splitNote); // a build, never a downlifter
            }
            if (m.isNoteOff())
            {
                ++offs;
                offAt = m.getTimeStamp();
            }
        }
        CHECK (ons == 1);
        CHECK (offs == 1);
        CHECK (offAt > 960.0 * 4.0 * 3.0); // held into the last bar
        CHECK (offAt <= 960.0 * 4.0 * 4.0);
        rs.downlifter = true;
        const auto down = p.buildToMidi (rs);
        for (int i = 0; i < down.getTrack (0)->getNumEvents(); ++i)
            if (const auto& m = down.getTrack (0)->getEventPointer (i)->message; m.isNoteOn())
                CHECK (m.getNoteNumber() < hu::HandsUpDsp::splitNote);
    }
}

TEST_CASE ("HU 43 HYPE alone builds and drops; with AUTO RISE it pushes the build further", "[hu][hype]")
{
    // HYPE automated up from rest, no key: a build (the roll plays), back to rest: the drop
    auto run = [] (HandsUpProcessor& p, std::function<float (double bar)> hypeAt, std::function<bool (double bar)> keyAt,
                   double bars, std::vector<double>* buildValues = nullptr)
    {
        std::vector<D::HitRecord> hits;
        hits.reserve (20000);
        p.getHandsUpDsp().hitLog = &hits;
        constexpr int block = 256;
        p.setNonRealtime (true);
        p.prepareToPlay (sr, block);
        gk::OfflinePlayHead head;
        head.bpm = 124.0;
        head.sampleRate = sr;
        head.playing = true;
        p.setPlayHead (&head);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        bool keyDown = false;
        const auto total = (int) (bars * barSamples (124.0));
        for (int pos = 0; pos < total; pos += block)
        {
            const double bar = pos / barSamples (124.0);
            p.getHypeParameter().setValueNotifyingHost (hypeAt (bar));
            midi.clear();
            if (keyAt (bar) != keyDown)
            {
                keyDown = ! keyDown;
                midi.addEvent (keyDown ? juce::MidiMessage::noteOn (1, D::firstBuildNote, (juce::uint8) 100)
                                       : juce::MidiMessage::noteOff (1, D::firstBuildNote), 0);
            }
            head.samplePosition = pos;
            buf.clear();
            p.processBlock (buf, midi);
            if (buildValues != nullptr)
                buildValues->push_back (p.getHandsUpDsp().telemetry.build.load());
        }
        p.getHandsUpDsp().hitLog = nullptr;
        p.setPlayHead (nullptr);
        return hits;
    };
    {
        HandsUpProcessor p;
        // up over 2 bars, held at the top, back to 0 at bar 3: hits in bars 0..3 only
        const auto hits = run (p, [] (double b) { return b < 2.0 ? (float) (b / 2.0) : (b < 3.0 ? 1.0f : 0.0f); },
                               [] (double) { return false; }, 5.0);
        REQUIRE (hits.size() > 8);
        CHECK ((double) hits.back().sample < 3.1 * barSamples (124.0));
    }
    {
        HandsUpProcessor p;
        // HYPE already up when the plug-in starts: nothing builds by itself
        const auto hits = run (p, [] (double) { return 0.7f; }, [] (double) { return false; }, 2.0);
        CHECK (hits.empty());
    }
    {
        // AUTO RISE 8 bars, a key held 2 bars: HYPE at 0.6 raises the build
        HandsUpProcessor a, b;
        std::vector<double> va, vb;
        run (a, [] (double) { return 0.0f; }, [] (double bar) { return bar < 2.0; }, 2.0, &va);
        run (b, [] (double) { return 0.0f; }, [] (double) { return false; }, 0.01); // (prepare: HYPE at rest first)
        vb.clear();
        run (b, [] (double bar) { return bar < 0.05 ? 0.0f : 0.6f; }, [] (double bar) { return bar < 2.0; }, 2.0, &vb);
        REQUIRE (va.size() == vb.size());
        CHECK (vb[vb.size() / 2] > va[va.size() / 2] + 0.3);
    }
}

TEST_CASE ("HU 44 play, change the snare, play, next preset: the name follows", "[hu][preset][editor]")
{
    juce::ScopedJuceInitialiser_GUI gui;
    HandsUpProcessor p;
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    ed->setSize (860, 660);
    ed->setVisible (true);
    juce::Button* next = nullptr;
    juce::Button* name = nullptr;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        if (auto* b = dynamic_cast<juce::Button*> (&c))
        {
            if (b->getTitle() == "Next preset")
                next = b;
            if (b->getTitle() == "Preset")
                name = b;
        }
        for (auto* ch : c.getChildren())
            walk (*ch);
    };
    walk (*ed);
    REQUIRE (next != nullptr);
    REQUIRE (name != nullptr);
    p.prepareToPlay (sr, 512);
    auto playOnce = [&]
    {
        juce::AudioBuffer<float> buf (2, 512);
        juce::MidiBuffer m;
        for (int b = 0; b < 200; ++b)
        {
            m.clear();
            if (b == 0)
                m.addEvent (juce::MidiMessage::noteOn (1, D::firstBuildNote, (juce::uint8) 100), 0);
            if (b == 150)
                m.addEvent (juce::MidiMessage::noteOff (1, D::firstBuildNote), 0);
            buf.clear();
            p.processBlock (buf, m);
        }
    };
    auto& preset = p.getPresetParameter();
    for (int round = 0; round < 3; ++round)
    {
        playOnce();
        auto& snd = p.getChoice (D::firstPadSoundChoice);
        snd.setValueNotifyingHost (snd.convertTo0to1 ((float) ((snd.getIndex() + 3) % snd.choices.size())));
        playOnce();
        const int before = preset.getIndex();
        next->onClick();
        CHECK (preset.getIndex() == (before + 1) % preset.choices.size());
        CHECK (name->getButtonText() == preset.getCurrentChoiceName());
    }
    // the presets are not host programs: no VST3 "Program" parameter, no
    // AU factory presets, nothing a host can send back over the preset
    CHECK (p.getNumPrograms() == 1);
    p.setCurrentProgram (0);
    CHECK (preset.getIndex() != 0);
    // a notification carrying an older value lands after the newer one (an
    // echo from Live's audio thread): the bar still shows the real preset and
    // the right arrow still moves on (it used to stay on the old name, stuck)
    {
        const int before = preset.getIndex();
        next->onClick();
        const int now = preset.getIndex();
        REQUIRE (now == (before + 1) % preset.choices.size());
        preset.sendValueChangedMessageToListeners (preset.convertTo0to1 ((float) before));
        CHECK (preset.getIndex() == now);
        CHECK (name->getButtonText() == preset.getCurrentChoiceName());
        next->onClick();
        CHECK (preset.getIndex() == (now + 1) % preset.choices.size());
        CHECK (name->getButtonText() == preset.getCurrentChoiceName());
    }
}

//==============================================================================
// AUTO RISE LOOP: the build lasts to the host's loop end
namespace
{
/** A host transport that plays, and reports a loop (or none). */
class LoopHead final : public juce::AudioPlayHead
{
public:
    double bpm = 124.0, ppq = 0.0, loopStart = 0.0, loopEnd = 32.0;
    bool reportLoop = true, looping = true;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setIsPlaying (true);
        info.setPpqPosition (ppq);
        info.setTimeInSeconds (ppq * 60.0 / bpm);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        if (reportLoop)
        {
            info.setIsLooping (looping);
            info.setLoopPoints (juce::AudioPlayHead::LoopPoints { loopStart, loopEnd });
        }
        return info;
    }
};

struct LoopRun
{
    std::vector<double> beat, build, barsLeft; // per block (its end)
    std::vector<int> loopState;
    juce::AudioBuffer<float> out;
};

/** Plays `beats` beats of host time from `head.ppq`, in blocks of 128 (cut at
    the loop end: the host jumps back there when it loops). `keyAt (beat)`:
    the build key held; `atBlock`: a hook before each block (change the loop,
    the parameters). */
LoopRun runLoop (HandsUpProcessor& p, LoopHead& head, double beats, std::function<bool (double)> keyAt,
                 std::function<void (double)> atBlock = {})
{
    LoopRun r;
    p.setNonRealtime (true);
    p.prepareToPlay (sr, 128);
    p.setPlayHead (&head);
    const double bps = head.bpm / 60.0 / sr;
    const auto total = (int) std::llround (beats / bps);
    r.out.setSize (2, total);
    r.out.clear();
    juce::MidiBuffer midi;
    bool down = false;
    for (int pos = 0; pos < total;)
    {
        if (atBlock)
            atBlock (head.ppq);
        int n = juce::jmin (128, total - pos);
        const bool loops = head.reportLoop && head.looping && head.ppq < head.loopEnd;
        if (loops)
            n = juce::jmax (1, juce::jmin (n, (int) std::ceil ((head.loopEnd - head.ppq) / bps - 1.0e-6)));
        midi.clear();
        if (keyAt (head.ppq) != down)
        {
            down = ! down;
            midi.addEvent (down ? juce::MidiMessage::noteOn (1, D::firstBuildNote, (juce::uint8) 100)
                                : juce::MidiMessage::noteOff (1, D::firstBuildNote), 0);
        }
        juce::AudioBuffer<float> view (r.out.getArrayOfWritePointers(), 2, pos, n);
        p.processBlock (view, midi);
        head.ppq += n * bps;
        if (loops && head.ppq >= head.loopEnd - 1.0e-9)
            head.ppq = head.loopStart + (head.ppq - head.loopEnd);
        pos += n;
        const auto& t = p.getHandsUpDsp().telemetry;
        r.beat.push_back (head.ppq);
        r.build.push_back (t.build.load());
        r.barsLeft.push_back (t.barsLeft.load());
        r.loopState.push_back (t.riseLoop.load());
    }
    p.setPlayHead (nullptr);
    return r;
}

bool finiteAll (const juce::AudioBuffer<float>& b)
{
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (c, i)))
                return false;
    return true;
}

double maxJump (const std::vector<double>& v)
{
    double m = 0.0;
    for (size_t i = 1; i < v.size(); ++i)
        m = std::max (m, std::abs (v[i] - v[i - 1]));
    return m;
}
} // namespace

TEST_CASE ("HU 45 AUTO RISE LOOP: appended, the default and the other lengths unchanged, saved", "[hu][loop]")
{
    HandsUpProcessor p;
    auto& c = p.getChoice (D::riseChoice);
    REQUIRE (c.choices.size() == 7);
    CHECK (c.choices[4] == "8 bars");
    CHECK (c.choices[5] == "16 bars");
    CHECK (c.choices[D::riseLoopIndex] == "Loop");
    CHECK (c.getIndex() == 4); // 8 bars, as before
    for (int i = 0; i < 6; ++i)
        CHECK (D::riseBarsFor (i) == std::array<int, 6> { 0, 1, 2, 4, 8, 16 }[(size_t) i]);
    CHECK (D::riseBarsFor (D::riseLoopIndex) == 8);

    // saved and read back
    set (c, (float) D::riseLoopIndex);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    HandsUpProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    CHECK (q.getChoice (D::riseChoice).getIndex() == D::riseLoopIndex);
}

TEST_CASE ("HU 46 AUTO RISE LOOP: the build reaches the top on the host's loop end, then starts again", "[hu][loop]")
{
    for (auto [start, end] : { std::pair { 0.0, 24.0 }, std::pair { 32.0, 44.0 }, std::pair { 8.0, 72.0 } })
    {
        INFO ("loop " << start << " .. " << end << " beats");
        HandsUpProcessor p;
        set (p.getChoice (D::riseChoice), (float) D::riseLoopIndex);
        LoopHead head;
        head.loopStart = start;
        head.loopEnd = end;
        head.ppq = start;
        const double len = end - start;
        // the key held over two passes (a host loops a held note: a new pass)
        const auto r = runLoop (p, head, 2.0 * len, [] (double) { return true; });
        // the block that ends on the loop end (the host is back at its start)
        size_t wrap = 0;
        while (wrap < r.beat.size() && r.beat[wrap] > start + 1.0e-3)
            ++wrap;
        REQUIRE (wrap + 10 < r.beat.size());
        double atHalf = -1.0, beforeEnd = -1.0;
        for (size_t i = 0; i < wrap; ++i)
        {
            const double b = r.beat[i] - start;
            if (atHalf < 0.0 && b >= 0.5 * len)
                atHalf = r.build[i];
            if (b <= len - 1.0)
                beforeEnd = r.build[i];
        }
        for (auto st : r.loopState)
            CHECK (st == 1);
        const double leftAtStart = r.barsLeft[0] + 128.0 * 124.0 / 60.0 / sr / 4.0;
        // linear SHAPE: half way at half the loop, the top on its end
        CHECK (std::abs (atHalf - 0.5) < 0.02);
        CHECK (beforeEnd < 1.0 - 0.9 / len);
        CHECK (r.build[wrap] > 0.995);
        CHECK (std::abs (leftAtStart - len / 4.0) < 0.01);
        // the second pass: it went back down and rises again the same way
        double second = -1.0;
        for (size_t i = wrap + 2; i < r.beat.size(); ++i)
            if (r.beat[i] - start >= 0.5 * len)
            {
                second = r.build[i];
                break;
            }
        CHECK (std::abs (second - 0.5) < 0.02);
        CHECK (finiteAll (r.out));
    }
}

TEST_CASE ("HU 47 AUTO RISE LOOP: the note ends on the loop end, the drop lands there (GAP: the note ends a GAP before)", "[hu][loop]")
{
    for (int gap : { 0, 2 })
    {
        INFO ("gap " << gap);
        HandsUpProcessor p;
        set (p.getChoice (D::riseChoice), (float) D::riseLoopIndex);
        set (p.getChoice (D::gapChoice), (float) gap);
        LoopHead head;
        head.loopStart = 16.0;
        head.loopEnd = 32.0;
        head.ppq = 16.0;
        const double release = 32.0 - D::gapBeatsFor (gap);
        bool first = true;
        double prev = head.ppq;
        // held from the loop start until the GAP before its end, once
        runLoop (p, head, 20.0, [&] (double b)
                 {
                     if (b < prev)
                         first = false;
                     prev = b;
                     return first && b < release - 1.0e-9;
                 });
        const auto& t = p.getHandsUpDsp().telemetry;
        REQUIRE (t.drops.load() == 1);
        // samples from the start: the loop end is 16 beats in
        const double loopEndSample = 16.0 * 60.0 / 124.0 * sr;
        CHECK (std::abs ((double) t.lastDropSample.load() - loopEndSample) <= 128.0); // (the key is read per block)
    }
}

TEST_CASE ("HU 48 AUTO RISE LOOP: no loop from the host, 8 bars (the same build as 8 bars), and it says so", "[hu][loop]")
{
    auto play = [] (int riseIndex, bool reportLoop, bool looping)
    {
        HandsUpProcessor p;
        set (p.getChoice (D::riseChoice), (float) riseIndex);
        LoopHead head;
        head.reportLoop = reportLoop;
        head.looping = looping;
        head.loopEnd = 8.0;
        return runLoop (p, head, 36.0, [] (double) { return true; });
    };
    const auto eight = play (4, false, false);
    for (auto [report, looping] : { std::pair { false, false }, std::pair { true, false } })
    {
        INFO ("loop reported " << report << ", looping " << looping);
        const auto r = play (D::riseLoopIndex, report, looping);
        REQUIRE (r.build.size() == eight.build.size());
        double diff = 0.0;
        for (size_t i = 0; i < r.build.size(); ++i)
        {
            diff = std::max (diff, std::abs (r.build[i] - eight.build[i]));
            CHECK (r.loopState[i] == 2);
        }
        CHECK (diff < 1.0e-6);
        float outDiff = 0.0f;
        for (int i = 0; i < r.out.getNumSamples(); ++i)
            outDiff = juce::jmax (outDiff, std::abs (r.out.getSample (0, i) - eight.out.getSample (0, i)));
        CHECK (outDiff < 1.0e-4f);
    }
    CHECK (eight.loopState.back() == 0); // (not chosen: nothing to say)
}

TEST_CASE ("HU 49 AUTO RISE LOOP: the loop moved while building re-targets smoothly, no jump, no click", "[hu][loop]")
{
    // a 16-bar loop, shortened to 8 bars at bar 2, then lengthened to 12 at bar 5
    HandsUpProcessor p;
    set (p.getChoice (D::riseChoice), (float) D::riseLoopIndex);
    LoopHead head;
    head.loopEnd = 64.0;
    const auto r = runLoop (p, head, 46.0, [] (double b) { return b < 47.5; }, [&] (double b)
                            {
                                if (b >= 8.0 && b < 20.0)
                                    head.loopEnd = 32.0;
                                else if (b >= 20.0)
                                    head.loopEnd = 48.0;
                            });
    // the build, block to block: no more than a block's normal step (shortened: faster)
    CHECK (maxJump (r.build) < 0.01);
    double at32 = -1.0, at20 = -1.0;
    for (size_t i = 0; i < r.beat.size(); ++i)
    {
        if (at20 < 0.0 && r.beat[i] >= 20.0)
            at20 = r.build[i];
        if (at32 < 0.0 && r.beat[i] >= 31.9)
            at32 = r.build[i];
    }
    // at bar 5 (beat 20) the 8-bar loop was 12 beats away: it re-targets to 48
    // 0.125 at beat 8 (8 / 64), then 0.875 over the 24 beats left to 32: 0.5625 at
    // beat 20; then 0.4375 over the 28 left to 48: 0.75 at 32, 0.96875 at 46
    CHECK (std::abs (at20 - 0.5625) < 0.01);
    CHECK (std::abs (at32 - 0.75) < 0.01);
    CHECK (std::abs (r.build.back() - 0.96875) < 0.01);
    CHECK (finiteAll (r.out));
}

TEST_CASE ("HU 50 AUTO RISE LOOP chosen or left during a build: no jump, no NaN", "[hu][loop]")
{
    HandsUpProcessor p;
    auto& c = p.getChoice (D::riseChoice);
    LoopHead head;
    head.reportLoop = false; // no loop: LOOP = 8 bars, the same as before the switch
    const auto r = runLoop (p, head, 40.0, [] (double) { return true; }, [&] (double b)
                            {
                                const int want = (int) (b / 6.0) % 2 == 1 ? D::riseLoopIndex : 4;
                                if (c.getIndex() != want)
                                    set (c, (float) want);
                            });
    CHECK (maxJump (r.build) < 0.01);
    CHECK (finiteAll (r.out));
    // with a loop that ends where 8 bars do, the same
    HandsUpProcessor q;
    auto& cq = q.getChoice (D::riseChoice);
    LoopHead hq;
    hq.loopEnd = 32.0;
    const auto rq = runLoop (q, hq, 30.0, [] (double) { return true; }, [&] (double b)
                             {
                                 const int want = (int) (b / 5.0) % 2 == 1 ? D::riseLoopIndex : 4;
                                 if (cq.getIndex() != want)
                                     set (cq, (float) want);
                             });
    CHECK (maxJump (rq.build) < 0.01);
    CHECK (finiteAll (rq.out));
}

TEST_CASE ("HU 51 AUTO RISE LOOP in a RENDER: the build lasts the render's N bars", "[hu][loop][render]")
{
    HandsUpProcessor a, b;
    set (a.getChoice (D::riseChoice), (float) D::riseLoopIndex);
    set (b.getChoice (D::riseChoice), 3.0f); // 4 bars
    HandsUpProcessor::RenderSettings rs;
    rs.bars = 4;
    rs.tailBars = 1.0;
    const auto x = a.renderOffline (rs), y = b.renderOffline (rs);
    REQUIRE (x.getNumSamples() == y.getNumSamples());
    float diff = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < x.getNumSamples(); ++i)
            diff = juce::jmax (diff, std::abs (x.getSample (ch, i) - y.getSample (ch, i)));
    CHECK (diff < 1.0e-4f);
}
