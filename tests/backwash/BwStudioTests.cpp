// Backwash 2, the STUDIO: GRAB (whole bars from the input), the words, RISER,
// STUTTER, the WAV, PLAY, the state.

#include "BackwashProcessor.h"
#include "GkTestUtils.h"
#include <catch2/catch_test_macros.hpp>

using namespace gktest;
using bw::BackwashProcessor;
namespace st = bw::studio;

namespace
{
constexpr double sr = 48000.0;

std::unique_ptr<BackwashProcessor> makeStudioProc (int block = 512)
{
    auto p = std::make_unique<BackwashProcessor>();
    setLayout (*p, 2);
    p->setNonRealtime (true);
    setParam (p->getAmountParameter(), 0.5f);
    p->prepareToPlay (sr, block);
    return p;
}

/** Plays `in` through the processor with the transport at `bpm` from beat 0. */
Buffer play (BackwashProcessor& p, const Buffer& in, double bpm, int block = 512)
{
    gk::OfflinePlayHead ph;
    ph.bpm = bpm;
    ph.sampleRate = sr;
    ph.playing = true;
    p.setPlayHead (&ph);
    Buffer out (in);
    juce::MidiBuffer midi;
    for (int pos = 0; pos < out.getNumSamples(); pos += block)
    {
        const int n = juce::jmin (block, out.getNumSamples() - pos);
        ph.samplePosition = pos;
        Buffer view (out.getArrayOfWritePointers(), out.getNumChannels(), pos, n);
        p.processBlock (view, midi);
    }
    p.setPlayHead (nullptr);
    return out;
}

/** A decaying 440 Hz "word" of `seconds`, at `at` samples. */
void word (Buffer& b, int at, double seconds, float level = 0.5f, double hz = 440.0)
{
    const int n = (int) (seconds * sr);
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < n && at + i < b.getNumSamples(); ++i)
            b.getWritePointer (ch)[at + i] += level * (float) (std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr)
                                                               * std::exp (-3.0 * i / (double) n) * juce::jmin (1.0, i / 48.0));
}

st::Take makeTake (int bars, double bpm)
{
    st::Take t;
    t.sampleRate = sr;
    t.bpm = bpm;
    t.beatsPerBar = 4.0;
    t.bars = bars;
    t.audio.setSize (2, (int) std::llround (bars * t.samplesPerBar()));
    t.audio.clear();
    return t;
}

double rmsOf (const juce::AudioBuffer<float>& b, int start, int n)
{
    double s = 0.0;
    start = juce::jlimit (0, b.getNumSamples(), start);
    n = juce::jlimit (0, b.getNumSamples() - start, n);
    for (int i = start; i < start + n; ++i)
        s += (double) b.getSample (0, i) * b.getSample (0, i);
    return n > 0 ? std::sqrt (s / n) : 0.0;
}

double crossingsPerSecond (const juce::AudioBuffer<float>& b, int start, int n)
{
    int c = 0;
    for (int i = start + 1; i < start + n; ++i)
        if ((b.getSample (0, i - 1) < 0.0f) != (b.getSample (0, i) < 0.0f))
            ++c;
    return c / (n / sr);
}

/** Starts of the sounding parts (after at least 2 ms of near silence). */
std::vector<int> onsets (const juce::AudioBuffer<float>& b, int from, int to)
{
    std::vector<int> o;
    int quiet = 1000;
    for (int i = from; i < to; ++i)
    {
        const float v = std::abs (b.getSample (0, i));
        if (v > 0.02f && quiet >= (int) (0.002 * sr))
            o.push_back (i);
        quiet = v < 0.002f ? quiet + 1 : (v > 0.02f ? 0 : quiet); // (a soft attack does not reset it)
    }
    return o;
}
} // namespace

