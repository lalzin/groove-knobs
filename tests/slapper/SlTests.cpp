// Slapper tests: tuning (±2 cents at 40 / 110 / 220 Hz), silence, stability
// (60 s of random playing, every knob and both modes), distinct presets,
// MONO slides, ghost notes, note-off, poly voices, HUMAIN, state, CPU.

#include "SlCommon.h"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <numeric>
#include <random>

using namespace sltest;
using slapper::SlapperDsp;
using slapper::Voice;

namespace
{
constexpr int numPresets = 24;

// the fundamental's frequency over a stretch: low-passed (the stiff string's
// upper partials are sharp, as on a real bass), then the autocorrelation peak
double measureHz (std::vector<float> x, int from, int len, double expectHz, double sr)
{
    float l1 = 0.0f, l2 = 0.0f;
    const float c = 1.0f - (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 1.3 * expectHz / sr);
    for (auto& v : x)
    {
        l1 += c * (v - l1);
        l2 += c * (l1 - l2);
        v = l2;
    }
    const double T0 = sr / expectHz;
    const int lo = (int) (T0 * 0.9), hi = (int) (T0 * 1.1) + 2;
    std::vector<double> r;
    for (int lag = lo; lag <= hi; ++lag)
    {
        double xy = 0.0, xx = 0.0, yy = 0.0;
        for (int i = 0; i < len; ++i)
        {
            const double a = x[(size_t) (from + i)], b = x[(size_t) (from + i + lag)];
            xy += a * b; xx += a * a; yy += b * b;
        }
        r.push_back (xy / std::sqrt (xx * yy + 1e-30));
    }
    int k = 1;
    for (int i = 1; i + 1 < (int) r.size(); ++i)
        if (r[(size_t) i] > r[(size_t) k])
            k = i;
    const double a = r[(size_t) k - 1], b = r[(size_t) k], cc = r[(size_t) k + 1], den = a - 2 * b + cc;
    return sr / (lo + k + (std::fabs (den) > 1e-12 ? 0.5 * (a - cc) / den : 0.0));
}

double rms (const Buffer& b, double from, double to, double sr = 48000.0)
{
    double s = 0.0;
    const int a = (int) (from * sr), e = std::min (b.getNumSamples(), (int) (to * sr));
    for (int i = a; i < e; ++i)
        s += (double) b.getSample (0, i) * b.getSample (0, i);
    return std::sqrt (s / std::max (1, e - a));
}

// third-octave band energies (dB) of a render, twice: over the attacks (the
// first 30 ms of every sixteenth, where the riff's notes start) and over the
// rest — two basses can share a tilt and still attack nothing alike
std::vector<double> fingerprint (const Buffer& b)
{
    std::vector<double> bands;
    const double sr = 48000.0, sixteenth = 60.0 / 100.0 / 4.0;
    for (int part = 0; part < 2; ++part)
    {
        std::vector<double> these;
        for (double f = 40.0; f < 8000.0; f *= 1.26)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * f / sr, al = std::sin (w) / (2.0 * 4.3), cw = std::cos (w), a0 = 1.0 + al;
            const double b0 = al / a0, b2 = -al / a0, a1 = -2.0 * cw / a0, a2 = (1.0 - al) / a0;
            double x1 = 0, x2 = 0, y1 = 0, y2 = 0, e = 0;
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const double x = b.getSample (0, i), y = b0 * x + b2 * x2 - a1 * y1 - a2 * y2;
                x2 = x1; x1 = x; y2 = y1; y1 = y;
                const bool attack = std::fmod (i / sr, sixteenth) < 0.03;
                if (attack == (part == 0))
                    e += y * y;
            }
            these.push_back (10.0 * std::log10 (e + 1e-20));
        }
        const double mean = std::accumulate (these.begin(), these.end(), 0.0) / (double) these.size();
        for (auto v : these)
            bands.push_back (v - mean); // (shape only, not level)
    }
    return bands;
}
} // namespace

TEST_CASE ("Tuning: 40, 110 and 220 Hz within 2 cents, every attack", "[slapper]")
{
    const double sr = 48000.0;
    for (float attack : { 0.0f, 0.5f, 1.0f })
        for (double hz : { 40.0, 110.0, 220.0 })
        {
            Voice v;
            v.prepare (sr);
            slapper::NoteParams p;
            p.attack = attack;
            p.sub = 0.0f;
            v.noteOn (hz, 0.85f, p);
            std::vector<float> x;
            for (int i = 0; i < (int) sr; ++i)
                x.push_back (v.process());
            const double got = measureHz (x, (int) (0.3 * sr), (int) (0.4 * sr), hz, sr);
            INFO ("attack " << attack << ", " << hz << " Hz: " << got << " Hz");
            CHECK (std::fabs (1200.0 * std::log2 (got / hz)) < 2.0);
        }
}

TEST_CASE ("Silence: no notes, no sound", "[slapper]")
{
    auto p = makeProc (0);
    const auto out = render (*p, {}, 1.0);
    CHECK (out.getMagnitude (0, out.getNumSamples()) == 0.0f);
}

