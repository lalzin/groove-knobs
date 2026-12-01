#include "BallroomDsp.h"
#include "SpaceMap.h"

namespace bl
{
const char* BallroomDsp::predelaySyncName (int s)
{
    const char* names[] { "FREE", "1/64", "1/32", "1/16", "1/8" };
    return names[juce::jlimit (0, (int) numSyncs - 1, s)];
}

double BallroomDsp::syncedPredelayMs (int sync, double bpm)
{
    if (sync <= syncFree || sync >= numSyncs)
        return -1.0;
    const double quarters = 4.0 / (double) (64 >> (sync - 1)); // 1/64 .. 1/8 of a whole note
    return juce::jlimit (0.0, ballroom::Ballroom::maxPredelayMs, quarters * 60000.0 / juce::jlimit (20.0, 999.0, bpm));
}

void BallroomDsp::prepare (double sampleRate, int maxBlockSize, int nch)
{
    numChannels = juce::jlimit (1, 2, nch);
    outL.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    outR.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    mixBuf.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    // (a host block may be split in several chunks: room for a few)
    tailL.assign ((size_t) juce::jmax (16384, 4 * maxBlockSize), 0.0f);
    tailR.assign (tailL.size(), 0.0f);
    tailWritten = 0;
    reverb.setParams (params);
    reverb.prepare (sampleRate, juce::jmax (1, maxBlockSize));
    levelCoeff = 1.0 - std::exp (-1.0 / (0.1 * sampleRate));
    level = 0.0;
}

void BallroomDsp::setKnobs (const float* v, int n)
{
    if (n < numKnobs)
        return;
    params.mix = v[mixKnob];
    params.predelayMs = v[predelayKnob];
    params.decaySeconds = v[decayKnob];
    params.highCutHz = v[highCutKnob];
    params.depth = v[depthKnob];
    params.earlySizeMs = v[earlySizeKnob];
    params.earlyCross = v[earlyCrossKnob];
    params.earlyModRate = v[earlyModRateKnob];
    params.earlyModDepth = v[earlyModDepthKnob];
    params.earlySend = v[earlySendKnob];
    params.diffusion = v[diffusionKnob];
    params.lateSize = v[lateSizeKnob];
    params.lateCross = v[lateCrossKnob];
    params.lateModRate = v[lateModRateKnob];
    params.lateModDepth = v[lateModDepthKnob];
    params.bassMult = v[bassMultKnob];
    params.bassXoverHz = v[bassXoverKnob];
    params.highMult = v[highMultKnob];
    params.highXoverHz = v[highXoverKnob];
    params.clear = v[clearKnob];
}

void BallroomDsp::setChoices (const int* c, int n)
{
    if (n < numChoices)
        return;
    params.mode = (ballroom::Mode) juce::jlimit (0, (int) ballroom::Mode::count - 1, c[modeChoice]);
    params.freeze = c[freezeChoice] == 1;
}

void BallroomDsp::processWet (juce::AudioBuffer<float>& buffer, int n, const float* amount, const gk::BlockTiming& timing)
{
    const int nch = juce::jmin (numChannels, buffer.getNumChannels());
    n = juce::jmin (n, (int) outL.size());
    auto p = params;
    // PREDELAY synced: the note value at the host's tempo
    if (const double ms = syncedPredelayMs (options.predelaySync.load (std::memory_order_relaxed), timing.bpm); ms >= 0.0)
        p.predelayMs = ms;
    p.inputGain = options.inputCut.load (std::memory_order_relaxed) ? 0.0 : 1.0;
    reverb.setParams (p);
    // MIX follows SPACE: from SPACE's own ramp, sample for sample (the MIX
    // parameter only catches up on the message thread: late in a bounce)
    const float* mix = nullptr;
    if (options.mixFromSpace.load (std::memory_order_relaxed) && amount != nullptr)
    {
        for (int i = 0; i < n; ++i)
            mixBuf[(size_t) i] = (float) ballroom::space::mix (amount[i]);
        mix = mixBuf.data();
    }
    const bool keepTail = tailWritten + n <= (int) tailL.size();
    const float* inL = buffer.getReadPointer (0);
    const float* inR = buffer.getReadPointer (nch > 1 ? 1 : 0);
    reverb.process (inL, inR, outL.data(), outR.data(), n, mix, keepTail ? tailL.data() + tailWritten : nullptr,
                    keepTail ? tailR.data() + tailWritten : nullptr);
    if (keepTail)
    {
        if (nch == 1)
            for (int i = tailWritten; i < tailWritten + n; ++i)
                tailL[(size_t) i] = tailR[(size_t) i] = 0.5f * (tailL[(size_t) i] + tailR[(size_t) i]);
        tailWritten += n;
    }
    // the level of what the reverb adds (for Mira's facets)
    for (int i = 0; i < n; ++i)
    {
        const double w = 0.5 * ((double) outL[(size_t) i] - inL[i] + (double) outR[(size_t) i] - inR[i]);
        level += levelCoeff * (w * w - level);
    }
    if (nch > 1)
    {
        buffer.copyFrom (0, 0, outL.data(), n);
        buffer.copyFrom (1, 0, outR.data(), n);
    }
    else
        for (int i = 0; i < n; ++i)
            buffer.getWritePointer (0)[i] = 0.5f * (outL[(size_t) i] + outR[(size_t) i]);
    telemetry.wetLevel.store ((float) std::sqrt (level), std::memory_order_relaxed);
    telemetry.frozen.store (reverb.isFrozen(), std::memory_order_relaxed);
    telemetry.freezeArmed.store (reverb.isFreezeArmed(), std::memory_order_relaxed);
}
} // namespace bl