TEST_CASE ("BW S1 GRAB: the last whole bars heard, from a bar line", "[bw][studio]")
{
    auto p = makeStudioProc();
    const double bpm = 120.0, bar = 4.0 * 60.0 / bpm * sr; // 96000 samples
    Buffer in (2, (int) (6.5 * bar));
    in.clear();
    for (int b = 0; b < 7; ++b) // an impulse on each bar line, louder bar after bar
        for (int ch = 0; ch < 2; ++ch)
            if ((int) (b * bar) < in.getNumSamples())
                in.setSample (ch, (int) (b * bar), 0.1f * (float) (b + 1));
    play (*p, in, bpm);
    setParam (p->studio.grabBars, 1.0f); // 2 bars
    REQUIRE (p->grabTake().isEmpty());
    const auto& t = p->studio.getTake();
    CHECK (t.bars == 2);
    CHECK (t.audio.getNumSamples() == (int) bar * 2);
    CHECK (std::abs (t.bpm - bpm) < 1.0e-6);
    // bars 5 and 6 (the 7th started half a bar ago): their impulses at 0 and one bar
    CHECK (std::abs (t.audio.getSample (0, 0) - 0.5f) < 1.0e-4f);
    CHECK (std::abs (t.audio.getSample (1, (int) bar) - 0.6f) < 1.0e-4f);
    CHECK (std::abs (t.audio.getSample (0, 1)) < 1.0e-6f);

    // 8 bars: not heard yet
    setParam (p->studio.grabBars, 3.0f);
    CHECK (p->grabTake().isNotEmpty());
    CHECK (p->studio.getTake().bars == 2); // (the take stays)
}

TEST_CASE ("BW S2 GRAB: silence is refused", "[bw][studio]")
{
    auto p = makeStudioProc();
    Buffer in (2, (int) (3.0 * 96000));
    in.clear();
    play (*p, in, 120.0);
    setParam (p->studio.grabBars, 0.0f);
    CHECK (p->grabTake().isNotEmpty());
    CHECK (p->studio.getTake().isEmpty());
}

TEST_CASE ("BW S3 the words of a take", "[bw][studio]")
{
    auto t = makeTake (1, 120.0);
    const int starts[] { 4800, 24000, 60000 };
    for (int s : starts)
        word (t.audio, s, 0.15);
    const auto w = st::findWords (t);
    REQUIRE (w.size() == 3);
    for (size_t k = 0; k < 3; ++k)
    {
        CHECK (std::abs (w[k].start - starts[k]) < (int) (0.015 * sr));
        CHECK (w[k].end > starts[k] + (int) (0.05 * sr));
        CHECK (w[k].end < starts[k] + (int) (0.2 * sr));
    }
}

TEST_CASE ("BW S4 RISER: lands on the bar line, rises into it, the word after", "[bw][studio]")
{
    auto t = makeTake (2, 120.0);
    word (t.audio, 12000, 0.3);
    const st::Span sel { 11600, 12000 + (int) (0.3 * sr) };
    const double bar = t.samplesPerBar(), beat = t.samplesPerBeat();
    for (int len = 0; len < 6; ++len)
    {
        st::RiserSettings s;
        s.lengthIndex = len;
        s.tone = 0.0f;
        const auto r = st::renderRiser (t, sel, s);
        INFO ("length " << len);
        const double riserBeats = st::RiserSettings::beatsFor (len, 4.0);
        const int lead = juce::jmax (1, (int) std::ceil (riserBeats / 4.0 - 1.0e-9));
        CHECK (r.downbeat == (int) std::llround (lead * bar));
        CHECK (r.audio.getNumSamples() == (int) std::llround (r.bars * bar));
        const int m = (int) std::llround (riserBeats * beat), start = r.downbeat - m;
        // silent before the riser; quiet at its start, loud at its end
        CHECK (rmsOf (r.audio, 0, start) < 1.0e-6);
        CHECK (rmsOf (r.audio, r.downbeat - m / 16, m / 16) > 6.0 * rmsOf (r.audio, start, m / 4));
        // the word, on the downbeat
        CHECK (std::abs (r.audio.getSample (0, r.downbeat + 2000) - t.audio.getSample (0, sel.start + 2000)) < 1.0e-4f);
    }
    // LAND off: the file ends on the downbeat
    st::RiserSettings s;
    s.land = false;
    const auto r = st::renderRiser (t, sel, s);
    CHECK (r.audio.getNumSamples() == r.downbeat);
    CHECK (r.bars == 1);
}

TEST_CASE ("BW S5 RISER: REWIND lowers the pitch before the downbeat, CHOP gates it", "[bw][studio]")
{
    auto t = makeTake (2, 120.0);
    word (t.audio, 12000, 0.5);
    const st::Span sel { 11600, 12000 + (int) (0.5 * sr) };
    st::RiserSettings s;
    s.tone = 0.0f;
    s.curve = 0.2f;
    s.lengthIndex = 2; // a bar
    s.land = false;
    const auto plain = st::renderRiser (t, sel, s);
    s.rewind = 1.0f;
    const auto rewound = st::renderRiser (t, sel, s);
    const int D = plain.downbeat, q = (int) (0.25 * t.samplesPerBar());
    const double early = crossingsPerSecond (rewound.audio, D - 3 * q, q) / crossingsPerSecond (plain.audio, D - 3 * q, q);
    const double late = crossingsPerSecond (rewound.audio, D - q / 8, q / 8) / crossingsPerSecond (plain.audio, D - q / 8, q / 8);
    INFO (early << " " << late);
    CHECK (early < 0.82); // (-6.75 to -3 semitones over that quarter)
    CHECK (late > 0.85);

    s.rewind = 0.0f;
    s.chop = 1.0f;
    const auto chopped = st::renderRiser (t, sel, s);
    // half a beat before the downbeat (1/8 steps): the second half of each step is silent
    const int quietAt = D - (int) std::llround (0.53125 * t.samplesPerBeat()); // 3/4 into a step
    CHECK (rmsOf (chopped.audio, quietAt - 100, 200) < 0.1 * rmsOf (plain.audio, quietAt - 100, 200));
}