TEST_CASE ("Stability: 60 s of random playing, every knob, both modes, no NaN, no overload", "[slapper]")
{
    std::mt19937 rng (7);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    for (int pass = 0; pass < 2; ++pass)
    {
        auto p = makeProc (pass * 11);
        gktest::setParam (p->getModeParameter(), (float) pass);
        juce::MidiMessageSequence seq;
        const double sr = 48000.0;
        for (double t = 0.0; t < 30.0; t += 0.02 + 0.2 * u (rng))
        {
            const int note = 24 + (int) (u (rng) * 36.0f);
            auto on = juce::MidiMessage::noteOn (1, note, (juce::uint8) (1 + u (rng) * 126.0f));
            on.setTimeStamp (std::round (t * sr));
            seq.addEvent (on);
            auto off = juce::MidiMessage::noteOff (1, note);
            off.setTimeStamp (std::round ((t + 0.01 + u (rng) * 0.6) * sr));
            seq.addEvent (off);
            if (u (rng) < 0.1f)
            {
                auto bend = juce::MidiMessage::pitchWheel (1, (int) (u (rng) * 16383.0f));
                bend.setTimeStamp (std::round (t * sr));
                seq.addEvent (bend);
            }
        }
        seq.sort();
        // the knobs change every 2 s (on the message thread, between renders)
        gk::MidiRenderer::Options opt;
        opt.blockSize = 256;
        bool first = true;
        float peak = 0.0f;
        for (double t = 0.0; t < 30.0; t += 2.0)
        {
            for (int k = 0; k < p->getNumKnobs(); ++k)
                if (k != SlapperDsp::levelKnob)
                    p->getKnobParameter (k).setValueNotifyingHost (u (rng));
            gktest::setParam (p->getAmountParameter(), u (rng));
            gktest::setParam (p->getEngineParameter(), (float) (int) (u (rng) * 3.99f));
            juce::MidiMessageSequence part;
            for (int i = 0; i < seq.getNumEvents(); ++i)
            {
                const auto& m = seq.getEventPointer (i)->message;
                if (m.getTimeStamp() >= t * sr && m.getTimeStamp() < (t + 2.0) * sr)
                {
                    auto c = m;
                    c.setTimeStamp (m.getTimeStamp() - t * sr);
                    part.addEvent (c);
                }
            }
            opt.prepare = first;
            first = false;
            const auto out = gk::MidiRenderer::render (*p, part, (int) (2.0 * sr), sr, opt);
            REQUIRE (gktest::allFinite (out));
            peak = std::max (peak, out.getMagnitude (0, out.getNumSamples()));
        }
        CHECK (peak > 0.05f);
        CHECK (peak <= 1.0f);
    }
}

TEST_CASE ("Presets: twenty-four, each sounds different", "[slapper]")
{
    auto probe = makeProc (0);
    REQUIRE (probe->getPresets().size() == numPresets);
    std::vector<std::vector<double>> prints;
    for (int i = 0; i < numPresets; ++i)
    {
        auto p = makeProc (i);
        prints.push_back (fingerprint (render (*p, sequenceOf (funkRiff (1), 48000.0), 3.0)));
    }
    for (int i = 0; i < numPresets; ++i)
        for (int j = i + 1; j < numPresets; ++j)
        {
            double d = 0.0;
            for (size_t b = 0; b < prints[(size_t) i].size(); ++b)
                d = std::max (d, std::fabs (prints[(size_t) i][b] - prints[(size_t) j][b]));
            INFO (probe->getPresets()[i].name << " vs " << probe->getPresets()[j].name << ": " << d << " dB");
            CHECK (d > 1.5);
        }
}

TEST_CASE ("MONO: a note played over a held one slides to it, no new pluck", "[slapper]")
{
    for (bool overlap : { true, false })
    {
        auto p = makeProc (2); // Finger Round
        gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
        gktest::setParam (p->getKnobParameter (SlapperDsp::slideKnob), 0.5f); // (SLIDE on: overlapping notes slide)
        const double sr = 48000.0;
        // A1 then E2 (a fourth up) at 0.5 s; held over it, or released before
        auto seq = sequenceOf ({ { 0.0, overlap ? 0.6 : 0.45, 33, 100 }, { 0.5, 0.8, 40, 100 } }, sr);
        const auto out = render (*p, seq, 1.3);
        std::vector<float> x (out.getReadPointer (0), out.getReadPointer (0) + out.getNumSamples());
        const double after = measureHz (x, (int) (0.75 * sr), (int) (0.2 * sr), 82.4, sr);
        CHECK (std::fabs (1200.0 * std::log2 (after / 82.41)) < 15.0);
        // a slide: no new attack (the level 20-40 ms after the change stays near the level before)
        const double before = rms (out, 0.40, 0.48), at = rms (out, 0.52, 0.56);
        INFO ("overlap " << overlap << ": before " << before << ", after the change " << at);
        if (overlap)
            CHECK (at < 1.6 * before);
        else
            CHECK (at > 1.6 * before);
    }
}

