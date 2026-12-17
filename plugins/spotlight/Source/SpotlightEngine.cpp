#include "SpotlightEngine.h"

namespace sp
{
void SpotlightEngine::setPresets (const gk::PresetManager& pm)
{
    presets.clear();
    for (int i = 0; i < pm.size(); ++i)
        presets.push_back (SpotlightPreset::fromJson (pm[i].json));
    if (presets.empty())
        presets.push_back ({});
    presetIndex = juce::jlimit (0, (int) presets.size() - 1, presetIndex);
}

void SpotlightEngine::prepare (double sr, int maxBlockSize, int numChannels)
{
    sampleRate = sr;
    channels = juce::jlimit (1, maxChannels, numChannels);
    mono.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    side.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    sideOut.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    for (auto& b : beforeDeess)
        b.assign ((size_t) controlInterval, 0.0f);
    analyzer->prepare (sr, maxBlockSize);
    input.prepare (sr, channels);
    leveler.prepare (sr);
    deesser.prepare (sr);
    reso.prepare (sr);
    comp.prepare (sr);
    eq.prepare (sr);
    saturator.prepare (sr, juce::jmax (1, maxBlockSize));
    doubler.prepare (sr);
    ambience.prepare (sr);
    const auto chunks = (size_t) (juce::jmax (1, maxBlockSize) / controlInterval + 1);
    doublerAt.assign (chunks, {});
    ambienceAt.assign (chunks, {});
    for (auto& b : ambienceOut)
        b.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    voice.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    autoGain.prepare (sr);
    limiter.prepare (sr);
    monoOut.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    telemetry.spectrum.sampleRate.store ((float) sr, std::memory_order_relaxed);
    reset();
}

void SpotlightEngine::reset()
{
    analyzer->reset();
    input.reset();
    leveler.reset();
    deesser.reset();
    reso.reset();
    comp.reset();
    eq.reset();
    saturator.reset();
    doubler.reset();
    ambience.reset();
    autoGain.reset();
    limiter.reset();
    lastDeess = 0.0f;
    autoCutHz = 0.0f;
}

void SpotlightEngine::setKnobs (const float* values, int numKnobs)
{
    bool moved = false;
    for (int k = 0; k < juce::jmin (numKnobs, (int) params::numKnobs); ++k)
    {
        // OUTPUT is after the auto level: moving it must not wake it up
        if (k != params::output && std::abs (values[k] - knobs[(size_t) k]) > 1.0e-4f * juce::jmax (1.0f, std::abs (knobs[(size_t) k])))
            moved = true;
        knobs[(size_t) k] = values[k];
    }
    if (moved)
        autoGain.nudge();
}

void SpotlightEngine::setChoices (const int* indices, int numChoices)
{
    if (numChoices > params::character)
    {
        const int c = juce::jlimit (0, params::numCharacters - 1, indices[params::character]);
        if (c != character)
            autoGain.nudge();
        character = c;
    }
}

void SpotlightEngine::processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing)
{
    const int nch = juce::jmin (buffer.getNumChannels(), channels);
    if (numSamples <= 0 || nch <= 0)
        return;
    jassert (numSamples <= (int) mono.size());
    numSamples = juce::jmin (numSamples, (int) mono.size());

    // --- analysis of the input (mono sum)
    float inPeak = 0.0f;
    {
        const float norm = 1.0f / (float) nch;
        for (int i = 0; i < numSamples; ++i)
        {
            float m = 0.0f;
            for (int c = 0; c < nch; ++c)
                m += buffer.getReadPointer (c)[i];
            mono[(size_t) i] = m * norm;
            inPeak = juce::jmax (inPeak, std::abs (m * norm));
        }
        if (nch >= 2)
            for (int i = 0; i < numSamples; ++i)
                side[(size_t) i] = 0.5f * (buffer.getReadPointer (0)[i] - buffer.getReadPointer (1)[i]);
        analyzer->analyze (mono.data(), numSamples);
    }
    const auto& profile = analyzer->profile();
    input.updateGainStaging (profile, numSamples);

    const auto& preset = presets[(size_t) presetIndex];
    // the knob moving (more than a hair over the block): the auto level follows fast
    if (std::abs (amount[numSamples - 1] - lastAmount) > 0.002f || presetIndex != lastPreset)
        autoGain.nudge();
    lastAmount = amount[numSamples - 1];
    lastPreset = presetIndex;
    {
        // AUTO low cut: follows the voice's lowest note, ~1 s glide (never jumps)
        const float target = mapping::autoLowCutHz (preset, profile);
        if (autoCutHz <= 0.0f)
            autoCutHz = target;
        else
        {
            const float c = onePoleCoeff (1.0, sampleRate / numSamples);
            autoCutHz = c * autoCutHz + (1.0f - c) * target;
        }
    }
    float* ptrs[maxChannels] {};
    float maxLev = 0, maxDe = 0, maxComp = 0;

    // --- the chain, by control-rate chunks
    for (int start = 0; start < numSamples; start += controlInterval)
    {
        const int n = juce::jmin (controlInterval, numSamples - start);
        const auto t = mapping::compute (amount[start], preset, profile, knobs.data(), autoCutHz);
        input.setTargets (t.input);
        leveler.setTargets (t.leveler);
        deesser.setTargets (t.deesser);
        reso.setTargets (t.reso);
        comp.setTargets (t.comp);
        eq.setTargets (t.eq);
        auto sat = t.sat;
        sat.character = character;
        saturator.setTargets (sat, start, n);
        doublerAt[(size_t) (start / controlInterval)] = t.dbl;
        ambienceAt[(size_t) (start / controlInterval)] = t.amb;

        for (int c = 0; c < nch; ++c)
            ptrs[c] = buffer.getWritePointer (c) + start;

        input.process (ptrs, nch, n);
        leveler.process (ptrs, nch, n);
        if (listen)
        {
            // LISTEN: only what the de-esser takes away (the rest of the chain is skipped)
            for (int c = 0; c < nch; ++c)
                std::copy (ptrs[c], ptrs[c] + n, beforeDeess[(size_t) c].begin());
            deesser.process (ptrs, nch, n);
            for (int c = 0; c < nch; ++c)
                for (int i = 0; i < n; ++i)
                    ptrs[c][i] = beforeDeess[(size_t) c][(size_t) i] - ptrs[c][i];
        }
        else
        {
            deesser.process (ptrs, nch, n);
            reso.process (ptrs, nch, n);
            comp.process (ptrs, nch, n);
            eq.process (ptrs, nch, n);
        }

        maxLev = juce::jmax (maxLev, leveler.getReductionDb());
        maxDe = juce::jmax (maxDe, deesser.getReductionDb());
        maxComp = juce::jmax (maxComp, comp.getReductionDb());
    }

    // --- saturation, oversampled (whole block)
    if (! listen)
        saturator.process (buffer, nch, numSamples);

    // --- doubler and ambience (at the nominal level: the ducking's thresholds
    // are relative to the voice); the ambience's return is kept apart
    if (! listen)
    {
        const float norm = 1.0f / (float) nch;
        for (int i = 0; i < numSamples; ++i)
        {
            float m = 0.0f;
            for (int c = 0; c < nch; ++c)
                m += buffer.getReadPointer (c)[i];
            voice[(size_t) i] = m * norm;
        }
        ambience.setTempo (timing.bpm);
        for (int start = 0; start < numSamples; start += controlInterval)
        {
            const int n = juce::jmin (controlInterval, numSamples - start);
            const auto chunk = (size_t) (start / controlInterval);
            for (int c = 0; c < nch; ++c)
                ptrs[c] = buffer.getWritePointer (c) + start;
            doubler.setTargets (doublerAt[chunk]);
            doubler.process (voice.data() + start, ptrs, nch, n);
            ambience.setTargets (ambienceAt[chunk]);
            ambience.process (voice.data() + start, ambienceOut[0].data() + start, ambienceOut[1].data() + start, n);
        }
    }

    // --- back to the input's level (the gain staging is undone)
    const float post = input.getPostGain();
    for (int c = 0; c < nch; ++c)
        buffer.applyGain (c, 0, numSamples, post);

    float* outPtrs[maxChannels] {};
    for (int c = 0; c < nch; ++c)
        outPtrs[c] = buffer.getWritePointer (c);
    if (! listen)
    {
        // --- as loud as the input (measured on the voice, slowly; the
        // doubler's stereo copies count, through the side)
        const float norm = 1.0f / (float) nch;
        for (int i = 0; i < numSamples; ++i)
        {
            float m = 0.0f;
            for (int c = 0; c < nch; ++c)
                m += outPtrs[c][i];
            monoOut[(size_t) i] = m * norm;
        }
        if (nch >= 2)
        {
            for (int i = 0; i < numSamples; ++i)
                sideOut[(size_t) i] = 0.5f * (outPtrs[0][i] - outPtrs[1][i]);
            autoGain.measure (mono.data(), side.data(), monoOut.data(), sideOut.data(), numSamples);
        }
        else
            autoGain.measure (mono.data(), monoOut.data(), numSamples);

        // the ambience joins after the measurement: the auto level keeps the
        // voice as loud as it went in, the ambience is added on top (and
        // follows the voice's gain, so their balance does not move)
        if (nch >= 2)
            for (int c = 0; c < 2; ++c)
                juce::FloatVectorOperations::addWithMultiply (outPtrs[c], ambienceOut[(size_t) c].data(), post, numSamples);
        else
            for (int i = 0; i < numSamples; ++i)
                outPtrs[0][i] += 0.5f * post * (ambienceOut[0][(size_t) i] + ambienceOut[1][(size_t) i]);
        autoGain.process (outPtrs, nch, numSamples);
    }

    // --- the lookahead limiter (its delay is part of the latency, in LISTEN too)
    limiter.process (outPtrs, nch, numSamples);

    float outPeak = 0.0f;
    for (int c = 0; c < nch; ++c)
        outPeak = juce::jmax (outPeak, buffer.getMagnitude (c, 0, numSamples));

    // --- the output, mono, for the spectrum on screen (lock-free, dropped when the UI is late)
    {
        const float norm = 1.0f / (float) nch;
        for (int i = 0; i < numSamples; ++i)
        {
            float m = 0.0f;
            for (int c = 0; c < nch; ++c)
                m += outPtrs[c][i];
            monoOut[(size_t) i] = m * norm;
        }
        telemetry.spectrum.push (monoOut.data(), numSamples);
    }

    // --- telemetry
    telemetry.levelerDb.store (maxLev, std::memory_order_relaxed);
    telemetry.deessDb.store (maxDe, std::memory_order_relaxed);
    telemetry.compDb.store (maxComp, std::memory_order_relaxed);
    telemetry.limiterDb.store (listen ? 0.0f : limiter.getReductionDb(), std::memory_order_relaxed);
    telemetry.autoGainDb.store (autoGain.getGainDb(), std::memory_order_relaxed);
    telemetry.deessHz.store (deesser.getFrequencyHz(), std::memory_order_relaxed);
    telemetry.inputDb.store (toDb (inPeak), std::memory_order_relaxed);
    telemetry.outputDb.store (toDb (outPeak), std::memory_order_relaxed);
    Telemetry::hold (telemetry.inputHoldDb, toDb (inPeak));
    Telemetry::hold (telemetry.outputHoldDb, toDb (outPeak));
    telemetry.stagingDb.store (input.getStagingDb(), std::memory_order_relaxed);
    telemetry.hpfHz.store (input.getHpfHz(), std::memory_order_relaxed);
    const auto& tone = eq.getCurrent();
    telemetry.eqBodyHz.store (tone.bodyHz, std::memory_order_relaxed);
    telemetry.eqPresenceHz.store (tone.presenceHz, std::memory_order_relaxed);
    telemetry.eqAirHz.store (tone.airHz, std::memory_order_relaxed);
    telemetry.eqBodyDb.store (tone.bodyDb, std::memory_order_relaxed);
    telemetry.eqPresenceDb.store (tone.presenceDb, std::memory_order_relaxed);
    telemetry.eqAirDb.store (tone.airDb, std::memory_order_relaxed);
    for (int b = 0; b < ResonanceSuppressor::numBands; ++b)
    {
        const auto& band = reso.getBand (b);
        telemetry.resoHz[(size_t) b].store (band.hz, std::memory_order_relaxed);
        telemetry.resoDb[(size_t) b].store (band.db, std::memory_order_relaxed);
    }
    telemetry.resoMaxDb.store (reso.getReductionDb(), std::memory_order_relaxed);
    telemetry.autoHpfHz.store (autoCutHz, std::memory_order_relaxed);
    if (maxDe > 1.5f && lastDeess <= 1.5f)
        telemetry.sibilants.fetch_add (1, std::memory_order_relaxed);
    lastDeess = maxDe;
}
} // namespace sp