TEST_CASE ("BW S6 STUTTER: the repeats on the grid, into the downbeat", "[bw][studio]")
{
    auto t = makeTake (1, 120.0);
    word (t.audio, 4800, 0.4);
    const st::Span sel { 4800, 4800 + (int) (0.4 * sr) };
    st::StutterSettings s;
    s.repeatsIndex = 3;  // 8
    s.divisionIndex = 1; // 1/8
    s.gate = 0.5f;
    auto r = st::renderStutter (t, sel, s);
    const double step = 0.5 * t.samplesPerBeat();
    CHECK (r.downbeat == (int) std::llround (t.samplesPerBar())); // 8 x 1/8 = 4 beats: one bar
    {
        auto t124 = makeTake (1, 124.0); // (a tempo where a bar is not a whole number of samples)
        word (t124.audio, 4800, 0.4);
        CHECK (st::renderStutter (t124, sel, s).bars == 2);
    }
    auto o = onsets (r.audio, 0, r.downbeat + 100);
    REQUIRE (o.size() == 9); // 8 repeats + the word landing
    for (int k = 0; k < 8; ++k)
        CHECK (std::abs (o[(size_t) k] - (r.downbeat - (8 - k) * step)) <= 16.0); // (the test word needs ~13 samples to reach the threshold)
    CHECK (std::abs (o[8] - r.downbeat) <= 16);

    // ACCEL: still from the same start to the downbeat, the steps shorter and shorter
    s.accel = 1.0f;
    r = st::renderStutter (t, sel, s);
    o = onsets (r.audio, 0, r.downbeat + 100);
    REQUIRE (o.size() == 9);
    CHECK (std::abs (o[0] - (r.downbeat - 8 * step)) <= 16.0); // (the test word needs ~13 samples to reach the threshold)
    for (size_t k = 2; k < 8; ++k)
        CHECK (o[k] - o[k - 1] < o[k - 1] - o[k - 2]);

    // PITCH: +1 semitone a repeat, the 8th is 7 semitones up
    s.accel = 0.0f;
    s.pitch = 1.0f;
    s.gate = 1.0f;
    s.land = false;
    r = st::renderStutter (t, sel, s);
    const int n = (int) (0.6 * step);
    const double first = crossingsPerSecond (r.audio, r.downbeat - 8 * (int) step + 200, n);
    const double last = crossingsPerSecond (r.audio, r.downbeat - (int) step + 200, n);
    CHECK (std::abs (last / first - std::exp2 (7.0 / 12.0)) < 0.05);
    CHECK (r.audio.getNumSamples() == r.downbeat);
}

TEST_CASE ("BW S7 PLAY: the render over the output, the knob at 0 or bypassed", "[bw][studio]")
{
    for (int k = 0; k < 2; ++k)
    {
        auto p = makeStudioProc();
        setParam (p->getAmountParameter(), 0.0f);
        if (k == 1)
            setParam (p->getBypassParameterObject(), 1.0f);
        Buffer clip (2, 4000);
        for (int ch = 0; ch < 2; ++ch)
            juce::FloatVectorOperations::fill (clip.getWritePointer (ch), 0.25f, 4000);
        p->getBackwashDsp().preview.play (clip);
        Buffer in (2, 8192);
        in.clear();
        const auto out = play (*p, in, 120.0);
        INFO ("bypassed " << k);
        CHECK (std::abs (out.getSample (0, 100) - 0.25f) < 1.0e-5f);
        CHECK (std::abs (out.getSample (1, 3999) - 0.25f) < 1.0e-5f);
        CHECK (std::abs (out.getSample (0, 4100)) < 1.0e-5f);
        CHECK (! p->getBackwashDsp().preview.isPlaying());
    }
}