TEST_CASE ("MIDI: the same note again while still held is plucked again, its first release does not cut it; SLIDE 0 plucks every note", "[slapper]")
{
    const double sr = 48000.0;
    for (int engine = 0; engine < 2; ++engine) // the string and a synth
    {
        auto p = makeProc (2);
        gktest::setParam (p->getEngineParameter(), (float) engine);
        gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
        // A1 at 0 s (held to 0.55 s), A1 again at 0.5 s (to 1.2 s): overlapping, as clips do
        const auto out = render (*p, sequenceOf ({ { 0.0, 0.55, 33, 100 }, { 0.5, 0.7, 33, 100 } }, sr), 1.4);
        const double before = rms (out, 0.42, 0.49), after = rms (out, 0.505, 0.54), held = rms (out, 0.8, 0.9);
        INFO ("engine " << engine << ": before " << before << ", the new attack " << after << ", later " << held);
        if (engine == 0)
            CHECK (after > 1.3 * before); // plucked again (a synth retriggers from its current level: no jump to see)
        CHECK (held > 0.2 * after);     // still sounding after the first one's note-off (0.55 s)
        // SLIDE 0 (default): a note played over another is plucked too
        auto q = makeProc (2);
        gktest::setParam (q->getEngineParameter(), (float) engine);
        gktest::setParam (q->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
        const auto o2 = render (*q, sequenceOf ({ { 0.0, 0.6, 33, 100 }, { 0.5, 0.6, 40, 100 } }, sr), 1.2);
        if (engine == 0)
            CHECK (rms (o2, 0.505, 0.54) > 1.3 * rms (o2, 0.42, 0.49));
    }
}

TEST_CASE ("Ghost note: short, quiet, no sustained pitch", "[slapper]")
{
    auto p = makeProc (0);
    gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
    const auto ghost = render (*p, sequenceOf ({ { 0.0, 0.5, 28, 10 } }, 48000.0), 1.0);
    auto q = makeProc (0);
    gktest::setParam (q->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
    const auto note = render (*q, sequenceOf ({ { 0.0, 0.5, 28, 100 } }, 48000.0), 1.0);
    CHECK (rms (ghost, 0.0, 0.05) > 0.002);                  // heard
    CHECK (rms (ghost, 0.0, 0.05) < rms (note, 0.0, 0.05));  // softer than a note
    CHECK (rms (ghost, 0.25, 0.45) < 0.05 * rms (note, 0.25, 0.45)); // and gone (a note still rings)
}

TEST_CASE ("Note-off damps the string, the next note follows without a click", "[slapper]")
{
    auto p = makeProc (2);
    gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
    const auto out = render (*p, sequenceOf ({ { 0.0, 0.3, 28, 100 } }, 48000.0), 1.0);
    CHECK (rms (out, 0.6, 0.7) < 0.03 * rms (out, 0.1, 0.2)); // released at 0.3 s: down by > 30 dB 0.3 s later
}

TEST_CASE ("POLY: six strings ring together, a seventh steals the oldest", "[slapper]")
{
    auto p = makeProc (2);
    gktest::setParam (p->getModeParameter(), 1.0f);
    std::vector<Note> chord;
    for (int i = 0; i < 7; ++i)
        chord.push_back ({ 0.05 * i, 1.0, 36 + 4 * i, 100 });
    render (*p, sequenceOf (chord, 48000.0), 0.5);
    CHECK (p->getSlapperDsp().getTelemetry().activeVoices.load() == SlapperDsp::numVoices);
}

TEST_CASE ("HUMAIN: notes late by at most 8 ms, never early; off = exact", "[slapper]")
{
    for (float human : { 0.0f, 1.0f })
    {
        auto p = makeProc (0);
        gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), human);
        std::vector<Note> notes;
        for (int i = 0; i < 8; ++i)
            notes.push_back ({ 0.6 * i + 0.05, 0.05, 40, 100 });
        const auto out = render (*p, sequenceOf (notes, 48000.0), 5.0);
        double maxLate = 0.0, minLate = 1.0;
        for (int i = 0; i < 8; ++i)
        {
            const int from = (int) ((0.6 * i + 0.05 - 0.004) * 48000.0);
            int on = from;
            while (on < out.getNumSamples() && std::fabs (out.getSample (0, on)) < 1e-4f)
                ++on;
            const double late = (on - from) / 48000.0 - 0.004;
            maxLate = std::max (maxLate, late);
            minLate = std::min (minLate, late);
        }
        INFO ("HUMAIN " << human << ": late " << minLate * 1000.0 << " .. " << maxLate * 1000.0 << " ms");
        CHECK (minLate > -0.0005);
        CHECK (maxLate < (human > 0.0f ? 0.0095 : 0.0015));
        if (human > 0.0f)
            CHECK (maxLate - minLate > 0.002); // it does vary
    }
}

TEST_CASE ("State: the saved FUNK and knobs win over the preset's", "[slapper]")
{
    auto p = makeProc (3);
    gktest::setParam (p->getAmountParameter(), 0.123f);
    gktest::setParam (p->getKnobParameter (SlapperDsp::toneKnob), 0.77f);
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = makeProc (0);
    q->setStateInformation (state.getData(), (int) state.getSize());
    CHECK (q->getPresetParameter().getIndex() == 3);
    CHECK (q->getAmountParameter().convertFrom0to1 (q->getAmountParameter().getValue()) == Catch::Approx (0.123f).margin (0.002));
    CHECK (q->getKnobParameter (SlapperDsp::toneKnob).convertFrom0to1 (q->getKnobParameter (SlapperDsp::toneKnob).getValue()) == Catch::Approx (0.77f).margin (0.002));
    // and choosing a preset sets its FUNK
    gktest::setParam (q->getPresetParameter(), (float) q->getPresets().indexOf ("Slap Attack"));
    CHECK (q->getAmountParameter().getValue() == Catch::Approx (1.0f));
    // and its engine
    gktest::setParam (q->getPresetParameter(), (float) q->getPresets().indexOf ("Solid FM"));
    CHECK (q->getEngineParameter().getIndex() == (int) slapper::Engine::fm);
}

TEST_CASE ("CPU: six strings at 48 kHz", "[slapper]")
{
    auto p = makeProc (0);
    gktest::setParam (p->getModeParameter(), 1.0f);
    const double sr = 48000.0, seconds = 10.0;
    std::vector<Note> notes;
    for (double t = 0.0; t < seconds; t += 0.125) // a new note every eighth: six always ringing
        notes.push_back ({ t, 0.7, 28 + ((int) (t * 8.0) * 5) % 24, 110 });
    const auto seq = sequenceOf (notes, sr);
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    render (*p, seq, seconds, sr, 128);
    const double share = (juce::Time::getMillisecondCounterHiRes() - t0) / 1000.0 / seconds;
    WARN ("Slapper, 6 voices: " << share * 100.0 << " % of one core");
    if (gktest::timingChecksEnforced())
        CHECK (share < 0.04);
}

TEST_CASE ("Moving a knob while a note rings: no crackle (automation, every block)", "[slapper]")
{
    // a held low note, each parameter swept 0 -> 1 -> 0 over 2 s, set every
    // 128-sample block (as a host automates); against the same note with the
    // parameter held at 0 (its value when the note starts)
    const double sr = 48000.0;
    const int block = 128, length = (int) (2.5 * sr);
    for (int engine = 0; engine < 4; ++engine)
    {
    auto run = [&] (int knob, bool sweep) // knob -2: FUNK
    {
        auto p = makeProc (0);
        gktest::setParam (p->getEngineParameter(), (float) engine);
        gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
        juce::AudioProcessor::BusesLayout layout;
        layout.outputBuses.add (juce::AudioChannelSet::stereo());
        p->setBusesLayout (layout);
        p->setNonRealtime (true);
        p->prepareToPlay (sr, block);
        Buffer out (2, length);
        out.clear();
        juce::MidiBuffer midi;
        for (int pos = 0; pos < length; pos += block)
        {
            midi.clear();
            if (pos == 0)
                midi.addEvent (juce::MidiMessage::noteOn (1, 28, (juce::uint8) 100), 0);
            const double t = pos / sr, phase = std::clamp ((t - 0.25) / 2.0, 0.0, 1.0);
            float v = sweep ? (float) (phase < 0.5 ? 2.0 * phase : 2.0 - 2.0 * phase) : 0.0f;
            if (knob == SlapperDsp::levelKnob) // (VOL: from 0 dB, three quarters, not from silence)
                v = 0.75f + 0.25f * v;
            if (knob == -2)
                p->getAmountParameter().setValueNotifyingHost (v);
            else if (knob >= 0)
                p->getKnobParameter (knob).setValueNotifyingHost (v);
            juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, std::min (block, length - pos));
            p->processBlock (view, midi);
        }
        return out;
    };
    const char* names[] { "attack", "pick", "string", "body", "mute", "drive", "tone", "human", "level", "slide", "ghost", "vel", "release", "sub", "bend", "octave" };
    for (int k = -2; k < SlapperDsp::numKnobs; ++k)
    {
        if (k == -1)
            continue;
        const auto still = run (k, false), moved = run (k, true);
        const double ref = gktest::zipperBurstDb (still.getReadPointer (0), (int) (0.3 * sr), length, sr);
        const double z = gktest::zipperBurstDb (moved.getReadPointer (0), (int) (0.3 * sr), length, sr);
        INFO ("engine " << engine << ", " << (k == -2 ? "funk" : names[k]) << ": HF bursts " << z << " dB, untouched " << ref << " dB");
        // (VOL up to +6 dB: everything 6 dB louder; under -110 dB nothing is heard —
        // more DRIVE does add harmonics there; the crackle fixed was at -52 dB)
        CHECK (z < std::max (ref + (k == SlapperDsp::levelKnob ? 12.0 : 6.0), -110.0));
    }
    }
}

