#include "HandsUpDsp.h"
#include "SnareSynth.h"

namespace hu
{
void HandsUpDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    snare = SnareSynth::render (sr);
    dampCoef = (float) std::exp (-1.0 / (0.030 * sr));
    reset();
}

void HandsUpDsp::reset()
{
    for (auto& v : voices)
        v.pos = -1;
    roll.stop();
    heldNote = -1;
    telemetry.building.store (false, std::memory_order_relaxed);
    telemetry.progress.store (0.0f, std::memory_order_relaxed);
}

void HandsUpDsp::setMidi (const juce::MidiBuffer& m, int start, int count)
{
    midi = &m;
    midiStart = start;
    midiCount = count;
}

void HandsUpDsp::setKnobs (const float* values, int n)
{
    if (n > swingKnob)
        settings.swing = juce::jlimit (0.0, 0.75, (double) values[swingKnob]);
    if (n > humanKnob)
        settings.human = juce::jlimit (0.0, 0.2, (double) values[humanKnob]);
    if (n > freeRateKnob)
        settings.freeHz = juce::jlimit (2.0, 64.0, (double) values[freeRateKnob]);
}

void HandsUpDsp::setChoices (const int* c, int n)
{
    if (n > riseChoice)
        settings.riseBars = riseBarsFor (c[riseChoice]);
    if (n > rollChoice)
        settings.mode = static_cast<RollSettings::Mode> (juce::jlimit (0, 2, c[rollChoice]));
    if (n > rampStyleChoice)
        settings.smooth = c[rampStyleChoice] == 1;
    if (n > rampTopChoice)
        settings.to64 = c[rampTopChoice] == 1;
    if (n > fixedDivChoice)
        settings.fixedDivision = juce::jlimit (0, 5, c[fixedDivChoice]);
    if (n > feelChoice)
        settings.feel = static_cast<RollSettings::Feel> (juce::jlimit (0, 2, c[feelChoice]));
}

void HandsUpDsp::startVoice (float velocity) noexcept
{
    // a free voice, or the oldest one (furthest in its sound)
    int best = 0, bestPos = -2;
    for (int i = 0; i < maxVoices; ++i)
    {
        if (voices[(size_t) i].pos < 0)
        {
            best = i;
            break;
        }
        if (voices[(size_t) i].pos > bestPos)
        {
            bestPos = voices[(size_t) i].pos;
            best = i;
        }
    }
    // the ringing hits are damped by the new one (a fast roll stays clear and
    // does not pile up its tails)
    for (auto& v : voices)
        v.damped = v.pos >= 0;
    // velocity -> gain, linear (40 % is about -8 dB under the full hit); a
    // full hit peaks near -7 dBFS: the fastest rolls stay under 0 dBFS
    voices[(size_t) best] = { 0, velocity * 0.5f, false };
}

void HandsUpDsp::handleMidi (const juce::MidiMessage& m, double beat, bool playing) noexcept
{
    if (m.isNoteOn())
    {
        const int note = m.getNoteNumber();
        if (note >= firstBuildNote && note <= lastBuildNote)
        {
            heldNote = note;
            // 30 ms of lateness still counts as on the grid
            roll.start (beat, playing, 0.030 * lastBpm / 60.0, 0x48550000u + (std::uint32_t) note);
        }
    }
    else if (m.isNoteOff())
    {
        if (m.getNoteNumber() == heldNote)
        {
            heldNote = -1;
            roll.stop();
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        heldNote = -1;
        roll.stop();
        if (m.isAllSoundOff())
            for (auto& v : voices)
                v.pos = -1;
    }
}

void HandsUpDsp::processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing)
{
    juce::ScopedNoDenormals noDenormals;
    lastBpm = timing.bpm;
    const int numCh = buffer.getNumChannels();
    float* left = buffer.getWritePointer (0);
    float* right = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    const int snareLen = (int) snare.size();
    std::int64_t clock = telemetry.sampleClock.load (std::memory_order_relaxed);

    static const juce::MidiBuffer noMidi;
    const juce::MidiBuffer& events = midi != nullptr ? *midi : noMidi;
    auto it = events.findNextSamplePosition (midiStart);
    const auto end = events.cend();

    for (int i = 0; i < numSamples; ++i)
    {
        const double beat = timing.beatsAt (i);
        while (it != end && (*it).samplePosition - midiStart <= i && (*it).samplePosition < midiStart + midiCount)
        {
            handleMidi ((*it).getMessage(), beat, timing.isPlaying);
            ++it;
        }

        const auto hit = roll.tick (beat, timing.beatsPerSample, sampleRate, timing.beatsPerBar, amount[i], settings);
        if (hit.fired)
        {
            startVoice (hit.velocity);
            telemetry.hits.fetch_add (1, std::memory_order_relaxed);
            telemetry.lastVelocity.store (hit.velocity, std::memory_order_relaxed);
            if (hitLog != nullptr && hitLog->size() < hitLog->capacity())
                hitLog->push_back ({ clock + i, hit.velocity, roll.intervalBeats() });
        }

        float s = 0.0f;
        for (auto& v : voices)
            if (v.pos >= 0)
            {
                s += snare[(size_t) v.pos] * v.gain;
                if (v.damped)
                    v.gain *= dampCoef;
                if (++v.pos >= snareLen || v.gain < 1.0e-5f)
                    v.pos = -1;
            }
        left[i] = s;
        if (right != nullptr)
            right[i] = s;
    }
    for (int ch = 2; ch < numCh; ++ch)
        buffer.clear (ch, 0, numSamples);

    telemetry.sampleClock.store (clock + numSamples, std::memory_order_relaxed);
    telemetry.building.store (roll.isActive(), std::memory_order_relaxed);
    telemetry.progress.store ((float) roll.progress(), std::memory_order_relaxed);
    telemetry.intervalBeats.store ((float) roll.intervalBeats(), std::memory_order_relaxed);
}
} // namespace hu