TEST_CASE ("BW S8 the take, the selection and the settings come back with the session", "[bw][studio]")
{
    auto p = makeStudioProc();
    auto t = makeTake (2, 97.0);
    word (t.audio, 10000, 0.3);
    word (t.audio, 70000, 0.3, 0.4f, 660.0);
    p->studio.setTake (t);
    p->studio.setSelection ({ 69000, 90000 });
    setParam (p->studio.mode, 1.0f);
    setParam (p->studio.stutterPitch, -5.0f);
    setParam (p->studio.riserLength, 4.0f);
    juce::MemoryBlock state;
    p->getStateInformation (state);

    auto q = makeStudioProc();
    q->setStateInformation (state.getData(), (int) state.getSize());
    const auto& t2 = q->studio.getTake();
    REQUIRE (t2.audio.getNumSamples() == t.audio.getNumSamples());
    CHECK (t2.bars == 2);
    CHECK (std::abs (t2.bpm - 97.0) < 1.0e-6);
    CHECK (std::abs (t2.audio.getSample (0, 10500) - t.audio.getSample (0, 10500)) < 1.0e-4f);
    CHECK (q->studio.getSelection() == st::Span { 69000, 90000 });
    CHECK (q->studio.mode.getIndex() == 1);
    CHECK (std::abs (q->studio.stutterPitch.get() + 5.0f) < 1.0e-4f);
    CHECK (q->studio.riserLength.getIndex() == 4);
    CHECK (q->studio.getWords().size() == 2);

    // an older session (no studio): everything at its default, no take
    auto r = makeStudioProc();
    r->studio.setTake (t);
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    xml->deleteAllChildElementsWithTagName ("studio");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);
    r->setStateInformation (old.getData(), (int) old.getSize());
    CHECK (r->studio.getTake().isEmpty());
    CHECK (r->studio.mode.getIndex() == 0);
}

TEST_CASE ("BW S9 a dropped file becomes the take (resampled, whole bars), and a render is written", "[bw][studio]")
{
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("bw_studio_test");
    dir.deleteRecursively();
    dir.createDirectory();
    // a file at 44.1 kHz with two words
    juce::AudioBuffer<float> f (1, 44100);
    f.clear();
    for (int i = 0; i < 6000; ++i)
        f.setSample (0, 2000 + i, 0.4f * (float) std::sin (0.06 * i));
    for (int i = 0; i < 6000; ++i)
        f.setSample (0, 25000 + i, 0.4f * (float) std::sin (0.06 * i));
    const auto file = dir.getChildFile ("phrase.wav");
    {
        std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream> (file);
        juce::WavAudioFormat wav;
        auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions {}.withSampleRate (44100.0).withNumChannels (1).withBitsPerSample (24));
        REQUIRE (w != nullptr);
        w->writeFromAudioSampleBuffer (f, 0, f.getNumSamples());
    }
    st::StudioState s;
    REQUIRE (s.loadFile (file, sr, 120.0, 4.0).isEmpty());
    CHECK (s.getTake().bars == 1);
    CHECK (s.getTake().audio.getNumSamples() == 96000);
    CHECK (s.getWords().size() == 2);
    CHECK (std::abs (s.getWords()[1].start - (int) (25000 * sr / 44100.0)) < (int) (0.012 * sr));
    const auto r = s.render();
    REQUIRE (r.audio.getNumSamples() > 0);
    const auto out = st::nextFile (dir, r);
    REQUIRE (st::writeWav (r, out));
    CHECK (out.getFileName().startsWith ("Backwash_Riser_120bpm_"));
    CHECK (st::nextFile (dir, r) != out);
    dir.deleteRecursively();
}

