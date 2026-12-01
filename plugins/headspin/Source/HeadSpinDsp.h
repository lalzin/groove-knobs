#pragma once

#include <groove_core/groove_core.h>
#include "Spinner.h"
#include <mutex>

namespace hs
{
/** HEAD SPIN's engine for the Groove Knobs frame: MIX is the main knob
    (OneKnobProcessor's "amount", here "mix"), the rest are small knobs and
    choices (OneKnobConfig order below). The work is headspin::Spinner. */
class HeadSpinDsp final : public gk::OneKnobEngine
{
public:
    enum Knob { shapeKnob, widthKnob, depthKnob, rotationKnob, rateHzKnob, phaseKnob, distanceKnob, grooveKnob, levelKnob, focusKnob,
                followKnob, // (added later: a "late" parameter, after the choices)
                numKnobs };
    enum Choice { directionChoice, rateModeChoice, rateSyncChoice, renderChoice, retriggerChoice, numChoices };

    /** What the editor shows (written by the audio thread once per block). */
    struct Telemetry
    {
        std::atomic<float> x { 0.0f }, y { 1.0f }; // after stretch / rotation (r = 1: the ears' circle)
        std::atomic<float> azimuthDeg { 0.0f }, radius { 1.0f };
        std::atomic<float> turnsPerSecond { 0.0f };
        std::atomic<float> monoLossDb { 0.0f };     // measured: the mono sum against the stereo level
        std::atomic<float> panLawLossDb { 0.0f };   // what the pan law alone loses at this position
        std::atomic<int> blocks { 0 };
        std::atomic<float> monoSafeScale { 1.0f };   // MONO SAFE: the delay between the ears now (1 = untouched)
    };

    // OneKnobEngine
    void setPresets (const gk::PresetManager&) override {}
    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void setPreset (int) override {}
    void setKnobs (const float* values, int n) override;
    void setChoices (const int* indices, int n) override;
    void setMidi (const juce::MidiBuffer& midi, int start, int numSamples) override;
    void processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing) override;

    /** Builds the path for SHAPE `shape` when it changed: the message thread
        (a timer in the processor, the render tools), or the render thread in
        an offline bounce. Serialised (one builder at a time). */
    void updateShape (float shape);
    /** The custom shape (normalised), built at once (any thread but the
        real-time one: serialised with updateShape). */
    void setCustomShape (const std::vector<headspin::Point>& points, float shape)
    {
        const std::lock_guard<std::mutex> lock (buildLock);
        spinner.setCustomShape (points);
        spinner.setShapeForBuild (shape);
        spinner.updateShape();
    }

    /** MONO SAFE: when the mono check warns (the mono sum loses more than
        3 dB beyond the pan law), the delay between the ears is lowered
        (down to 30 %) until it stops; off: the head model untouched. */
    std::atomic<bool> monoSafe { false };

    Telemetry& getTelemetry() noexcept { return telemetry; }

private:
    headspin::Spinner spinner;
    headspin::Params params;
    std::vector<float> outL, outR;
    int numChannels = 2;
    double sampleRate = 48000.0;
    std::array<int, 128> noteOns {};
    int numNoteOns = 0;
    double monoE = 0.0, stereoE = 0.0, monoCoeff = 0.0;
    float safeScale = 1.0f; // MONO SAFE
    std::mutex buildLock;
    Telemetry telemetry;
};
} // namespace hs
