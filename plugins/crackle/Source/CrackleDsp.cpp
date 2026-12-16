#include "CrackleDsp.h"

namespace crackle
{
void CrackleDsp::prepare (double sampleRate, int maxBlockSize, int)
{
    sr = sampleRate;
    chain.prepare (sr);
    for (auto& d : dry)
        d.assign ((size_t) Chain::latencySamples + 1, 0.0f);
    for (auto* v : { &mono, &scratchL, &scratchR, &noiseL, &noiseR })
        v->assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    chain.noiseOut[0] = noiseL.data();
    chain.noiseOut[1] = noiseR.data();
    mix.prepare (sr, 0.020);
    solo.prepare (sr, 0.020);
    solo.snap (noiseOnly.load() ? 1.0f : 0.0f);
    reset();
    chain.setSeed (seed.load());
    reseedPending.store (false);
    wasPlaying = false;
}

void CrackleDsp::reset()
{
    chain.reset();
    for (auto& d : dry)
        std::fill (d.begin(), d.end(), 0.0f);
    dryPos = 0;
    mix.snap (knobs[mixKnob]);
    noiseEnv = 0.0f;
}

void CrackleDsp::setKnobs (const float* values, int n)
{
    for (int i = 0; i < juce::jmin (n, (int) numKnobs); ++i)
        knobs[(size_t) i] = values[i];
}

void CrackleDsp::setSwitches (const bool* on, int n)
{
    // Every AUTO switch reaches the engine, RADIO AUTO (the 9th) included. Up to
    // 0.2.0 only 8 were read and RADIO always followed GRAIN; the presets that set
    // RADIO were recalibrated when this changed (DECISIONS.md, next version).
    for (int i = 0; i < numEffects; ++i)
        autos[(size_t) i] = i < n ? on[i] : true;
}

float CrackleDsp::effectAmount (int knob, float g, float value, bool automatic) noexcept
{
    if (! automatic)
        return juce::jlimit (0.0f, 1.0f, value);
    switch (knob)
    {
        case bandKnob: return grain::band (g);
        case wowKnob: return grain::wow (g);
        case flutterKnob: return grain::flutter (g);
        case hissKnob: return grain::hiss (g);
        case saturationKnob: return grain::saturation (g);
        case vinylKnob: return grain::vinyl (g);
        case dropoutKnob: return grain::dropout (g);
        case crushKnob: return grain::crush (g);
        case radioKnob: return grain::radio (g);
        default: break;
    }
    return 0.0f;
}

void CrackleDsp::processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing)
{
    juce::ScopedNoDenormals noDenormals;
    // the random sequence: from this instance's seed when the transport starts
    // (or a new seed was picked), so a bounce replays the same crackles
    if (reseedPending.exchange (false) || (timing.isPlaying && ! wasPlaying))
        chain.setSeed (seed.load());
    wasPlaying = timing.isPlaying;
    // GRAIN: once per block (the chain smooths every amount over 20 ms)
    const float g = amount != nullptr ? juce::jlimit (0.0f, 1.0f, amount[numSamples - 1]) : 0.0f;
    auto effect = [&] (int knob)
    {
        const bool automatic = autos[(size_t) (knob - firstEffect)];
        const float v = effectAmount (knob, g, knobs[(size_t) knob], automatic);
        // AGE: the effects set by hand age with the song too (AUTO ones follow g)
        return automatic || ageRamp >= 1.0f ? v : v * ageRamp;
    };
    Amounts a;
    a.band = effect (bandKnob);
    a.wow = effect (wowKnob);
    a.flutter = effect (flutterKnob);
    a.hiss = effect (hissKnob);
    a.saturation = effect (saturationKnob);
    a.vinyl = effect (vinylKnob);
    a.dropout = effect (dropoutKnob);
    a.crush = effect (crushKnob);
    a.radio = effect (radioKnob);
    a.noise = juce::jlimit (0.0f, 1.0f, knobs[noiseKnob]);
    a.satType = satType;
    a.focusLow = juce::jlimit (20.0f, 20000.0f, knobs[focusLowKnob]);
    a.focusHigh = juce::jlimit (a.focusLow, 20000.0f, knobs[focusHighKnob]);

    const int channels = buffer.getNumChannels();
    float* left = buffer.getWritePointer (0);
    float* right = channels > 1 ? buffer.getWritePointer (1) : mono.data();
    if (channels == 1)
        std::copy (left, left + numSamples, right);

    // MIX: the input kept aside (the chain runs in place), then delayed like the chain
    const int D = (int) dry[0].size();
    auto& dl = dry[0];
    auto& dr = dry[1];
    float* inL = scratchL.data();
    float* inR = scratchR.data();
    std::copy (left, left + numSamples, inL);
    std::copy (right, right + numSamples, inR);
    chain.process (left, right, numSamples, a);

    mix.setTarget (juce::jlimit (0.0f, 1.0f, knobs[mixKnob]));
    solo.setTarget (noiseOnly.load() ? 1.0f : 0.0f);
    const bool soloing = solo.isSmoothing() || solo.getCurrent() > 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        // the dry sample from Chain::latencySamples ago
        const int readPos = (dryPos + 1) % D;
        const float dryL = dl[(size_t) readPos], dryR = dr[(size_t) readPos];
        dl[(size_t) dryPos] = inL[i];
        dr[(size_t) dryPos] = inR[i];
        dryPos = readPos;
        const float m = mix.next();
        left[i] = dryL + m * (left[i] - dryL);
        right[i] = dryR + m * (right[i] - dryR);
        if (soloing)
        {
            // NOISE ONLY: the added noises, at the level GRAIN / NOISE give them
            const float s = solo.next();
            left[i] += s * (noiseL[(size_t) i] - left[i]);
            right[i] += s * (noiseR[(size_t) i] - right[i]);
        }
    }
    for (int ch = 2; ch < channels; ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);

    // the UI: the noise that is being added, how much crush and wow
    const float noiseNow = a.noise * 2.0f * juce::jmax (a.hiss, a.vinyl, a.radio);
    noiseEnv += 0.2f * (noiseNow - noiseEnv);
    telemetry.noiseLevel.store (noiseEnv);
    telemetry.crush.store (a.crush);
    telemetry.wow.store (juce::jmax (a.wow, a.flutter));
    telemetry.crackles.store (chain.crackleCount);
    telemetry.dropouts.store (chain.dropoutCount);
}
} // namespace crackle