TEST_CASE ("BW S10 FX: PITCH keeps the length, the FX stop at the drop, RAMP, ECHO on the grid", "[bw][studio]")
{
    auto t = makeTake (2, 120.0);
    word (t.audio, 12000, 0.5);
    const st::Span sel { 11600, 12000 + (int) (0.5 * sr) };

    // PITCH: +12 = twice the crossings, same number of samples
    {
        auto up = t;
        st::pitchSelection (up, sel, 12.0f);
        const int a = 12000 + 2400, n = 9600;
        const double ratio = crossingsPerSecond (up.audio, a, n) / crossingsPerSecond (t.audio, a, n);
        INFO (ratio);
        CHECK (std::abs (ratio - 2.0) < 0.1);
        CHECK (up.audio.getNumSamples() == t.audio.getNumSamples());
    }

    st::RiserSettings rs;
    rs.tone = 0.0f;
    const auto plain = st::renderRiser (t, sel, rs);
    const int D = plain.downbeat;

    // the FX stop at the downbeat: the landing is the same as without (after 5 ms)
    st::FxSettings fx;
    fx.reverb = 1.0f;
    fx.drive = 0.5f;
    fx.echo = 0.6f;
    auto r = plain;
    st::applyFx (r, t, fx);
    CHECK (allFinite (r.audio));
    CHECK (r.audio.getMagnitude (0, r.audio.getNumSamples()) <= 0.97f);
    const float gainRatio = r.audio.getMagnitude (0, 0, D) > 0.0f ? 1.0f : 0.0f;
    CHECK (gainRatio > 0.0f);
    // (the safety gain may scale everything: compare shapes)
    const double k = rmsOf (plain.audio, D + 2000, 4000) > 0.0 ? rmsOf (r.audio, D + 2000, 4000) / rmsOf (plain.audio, D + 2000, 4000) : 0.0;
    for (int i = D + 2000; i < D + 6000; i += 97)
        CHECK (std::abs (r.audio.getSample (0, i) - (float) k * plain.audio.getSample (0, i)) < 1.0e-3f);
    // ON DROP: they go on
    fx.onDrop = true;
    auto r2 = plain;
    st::applyFx (r2, t, fx);
    double diff = 0.0;
    for (int i = D + 2000; i < D + 6000; ++i)
        diff += std::abs (r2.audio.getSample (0, i) - (float) k * plain.audio.getSample (0, i));
    CHECK (diff > 1.0);

    // RAMP: silent at the start, full at the downbeat
    st::FxSettings ramp;
    ramp.ramp = 1.0f;
    auto r3 = plain;
    st::applyFx (r3, t, ramp);
    const int m = D / 8;
    CHECK (rmsOf (r3.audio, D - m * 7, m) < 0.2 * rmsOf (plain.audio, D - m * 7, m));
    CHECK (rmsOf (r3.audio, D - m / 8, m / 8) > 0.8 * rmsOf (plain.audio, D - m / 8, m / 8));

    // ECHO: a click comes back one grid step later (1/4 = a beat), on the other side
    st::Render click;
    click.sampleRate = sr;
    click.bpm = 120.0;
    click.audio.setSize (2, 96000);
    click.audio.clear();
    click.audio.setSample (0, 1000, 0.5f);
    click.audio.setSample (1, 1000, 0.5f);
    click.downbeat = 96000;
    st::FxSettings echo;
    echo.echo = 1.0f;
    echo.echoGridIndex = 3; // 1/4
    st::applyFx (click, t, echo);
    CHECK (std::abs (click.audio.getSample (0, 1000 + 24000)) > 0.1f);
    CHECK (std::abs (click.audio.getSample (1, 1000 + 24000)) < 1.0e-6f);
    CHECK (std::abs (click.audio.getSample (1, 1000 + 48000)) > 0.02f);
}

TEST_CASE ("BW S12 PHONE: the lows and highs go, the middle stays", "[bw][studio]")
{
    auto t = makeTake (1, 120.0);
    for (double hz : { 100.0, 1000.0, 8000.0 })
    {
        st::Render r;
        r.sampleRate = sr;
        r.bpm = 120.0;
        r.audio.setSize (2, 48000);
        r.audio.clear();
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 48000; ++i)
                r.audio.setSample (ch, i, 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / sr));
        r.downbeat = 48000;
        const double before = rmsOf (r.audio, 24000, 12000);
        st::FxSettings fx;
        fx.phone = 1.0f;
        st::applyFx (r, t, fx);
        const double db = 20.0 * std::log10 (rmsOf (r.audio, 24000, 12000) / before);
        INFO (hz << " Hz: " << db << " dB");
        if (hz == 1000.0)
            CHECK (db > -3.0);
        else
            CHECK (db < -15.0);
    }
}

TEST_CASE ("BW S11 the FX settings come back with the session", "[bw][studio]")
{
    auto p = makeStudioProc();
    setParam (p->studio.fxEcho, 0.4f);
    setParam (p->studio.fxPitch, -3.0f);
    setParam (p->studio.fxEchoGrid, 4.0f);
    setParam (p->studio.fxOnDrop, 1.0f);
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = makeStudioProc();
    q->setStateInformation (state.getData(), (int) state.getSize());
    CHECK (std::abs (q->studio.fxEcho.get() - 0.4f) < 1.0e-4f);
    CHECK (std::abs (q->studio.fxPitch.get() + 3.0f) < 1.0e-4f);
    CHECK (q->studio.fxEchoGrid.getIndex() == 4);
    CHECK (q->studio.fxOnDrop.get());
}