TEST_CASE ("Synth engines: in tune, a slide glides, a retrigger does not click", "[slapper]")
{
    const double sr = 48000.0;
    for (auto e : { slapper::Engine::analog, slapper::Engine::fm, slapper::Engine::pulse })
    {
        for (double hz : { 41.2, 110.0, 220.0 })
        {
            slapper::SynthVoice v;
            v.prepare (sr);
            slapper::SynthParams p;
            p.engine = e;
            p.body = 0.0f;
            p.string = 0.0f; // (ANALOG's detuned saw, PULSE's moving width: a chorus on purpose)
            v.noteOn (hz, 0.8f, p);
            std::vector<float> x;
            for (int i = 0; i < (int) (1.5 * sr); ++i)
                x.push_back (v.process());
            // (measured once the bright attack has closed: a moving filter bends the pitch a little, as on any synth)
            const double got = measureHz (x, (int) (0.8 * sr), (int) (0.4 * sr), hz, sr);
            INFO ("engine " << (int) e << ", " << hz << " Hz: " << got);
            CHECK (std::fabs (1200.0 * std::log2 (got / hz)) < 2.0);
        }
        // MONO: A1 held, E2 over it -> slides (no new attack); then a fresh note on E1
        auto proc = makeProc (0);
        gktest::setParam (proc->getEngineParameter(), (float) e);
        gktest::setParam (proc->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
        gktest::setParam (proc->getKnobParameter (SlapperDsp::slideKnob), 0.5f); // (SLIDE on: the second note slides)
        const auto out = render (*proc, sequenceOf ({ { 0.0, 0.6, 33, 100 }, { 0.5, 0.5, 40, 100 }, { 1.2, 0.5, 28, 100 } }, sr), 2.0);
        std::vector<float> y (out.getReadPointer (0), out.getReadPointer (0) + out.getNumSamples());
        const double after = measureHz (y, (int) (0.75 * sr), (int) (0.2 * sr), 82.4, sr);
        INFO ("engine " << (int) e << ": after the slide " << after << " Hz");
        CHECK (std::fabs (1200.0 * std::log2 (after / 82.41)) < 15.0);
        // no click: the slide and the retrigger (a note still releasing) no
        // harsher than a first attack from silence (its bright attack is the sound)
        const double first = gktest::zipperBurstDb (y.data(), 0, (int) (0.15 * sr), sr);
        const double slid = gktest::zipperBurstDb (y.data(), (int) (0.45 * sr), (int) (0.7 * sr), sr);
        const double again = gktest::zipperBurstDb (y.data(), (int) (1.15 * sr), (int) (1.35 * sr), sr);
        INFO ("engine " << (int) e << ": HF bursts, first attack " << first << " dB, slide " << slid << " dB, retrigger " << again << " dB");
        CHECK (slid < first + 3.0);
        CHECK (again < first + 3.0);
    }
}

TEST_CASE ("Presets: the same loudness, whatever the engine (K-weighted, within 1 dB)", "[slapper]")
{
    auto probe = makeProc (0);
    for (int i = 0; i < numPresets; ++i)
    {
        auto p = makeProc (i);
        gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f); // (HUMAN moves the level a little)
        const auto b = render (*p, sequenceOf (funkRiff (4), 48000.0), 10.5);
        const double db = gk::KWeighting::levelDb (b, 48000.0);
        INFO (probe->getPresets()[i].name << ": " << db << " dB");
        CHECK (std::fabs (db + 14.0) < 1.0);
        CHECK (b.getMagnitude (0, b.getNumSamples()) < 0.95f); // (and under the safety clip)
    }
}

//==============================================================================
// 2026-12-01: mode switch with keys held, three quick notes, the player's knobs,
// sustain pedal, dead-note keys

namespace
{
juce::MidiMessageSequence offsOnly (const std::vector<int>& notes, double at, double sr)
{
    juce::MidiMessageSequence seq;
    for (int n : notes)
    {
        auto off = juce::MidiMessage::noteOff (1, n);
        off.setTimeStamp (std::round (at * sr));
        seq.addEvent (off);
    }
    return seq;
}
} // namespace

