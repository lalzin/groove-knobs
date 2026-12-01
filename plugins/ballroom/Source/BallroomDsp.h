#pragma once

#include <groove_core/groove_core.h>
#include "Ballroom.h"

namespace bl
{
/** BALLROOM's engine for the Groove Knobs frame: SPACE is the main knob (the
    processor turns it into the macro's parameters on the message thread);
    the reverb reads every parameter (small knobs and choices, in the order
    below). The work is ballroom::Ballroom. */
class BallroomDsp final : public gk::OneKnobEngine
{
public:
    enum Knob
    {
        mixKnob, predelayKnob, decayKnob, highCutKnob, depthKnob,                                       // main
        earlySizeKnob, earlyCrossKnob, earlyModRateKnob, earlyModDepthKnob, earlySendKnob, diffusionKnob, // early
        lateSizeKnob, lateCrossKnob, lateModRateKnob, lateModDepthKnob,                                  // late
        bassMultKnob, bassXoverKnob, highMultKnob, highXoverKnob,
        clearKnob,                                                                                       // main (added after)
        numKnobs
    };
    enum Choice { modeChoice, freezeChoice, numChoices };

    /** What the editor shows (audio thread, once per block). */
    struct Telemetry
    {
        std::atomic<float> wetLevel { 0.0f }; // the reverb's level (RMS, ~100 ms), linear
        std::atomic<bool> frozen { false };
        std::atomic<bool> freezeArmed { false }; // FREEZE on, waiting for a sound to hold
    };

    /** PREDELAY synced to the tempo: 0 = free (the knob, ms), else a note value. */
    enum PredelaySync { syncFree, sync64, sync32, sync16, sync8, numSyncs };
    static const char* predelaySyncName (int s);
    /** The predelay (ms) of a note value at a tempo (syncFree: -1). */
    static double syncedPredelayMs (int sync, double bpm);

    /** Set by the processor (audio or message thread). */
    struct Options
    {
        /** true: MIX follows SPACE, read from SPACE's per-sample ramp (the MIX
            parameter, synced on the message thread, is then for display only:
            exact in offline bounces). false: the MIX parameter (MIX moved last). */
        std::atomic<bool> mixFromSpace { true };
        std::atomic<int> predelaySync { syncFree };
        /** The reverb's input cut (bypassed, "tail after bypass"): the tail rings on. */
        std::atomic<bool> inputCut { false };
    };
    Options& getOptions() noexcept { return options; }

    /** The wet part of the output (what MIX adds), sample for sample since
        beginHostBlock() (the frame splits a host block into chunks). */
    void beginHostBlock() noexcept { tailWritten = 0; }
    int getTailSamples() const noexcept { return tailWritten; }
    const float* getTail (int channel) const noexcept { return (channel == 0 ? tailL : tailR).data(); }

    void setPresets (const gk::PresetManager&) override {}
    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override { reverb.reset(); level = 0.0; }
    int getLatencySamples() const override { return 0; }
    void setPreset (int) override {}
    void setKnobs (const float* values, int n) override;
    void setChoices (const int* indices, int n) override;
    void processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing) override;

    Telemetry& getTelemetry() noexcept { return telemetry; }

private:
    ballroom::Ballroom reverb;
    ballroom::Params params;
    std::vector<float> outL, outR, mixBuf, tailL, tailR;
    int tailWritten = 0;
    Options options;
    int numChannels = 2;
    double level = 0.0, levelCoeff = 0.0;
    Telemetry telemetry;
};
} // namespace bl