TEST_CASE ("BW S13 THROW: the word where it was in its bar, echoes on the grid, a freeze that holds", "[bw][studio]")
{
    auto t = makeTake (2, 120.0); // a bar = 96000
    const int at = 96000 + 30000; // in the second bar
    word (t.audio, at, 0.1);
    const st::Span sel { at, at + (int) (0.1 * sr) };
    st::ThrowSettings s;
    s.gridIndex = 3; // 1/4 = 24000
    s.tone = 0.0f;
    s.width = 0.0f;
    s.feedback = 0.5f;
    s.lengthIndex = 1; // 2 bars
    auto r = st::renderThrow (t, sel, s);
    CHECK (r.bars == 3);
    CHECK (r.audio.getNumSamples() == 3 * 96000);
    CHECK (r.downbeat == 0);
    // the word at 30000, the same as in the take
    CHECK (std::abs (r.audio.getSample (0, 30000 + 1000) - t.audio.getSample (0, at + 1000)) < 1.0e-4f);
    // echoes a beat apart, each quieter
    const auto o = onsets (r.audio, 0, r.audio.getNumSamples());
    REQUIRE (o.size() >= 4);
    for (size_t k = 1; k < 4; ++k)
        CHECK (std::abs (o[k] - (30000 + (int) k * 24000)) <= 48); // (quieter repeats reach the threshold later)
    CHECK (rmsOf (r.audio, 30000 + 48000, 4800) < rmsOf (r.audio, 30000 + 24000, 4800));
    // nothing cut at the end
    CHECK (std::abs (r.audio.getSample (0, r.audio.getNumSamples() - 1)) < 1.0e-3f);
    // DRY off: no word, only the echoes
    s.dry = false;
    r = st::renderThrow (t, sel, s);
    CHECK (rmsOf (r.audio, 30000, 4800) < 1.0e-6);

    // FREEZE: still sounding a bar after the word (feedback high), not before it
    s.type = st::ThrowSettings::freeze;
    s.feedback = 0.95f;
    s.dry = true;
    r = st::renderThrow (t, sel, s);
    CHECK (allFinite (r.audio));
    CHECK (rmsOf (r.audio, 0, 29000) < 1.0e-6);
    CHECK (rmsOf (r.audio, 30000 + 96000, 9600) > 0.02 * rmsOf (r.audio, 30000, 4800));
}

TEST_CASE ("BW S14 FX ONLY: the same file without the original sound", "[bw][studio]")
{
    auto t = makeTake (1, 120.0);
    word (t.audio, 4800, 0.3);
    const st::Span sel { 4800, 4800 + (int) (0.3 * sr) };
    for (int m = 0; m < 2; ++m)
    {
        st::StudioState s;
        s.setTake (t);
        s.setSelection (sel);
        setParam (s.mode, (float) m); // RISER, STUTTER
        const auto all = s.makeJob().run();
        setParam (s.output, 1.0f);
        const auto fxOnly = s.makeJob().run();
        INFO (m);
        // same length, same drop, named apart
        CHECK (fxOnly.audio.getNumSamples() == all.audio.getNumSamples());
        CHECK (fxOnly.downbeat == all.downbeat);
        CHECK (fxOnly.mode == all.mode + "-FXonly");
        // the word on the drop: in ALL, not in FX ONLY
        CHECK (rmsOf (all.audio, all.downbeat + 2400, 4800) > 0.05);
        CHECK (rmsOf (fxOnly.audio, fxOnly.downbeat + 2400, 4800) < 0.1 * rmsOf (all.audio, all.downbeat + 2400, 4800));
        // the effect itself is there
        CHECK (rmsOf (fxOnly.audio, 0, fxOnly.downbeat) > 1.0e-4);
    }
}

TEST_CASE ("BW S15 presets: each one sets its mode and renders", "[bw][studio]")
{
    st::StudioState s;
    auto t = makeTake (2, 120.0);
    word (t.audio, 12000, 0.3);
    word (t.audio, 60000, 0.3);
    s.setTake (t);
    REQUIRE (st::StudioState::presets().size() >= 20);
    for (const auto& p : st::StudioState::presets())
    {
        INFO (p.name);
        // every ID exists
        for (const auto& [id, v] : p.values)
        {
            bool found = false;
            for (auto* q : s.parameters())
                found = found || q->getParameterID() == id;
            CHECK (found);
        }
        setParam (s.fxEcho, 0.9f); // (a preset resets the FX)
        s.applyPreset (p);
        CHECK (s.mode.getIndex() == p.mode);
        bool echoSet = false;
        for (const auto& [id, v] : p.values)
            echoSet = echoSet || juce::String (id) == "fxEcho";
        if (! echoSet)
            CHECK (s.fxEcho.get() < 1.0e-6f);
        const auto r = s.render();
        CHECK (r.audio.getNumSamples() > 0);
        CHECK (allFinite (r.audio));
        CHECK (r.audio.getMagnitude (0, r.audio.getNumSamples()) <= 0.97f);
        CHECK (r.audio.getMagnitude (0, r.audio.getNumSamples()) > 0.05f);
    }
}