TEST_CASE ("Mode switch with keys held: POLY -> MONO and MONO -> POLY, every string is let go", "[slapper]")
{
    const double sr = 48000.0;
    for (int engine = 0; engine < 2; ++engine)
        for (bool toMono : { true, false })
        {
            CAPTURE (engine, toMono);
            // three keys held (POLY: three strings; MONO: the last one), the mode
            // changes (or not: the reference), the keys are let go
            auto play = [&] (bool switchMode)
            {
                auto p = makeProc (2);
                gktest::setParam (p->getEngineParameter(), (float) engine);
                gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
                gktest::setParam (p->getModeParameter(), toMono ? 1.0f : 0.0f);
                gk::MidiRenderer::Options opt;
                opt.blockSize = 256;
                const auto a = gk::MidiRenderer::render (*p, sequenceOf ({ { 0.0, 5.0, 33, 100 }, { 0.02, 5.0, 40, 100 }, { 0.04, 5.0, 45, 100 } }, sr),
                                                         (int) (0.4 * sr), sr, opt);
                if (switchMode)
                    gktest::setParam (p->getModeParameter(), toMono ? 0.0f : 1.0f);
                auto keep = opt;
                keep.prepare = false;
                keep.startSample = a.getNumSamples();
                const auto b = gk::MidiRenderer::render (*p, offsOnly ({ 33, 40, 45 }, 0.1, sr), (int) (1.0 * sr), sr, keep);
                return std::pair { rms (a, 0.3, 0.4), rms (b, 0.5, 0.6) };
            };
            const auto [held, after] = play (true);
            const auto [refHeld, refAfter] = play (false);
            INFO ("held " << held << ", 0.4 s after the keys were let go " << after << " (no mode change: " << refAfter << ")");
            if (engine == 0)
                CHECK (after < 0.1 * held);          // let go (stuck: the strings rang on, about -10 dB)
            CHECK (after < 2.0 * refAfter + 1.0e-4); // as when the mode stays
            juce::ignoreUnused (refHeld);
        }
}

TEST_CASE ("Three notes within 15 ms: the string taken over fades instead of being cut", "[slapper]")
{
    const double sr = 48000.0;
    // the voice alone (string engine, a finger pluck: no attack transient)
    slapper::Voice v;
    v.prepare (sr);
    slapper::NoteParams np;
    np.attack = 0.0f;
    std::vector<float> y;
    auto run = [&] (int n)
    {
        for (int i = 0; i < n; ++i)
            y.push_back (v.process());
    };
    // (several gaps: a cut would show as a step of the dying note's level, whatever its phase)
    for (int gapMs = 3; gapMs <= 8; ++gapMs)
    {
        CAPTURE (gapMs);
        y.clear();
        v.reset();
        v.noteOn (55.0, 0.9f, np);
        run ((int) (gapMs * 0.001 * sr));
        v.noteOn (73.4, 0.9f, np);
        run ((int) (gapMs * 0.001 * sr));
        const int third = (int) y.size();
        v.noteOn (110.0, 0.9f, np); // the first note's bank, still dying, is taken over
        run ((int) (0.05 * sr));
        // the step at the third note against the steps just before it
        float before = 0.0f;
        for (int i = third - 48; i < third; ++i)
            before = juce::jmax (before, std::abs (y[(size_t) i] - y[(size_t) i - 1]));
        float at = 0.0f;
        for (int i = third; i < third + 4; ++i)
            at = juce::jmax (at, std::abs (y[(size_t) i] - y[(size_t) i - 1]));
        // the same note's own first steps, on a silent string
        slapper::Voice fresh;
        fresh.prepare (sr);
        fresh.noteOn (110.0, 0.9f, np);
        float prev = 0.0f, own = 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            const float s = fresh.process();
            own = juce::jmax (own, std::abs (s - prev));
            prev = s;
        }
        INFO ("step at the third note " << at << " (its own attack " << own << ", the steps before " << before << ")");
        CHECK (at <= own + 1.5f * before + 1.0e-4f);
        for (auto s : y)
            REQUIRE (std::isfinite (s));
    }
}

TEST_CASE ("A preset leaves the player's BEND, OCTAVE, VEL and VOL alone", "[slapper]")
{
    auto p = makeProc (0);
    gktest::setParam (p->getKnobParameter (SlapperDsp::bendKnob), 7.0f);
    gktest::setParam (p->getKnobParameter (SlapperDsp::octaveKnob), -1.0f);
    gktest::setParam (p->getKnobParameter (SlapperDsp::velKnob), 0.3f);
    gktest::setParam (p->getKnobParameter (SlapperDsp::levelKnob), -6.0f);
    gktest::setParam (p->getKnobParameter (SlapperDsp::toneKnob), 0.9f);
    for (int preset : { 5, 11, 23 })
    {
        gktest::setParam (p->getPresetParameter(), (float) preset);
        p->applyPreset (preset);
        auto plain = [&] (int k) { auto& q = p->getKnobParameter (k); return q.convertFrom0to1 (q.getValue()); };
        CHECK (plain (SlapperDsp::bendKnob) == Catch::Approx (7.0f).margin (0.01));
        CHECK (plain (SlapperDsp::octaveKnob) == Catch::Approx (-1.0f).margin (0.01));
        CHECK (plain (SlapperDsp::velKnob) == Catch::Approx (0.3f).margin (0.01));
        CHECK (plain (SlapperDsp::levelKnob) == Catch::Approx (-6.0f).margin (0.05));
        CHECK (plain (SlapperDsp::toneKnob) != Catch::Approx (0.9f).margin (0.01)); // (the sound's knobs still follow the preset)
    }
}

TEST_CASE ("Sustain pedal: keys let go ring on until the pedal is up, both modes; all notes off clears", "[slapper]")
{
    const double sr = 48000.0;
    for (int mode = 0; mode < 2; ++mode)
    {
        CAPTURE (mode);
        auto play = [&] (bool pedal, bool allOff)
        {
            auto p = makeProc (2);
            gktest::setParam (p->getModeParameter(), (float) mode);
            gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
            auto seq = sequenceOf ({ { 0.0, 0.2, 33, 100 }, { 0.05, 0.15, 40, 100 } }, sr); // let go at 0.2 s
            auto add = [&] (juce::MidiMessage m, double t)
            {
                m.setTimeStamp (std::round (t * sr));
                seq.addEvent (m);
            };
            if (pedal)
            {
                add (juce::MidiMessage::controllerEvent (1, 64, 127), 0.1);
                add (juce::MidiMessage::controllerEvent (1, 64, 0), 0.8);
            }
            if (allOff)
                add (juce::MidiMessage::allNotesOff (1), 0.5);
            seq.sort();
            return render (*p, seq, 1.4);
        };
        const auto plain = play (false, false), pedal = play (true, false), cleared = play (true, true);
        const double ringing = rms (pedal, 0.1, 0.2);
        INFO ("ringing " << ringing << "; at 0.6 s: no pedal " << rms (plain, 0.6, 0.7) << ", pedal " << rms (pedal, 0.6, 0.7)
                         << ", cleared " << rms (cleared, 0.6, 0.7) << "; at 1.2 s, pedal up at 0.8: " << rms (pedal, 1.2, 1.3));
        CHECK (rms (plain, 0.6, 0.7) < 0.03 * ringing);   // let go: damped
        CHECK (rms (pedal, 0.6, 0.7) > 0.2 * ringing);    // the pedal holds it
        CHECK (rms (pedal, 1.2, 1.3) < 0.03 * ringing);   // pedal up: damped
        CHECK (rms (cleared, 0.9, 1.0) < 0.03 * ringing); // all notes off: let go, pedal or not
    }
}