TEST_CASE ("BW S16 GRAB after a stop, refused across a jump", "[bw][studio]")
{
    const double bar = 96000.0;
    auto run = [] (BackwashProcessor& p, int from, int samples, bool playing, double startSample)
    {
        gk::OfflinePlayHead ph;
        ph.bpm = 120.0;
        ph.sampleRate = sr;
        ph.playing = playing;
        p.setPlayHead (&ph);
        Buffer b (2, samples);
        b.clear();
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < samples; ++i)
                b.setSample (ch, i, 0.2f * (float) std::sin (0.05 * (from + i)));
        juce::MidiBuffer midi;
        for (int pos = 0; pos < samples; pos += 512)
        {
            ph.samplePosition = (juce::int64) startSample + pos;
            Buffer view (b.getArrayOfWritePointers(), 2, pos, juce::jmin (512, samples - pos));
            p.processBlock (view, midi);
        }
        p.setPlayHead (nullptr);
    };
    {
        // 3.5 bars played, then stopped for a bar: GRAB 2 bars = bars 2 and 3
        auto p = makeStudioProc();
        run (*p, 0, (int) (3.5 * bar), true, 0.0);
        run (*p, 0, (int) bar, false, 3.5 * bar);
        setParam (p->studio.grabBars, 1.0f);
        INFO (p->grabTake());
        CHECK (p->studio.getTake().bars == 2);
    }
    {
        // a jump (locate) one bar ago: GRAB 2 bars is refused, 1 bar is fine
        auto p = makeStudioProc();
        run (*p, 0, (int) (3.0 * bar), true, 0.0);
        run (*p, 0, (int) (1.5 * bar), true, 16.0 * bar);
        setParam (p->studio.grabBars, 1.0f);
        CHECK (p->grabTake().isNotEmpty());
        CHECK (p->studio.getTake().isEmpty());
        setParam (p->studio.grabBars, 0.0f);
        CHECK (p->grabTake().isEmpty());
        CHECK (p->studio.getTake().bars == 1);
    }
}

TEST_CASE ("BW S17 THROW with DRIFT stays within its file (memory)", "[bw][studio]")
{
    auto t = makeTake (8, 120.0);
    word (t.audio, 0, 15.0); // a selection of the whole 8 bars
    st::ThrowSettings s;
    s.gridIndex = 0;
    s.feedback = 0.97f;
    s.drift = 1.0f;
    s.lengthIndex = 3;
    const auto r = st::renderThrow (t, { 0, t.audio.getNumSamples() }, s);
    CHECK (r.bars == 16);
    CHECK (allFinite (r.audio));
}

TEST_CASE ("BW S18 SWELL: the live effect on the selection, from the bar before", "[bw][studio]")
{
    auto p = makeStudioProc();
    setParam (p->getAmountParameter(), 0.8f);
    auto t = makeTake (2, 120.0);
    word (t.audio, 96000 + 12000, 0.3); // in the second bar
    p->studio.setTake (t);
    const st::Span sel { 96000 + 12000, 96000 + 12000 + (int) (0.3 * sr) };
    p->studio.setSelection (sel);
    setParam (p->studio.mode, 3.0f); // SWELL
    const auto all = p->studio.makeJob().run();
    REQUIRE (all.audio.getNumSamples() > 0);
    CHECK (all.mode == "Swell");
    CHECK (all.downbeat > 0);
    CHECK (all.downbeat % 96000 == 0); // whole bars of swell before the word's bar
    const int wordAt = all.downbeat + 12000;
    // the swell rises before the word, the word is there
    CHECK (rmsOf (all.audio, wordAt - 4800, 4000) > 1.0e-3);
    CHECK (rmsOf (all.audio, wordAt + 2400, 4800) > 0.05);
    // FX ONLY: same file, no word
    setParam (p->studio.output, 1.0f);
    const auto fx = p->studio.makeJob().run();
    CHECK (fx.audio.getNumSamples() == all.audio.getNumSamples());
    CHECK (rmsOf (fx.audio, wordAt - 4800, 4000) > 1.0e-3);
    CHECK (rmsOf (fx.audio, wordAt + 2400, 4800) < 0.5 * rmsOf (all.audio, wordAt + 2400, 4800));
}

TEST_CASE ("BW S19 REC: from the next bar line until STOP, what was recorded becomes the take", "[bw][studio][rec]")
{
    using RS = BackwashProcessor::RecordStatus;
    const int bar = 96000; // 120 BPM, 4/4
    gk::OfflinePlayHead ph;
    ph.bpm = 120.0;
    ph.sampleRate = sr;
    juce::MidiBuffer midi;
    // plays `in` from sample `from` (the song's position `at`), polling REC after each block;
    // `stopAt`: the song's sample where STOP is clicked (-1: never)
    auto run = [&] (BackwashProcessor& p, const Buffer& in, int at, int samples, bool playing, int stopAt = -1)
    {
        ph.playing = playing;
        p.setPlayHead (&ph);
        RS last;
        for (int pos = 0; pos < samples; pos += 512)
        {
            const int n = juce::jmin (512, samples - pos);
            ph.samplePosition = at + pos;
            Buffer b (2, n);
            for (int ch = 0; ch < 2; ++ch)
                b.copyFrom (ch, 0, in, ch, juce::jmin (at + pos, in.getNumSamples() - n), n);
            p.processBlock (b, midi);
            if (stopAt >= 0 && at + pos + n >= stopAt && p.pollRecordState() == RS::recording)
                return p.stopRecord();
            last = p.pollRecord();
            if (last.state == RS::done || last.state == RS::failed)
                return last;
        }
        p.setPlayHead (nullptr);
        return last;
    };
    // the input: a word in bar 3 (from 2.125 bars) and one in bar 4 (3.125)
    Buffer in (2, 12 * bar);
    in.clear();
    word (in, 2 * bar + bar / 8, 0.4);
    word (in, 3 * bar + bar / 8, 0.4);
    {
        // stopped: REC waits; then playing from 1.5 bars, starts at bar 2; STOP at 3.5 bars:
        // the take = bars 3 and 4, the second half silent (padded)
        auto p = makeStudioProc();
        p->startRecord();
        CHECK (run (*p, in, 0, 1024, false).state == RS::waiting);
        const auto st = run (*p, in, (int) (1.5 * bar), 3 * bar, true, (int) (3.5 * bar));
        INFO (st.error);
        REQUIRE (st.state == RS::done);
        const auto& t = p->studio.getTake();
        CHECK (t.source == "REC");
        CHECK (t.bars == 2);
        REQUIRE (t.audio.getNumSamples() == 2 * bar);
        CHECK (t.audio.getMagnitude (0, bar / 8 + 2000, 4000) > 0.2f);        // the first word, in place
        CHECK (t.audio.getMagnitude (0, bar + bar / 8 + 2000, 4000) > 0.05f); // the second, cut by STOP
        CHECK (t.audio.getMagnitude (0, 0, bar / 8 - 1000) < 0.001f);
        CHECK (t.audio.getMagnitude (0, (int) (1.55 * bar), bar / 4) < 1.0e-6f); // after STOP: silence
        CHECK (! p->isRecording());
    }
    {
        // the playing stops in the middle: what was recorded is kept (1 bar)
        auto p = makeStudioProc();
        p->startRecord();
        run (*p, in, (int) (1.9 * bar), (int) (0.7 * bar), true);
        CHECK (p->pollRecordState() == RS::recording);
        const auto st = run (*p, in, 0, 1024, false);
        INFO (st.error);
        CHECK (st.state == RS::done);
        CHECK (p->studio.getTake().bars == 1);
    }
    {
        // STOP before the first bar line: nothing, the take stays as it was
        auto p = makeStudioProc();
        p->startRecord();
        const auto st = run (*p, in, (int) (1.2 * bar), (int) (0.3 * bar), true, (int) (1.4 * bar));
        CHECK (st.state == RS::off);
        CHECK (p->studio.getTake().isEmpty());
        CHECK (! p->isRecording());
    }
    {
        // never stopped: ends by itself at 8 bars
        auto p = makeStudioProc();
        p->startRecord();
        const auto st = run (*p, in, 0, 11 * bar, true);
        INFO (st.error);
        CHECK (st.state == RS::done);
        CHECK (p->studio.getTake().bars == 8);
    }
}