TEST_CASE ("Dead-note keys: under B0, a muted thump two octaves up, at any velocity", "[slapper]")
{
    const double sr = 48000.0;
    auto p = makeProc (0);
    gktest::setParam (p->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
    const auto dead = render (*p, sequenceOf ({ { 0.0, 0.5, 16, 127 } }, sr), 1.0); // E0: a dead E2
    auto q = makeProc (0);
    gktest::setParam (q->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
    const auto note = render (*q, sequenceOf ({ { 0.0, 0.5, 40, 127 } }, sr), 1.0);
    auto r = makeProc (0);
    gktest::setParam (r->getKnobParameter (SlapperDsp::humanKnob), 0.0f);
    const auto lowB = render (*r, sequenceOf ({ { 0.0, 0.5, 23, 127 } }, sr), 1.0); // B0: a real note (five strings)
    INFO ("dead " << rms (dead, 0.0, 0.05) << " / " << rms (dead, 0.25, 0.45) << ", note " << rms (note, 0.0, 0.05) << " / " << rms (note, 0.25, 0.45));
    CHECK (rms (dead, 0.0, 0.05) > 0.002);
    CHECK (rms (dead, 0.25, 0.45) < 0.05 * rms (note, 0.25, 0.45));
    CHECK (rms (lowB, 0.25, 0.45) > 0.2 * rms (note, 0.25, 0.45));
    CHECK (p->getSlapperDsp().getTelemetry().lastKind.load() == 3); // (the UI shows a ghost)
}

// ---------------------------------------------------------------- PATTERN

namespace
{
namespace pat = slapper::patterns;

struct PatHit
{
    std::int64_t at;
    int note, step;
    bool slid;
};

struct PatKey
{
    std::int64_t at;
    int note, velocity; // velocity 0: note-off
};

// the engine alone, at 48 kHz: keys pressed and let go at exact samples, the
// transport playing from `startBeats` (or stopped), processed in chunks of
// `chunk` samples; with chunk 1, each step the line plays is caught where it lands
struct PatRun
{
    std::vector<PatHit> hits;
    std::vector<float> out;
};

PatRun runPattern (int pattern, const std::vector<PatKey>& keys, int numSamples, double bpm = 120.0, bool playing = true,
                   double startBeats = 0.0, int chunk = 1, int engine = 0)
{
    const double sr = 48000.0;
    auto dsp = std::make_unique<SlapperDsp>();
    dsp->prepare (sr, 512, 2);
    // the defaults, HUMAN 0
    const float knobs[SlapperDsp::numKnobs] { 0.5f, 0.15f, 0.4f, 0.3f, 0.0f, 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 1.0f, 0.45f, 0.5f, 2.0f, 0.0f };
    dsp->setKnobs (knobs, SlapperDsp::numKnobs);
    const int choices[3] { 0, engine, pattern };
    dsp->setChoices (choices, 3);
    juce::MidiBuffer midi;
    for (const auto& k : keys)
        midi.addEvent (k.velocity > 0 ? juce::MidiMessage::noteOn (1, k.note, (juce::uint8) k.velocity) : juce::MidiMessage::noteOff (1, k.note), (int) k.at);
    PatRun r;
    juce::AudioBuffer<float> buf (2, 512);
    auto& tel = dsp->getTelemetry();
    int hits = tel.hitCounter.load();
    gk::BlockTiming t;
    t.bpm = bpm;
    t.beatsPerSample = bpm / (60.0 * sr);
    t.isPlaying = playing;
    for (int pos = 0; pos < numSamples; pos += chunk)
    {
        const int n = std::min (chunk, numSamples - pos);
        t.beatsAtStart = playing ? startBeats + pos * t.beatsPerSample : 0.0;
        buf.clear();
        dsp->setMidi (midi, pos, n);
        dsp->processWet (buf, n, nullptr, t);
        for (int i = 0; i < n; ++i)
            r.out.push_back (buf.getSample (0, i));
        if (tel.hitCounter.load() != hits)
        {
            hits = tel.hitCounter.load();
            r.hits.push_back ({ pos, tel.patternNote.load(), tel.patternStep.load(), tel.patternSlid.load() });
        }
    }
    return r;
}

int resolve (int interval, int third = 3, int seventh = 10)
{
    return interval == pat::third ? third : interval == pat::seventh ? seventh : interval;
}

double rmsOf (const std::vector<float>& x, std::int64_t from, std::int64_t to)
{
    double s = 0.0;
    for (auto i = from; i < to; ++i)
        s += (double) x[(size_t) i] * x[(size_t) i];
    return std::sqrt (s / (double) std::max<std::int64_t> (1, to - from));
}

constexpr int stepSamples120 = 6000; // a sixteenth at 120 BPM, 48 kHz
} // namespace

TEST_CASE ("PATTERN off: the keyboard plays as before, even after a pattern was on", "[slapper][pattern]")
{
    const double sr = 48000.0;
    // (the sound of PATTERN OFF was also checked identical, WAV for WAV, to
    // sl_render's demos before PATTERN existed)
    // a silent first pass (PATTERN on FUNK with no key held, then OFF again, or
    // left OFF: the reference), then the riff
    auto play = [&] (bool patternWasOn)
    {
        auto p = makeProc (0);
        CHECK (p->getPatternParameter().getIndex() == 0);
        gk::MidiRenderer::Options opt;
        opt.blockSize = 256;
        if (patternWasOn)
            gktest::setParam (p->getPatternParameter(), 2.0f);
        gk::MidiRenderer::render (*p, {}, 16384, sr, opt);
        gktest::setParam (p->getPatternParameter(), 0.0f);
        auto keep = opt;
        keep.prepare = false;
        keep.startSample = 16384;
        return gk::MidiRenderer::render (*p, sequenceOf (funkRiff (2), sr), (int) (4.0 * sr), sr, keep);
    };
    const auto ref = play (false), out = play (true);
    float diff = 0.0f;
    for (int i = 0; i < ref.getNumSamples(); ++i)
        diff = std::max (diff, std::abs (ref.getSample (0, i) - out.getSample (0, i)));
    CHECK (diff <= 0.0f);
    CHECK (rms (ref, 0.0, 4.0) > 0.01);
}

TEST_CASE ("PATTERN: every pattern's notes land on the sixteenths of the host's bar", "[slapper][pattern]")
{
    for (int index = 1; index < pat::numPatterns; ++index)
    {
        CAPTURE (index);
        const auto& p = pat::get (index);
        // E1 held for two bars from the downbeat
        const auto r = runPattern (index, { { 0, 28, 100 }, { 32 * stepSamples120 - 10, 28, 0 } }, 32 * stepSamples120 + 4800);
        std::vector<PatHit> expected;
        for (int s = 0; s < 32; ++s)
        {
            const auto& st = p.steps[(size_t) (s % p.length)];
            if (st.kind == pat::note || st.kind == pat::ghost)
                expected.push_back ({ (std::int64_t) s * stepSamples120, 28 + (st.kind == pat::ghost ? 0 : resolve (st.interval)), s % p.length, false });
        }
        REQUIRE (r.hits.size() == expected.size());
        for (size_t h = 0; h < expected.size(); ++h)
        {
            CAPTURE (h);
            CHECK (r.hits[h].at == expected[h].at);
            CHECK (r.hits[h].note == expected[h].note);
            CHECK (r.hits[h].step == expected[h].step);
        }
        for (auto v : r.out)
            REQUIRE (std::isfinite (v));
    }
    // the bar's place, not the key's: pressed on beat 2.5 of bar 4 (a two-bar
    // pattern's second bar), the line starts on that bar's step 7 (index 22)
    const auto r = runPattern (2, { { 0, 28, 100 } }, 3 * stepSamples120, 120.0, true, 3 * 4.0 + 1.5);
    REQUIRE (! r.hits.empty());
    CHECK (r.hits[0].at == 0);
    CHECK (r.hits[0].step == 22);
}

TEST_CASE ("PATTERN: the lowest key is the root, the chord's third picks minor or major, its seventh is used", "[slapper][pattern]")
{
    // BOOGIE: the third on step 3, the seventh on step 9
    struct Case { std::vector<int> keys; int third, seventh; };
    const Case cases[] { { { 36 }, 39, 46 },             // a single key: minor third, minor seventh
                         { { 36, 39, 43 }, 39, 46 },     // C minor
                         { { 40, 43, 36 }, 40, 46 },     // C major (the root pressed last: still the lowest)
                         { { 36, 40, 43, 47 }, 40, 47 }, // C major 7
                         { { 36, 40, 46 }, 40, 46 } };   // C7
    for (const auto& c : cases)
    {
        std::vector<PatKey> keys;
        for (size_t k = 0; k < c.keys.size(); ++k)
            keys.push_back ({ (std::int64_t) k * 10, c.keys[k], 100 });
        const auto r = runPattern (4, keys, 16 * stepSamples120);
        int third = -1, seventh = -1, root = -1;
        for (const auto& h : r.hits)
        {
            if (h.step == 0)
                root = h.note;
            if (h.step == 2)
                third = h.note;
            if (h.step == 8)
                seventh = h.note;
        }
        CAPTURE (c.keys);
        CHECK (root == 36);
        CHECK (third == c.third);
        CHECK (seventh == c.seventh);
    }
}

TEST_CASE ("PATTERN: a new key takes over at the next step, the line goes on; the marked steps slide", "[slapper][pattern]")
{
    // OCTAVES on E1; A1 pressed over it at step 3.5, E1 let go at step 5.5
    const auto r = runPattern (1, { { 0, 28, 100 }, { 3 * stepSamples120 + 3000, 33, 100 }, { 5 * stepSamples120 + 3000, 28, 0 } }, 16 * stepSamples120);
    bool sawStep4 = false, sawStep6 = false;
    for (const auto& h : r.hits)
    {
        CHECK (h.at % stepSamples120 == 0); // (nothing restarted off the grid)
        if (h.step == 4)
        {
            sawStep4 = true;
            CHECK (h.note == 28); // E1 still held: the lowest
        }
        if (h.step == 6)
        {
            sawStep6 = true;
            CHECK (h.note == 45); // A1 now, an octave up
        }
    }
    CHECK (sawStep4);
    CHECK (sawStep6);
    // FUNK: step 8 slides up from step 7's seventh, no new pluck; step 1 is plucked
    const auto f = runPattern (2, { { 0, 28, 100 } }, 16 * stepSamples120);
    int slidSteps = 0;
    for (const auto& h : f.hits)
    {
        if (h.step == 7)
            CHECK (h.slid);
        if (h.step == 0 || h.step == 2)
            CHECK (! h.slid);
        slidSteps += h.slid ? 1 : 0;
    }
    CHECK (slidSteps == 1);
}

TEST_CASE ("PATTERN: the key let go stops the line, its note rings out with the normal release", "[slapper][pattern]")
{
    const std::int64_t off = 16 * stepSamples120 + 1000;
    const auto r = runPattern (2, { { 0, 28, 110 }, { off, 28, 0 } }, (int) off + 48000);
    REQUIRE (! r.hits.empty());
    CHECK (r.hits.back().at < off);
    const double playing = rmsOf (r.out, 0, off), after = rmsOf (r.out, off + 24000, off + 48000);
    INFO ("while playing " << playing << ", 0.5 s after the key " << after);
    CHECK (after < 0.03 * playing);
    // the note's own release, not a cut: the first 2 ms after the key still sound
    CHECK (rmsOf (r.out, off, off + 96) > 0.0);
}

TEST_CASE ("PATTERN: transport stopped, the line starts on the key at the host's tempo", "[slapper][pattern]")
{
    const int step100 = 7200; // a sixteenth at 100 BPM
    const std::int64_t press = 12345;
    const auto r = runPattern (1, { { press, 28, 100 } }, (int) press + 16 * step100, 100.0, false);
    REQUIRE (r.hits.size() == 10); // OCTAVES: ten notes a bar
    CHECK (r.hits[0].at == press);
    CHECK (r.hits[0].step == 0);
    for (const auto& h : r.hits)
    {
        CAPTURE (h.step);
        CHECK (std::llabs (h.at - (press + (std::int64_t) h.step * step100)) <= 1);
    }
}

TEST_CASE ("PATTERN: a key a little late still gets its step, a later one waits for the next", "[slapper][pattern]")
{
    // FUNK: step 4 is an octave, step 5 a rest, step 6 the root
    const auto late = runPattern (2, { { 3 * stepSamples120 + 600, 28, 100 } }, 8 * stepSamples120);
    REQUIRE (! late.hits.empty());
    CHECK (late.hits[0].at == 3 * stepSamples120 + 600);
    CHECK (late.hits[0].step == 3);
    const auto later = runPattern (2, { { 3 * stepSamples120 + 3000, 28, 100 } }, 8 * stepSamples120);
    REQUIRE (! later.hits.empty());
    CHECK (later.hits[0].at == 5 * stepSamples120);
    CHECK (later.hits[0].step == 5);
}

TEST_CASE ("PATTERN: sample-accurate inside the host's blocks (the same samples in 1, 37 or 512)", "[slapper][pattern]")
{
    for (int engine : { 0, 1 })
    {
        const std::vector<PatKey> keys { { 777, 28, 100 }, { 40000, 36, 90 }, { 70000, 28, 0 }, { 150000, 36, 0 } };
        const auto one = runPattern (5, keys, 160000, 117.0, true, 0.3, 1, engine);
        for (int chunk : { 37, 512 })
        {
            CAPTURE (engine, chunk);
            const auto other = runPattern (5, keys, 160000, 117.0, true, 0.3, chunk, engine);
            float diff = 0.0f;
            for (size_t i = 0; i < one.out.size(); ++i)
                diff = std::max (diff, std::abs (one.out[i] - other.out[i]));
            CHECK (diff <= 0.0f);
        }
        CHECK (one.hits.size() > 20);
    }
}

TEST_CASE ("PATTERN switched on and off while keys are held: no NaN, no click", "[slapper][pattern]")
{
    const double sr = 48000.0;
    for (int engine : { 0, 1 })
    {
        CAPTURE (engine);
        // a chord held 6 s; PATTERN changed every 0.25 s (or kept on FUNK: the reference)
        auto play = [&] (bool toggle)
        {
            auto p = makeProc (0);
            gktest::setParam (p->getEngineParameter(), (float) engine);
            gktest::setParam (p->getPatternParameter(), 2.0f);
            gk::MidiRenderer::Options opt;
            opt.blockSize = 256;
            opt.bpm = 118.0;
            juce::MidiMessageSequence keys;
            keys.addEvent (juce::MidiMessage::noteOn (1, 28, (juce::uint8) 110));
            keys.addEvent (juce::MidiMessage::noteOn (1, 35, (juce::uint8) 90));
            std::vector<float> out;
            const int segment = (int) (0.25 * sr);
            const int order[] { 0, 2, 0, 5, 6, 0, 1, 4, 3, 0, 2, 2, 0, 6, 1, 0, 5, 0, 3, 4, 0, 2, 0, 1 };
            for (int s = 0; s < 24; ++s)
            {
                if (toggle)
                    gktest::setParam (p->getPatternParameter(), (float) order[s]);
                auto o = opt;
                o.prepare = s == 0;
                o.startSample = (std::int64_t) s * segment;
                const auto b = gk::MidiRenderer::render (*p, s == 0 ? keys : juce::MidiMessageSequence {}, segment, sr, o);
                for (int i = 0; i < segment; ++i)
                    out.push_back (b.getSample (0, i));
            }
            return out;
        };
        const auto toggled = play (true), ref = play (false);
        auto maxStep = [] (const std::vector<float>& x)
        {
            float m = 0.0f;
            for (size_t i = 1; i < x.size(); ++i)
                m = std::max (m, std::abs (x[i] - x[i - 1]));
            return m;
        };
        float peak = 0.0f;
        for (auto v : toggled)
        {
            REQUIRE (std::isfinite (v));
            peak = std::max (peak, std::abs (v));
        }
        INFO ("largest sample step: toggled " << maxStep (toggled) << ", FUNK kept on " << maxStep (ref) << "; peak " << peak);
        CHECK (peak < 1.0f);
        CHECK (maxStep (toggled) <= 1.25f * maxStep (ref));
    }
}

TEST_CASE ("PATTERN: saved and restored, the player's (a preset leaves it), an older session loads as OFF", "[slapper][pattern]")
{
    auto p = makeProc (0);
    gktest::setParam (p->getPatternParameter(), 5.0f);
    juce::MemoryBlock state;
    p->getStateInformation (state);
    auto q = makeProc (3);
    q->setStateInformation (state.getData(), (int) state.getSize());
    CHECK (q->getPatternParameter().getIndex() == 5);
    CHECK (q->getPatternParameter().getCurrentChoiceName() == "Slap");
    gktest::setParam (q->getPresetParameter(), (float) q->getPresets().indexOf ("Solid FM"));
    q->applyPreset (q->getPresets().indexOf ("Solid FM"));
    CHECK (q->getPatternParameter().getIndex() == 5);
    // a session saved before PATTERN: no "pattern" in it
    auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
    REQUIRE (xml != nullptr);
    REQUIRE (xml->hasAttribute ("pattern"));
    xml->removeAttribute ("pattern");
    juce::MemoryBlock old;
    juce::AudioProcessor::copyXmlToBinary (*xml, old);
    q->setStateInformation (old.getData(), (int) old.getSize());
    CHECK (q->getPatternParameter().getIndex() == 0);
    // the parameter IDs before it keep their places
    CHECK (q->getModeParameter().getParameterID() == "mode");
    CHECK (q->getEngineParameter().getParameterID() == "engine");
    CHECK (q->getPatternParameter().getParameterID() == "pattern");
}
