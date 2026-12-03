#pragma once
// HANDS UP - the engine (step 1: the roll with the built-in snare).
// A note from C1 to B1 starts a build: the roll plays on the host's grid,
// speeds up (RAMP) or keeps one division (FIXED) or a rate (FREE), its
// velocity rising with the build; the note's release stops the roll (the
// drop comes at step 3). Latency 0.

#include <groove_core/groove_core.h>
#include "RollEngine.h"

namespace hu
{
class HandsUpDsp final : public gk::OneKnobEngine
{
public:
    // OneKnobConfig::knobs order
    enum Knob { swingKnob, humanKnob, freeRateKnob, volumeKnob, numKnobs };
    // OneKnobConfig::choices order
    enum Choice { riseChoice, rollChoice, rampStyleChoice, rampTopChoice, fixedDivChoice, feelChoice, numChoices };

    /** AUTO RISE choices: Off, 1, 2, 4, 8, 16 bars. */
    static int riseBarsFor (int index) noexcept
    {
        static constexpr int bars[] = { 0, 1, 2, 4, 8, 16 };
        return bars[juce::jlimit (0, 5, index)];
    }

    /** MIDI notes that start a build (C1..B1, C3 = 60). */
    static constexpr int firstBuildNote = 36, lastBuildNote = 47;
    static constexpr int maxVoices = 48;

    void setPresets (const gk::PresetManager&) override {}
    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void setPreset (int) override {}
    void setMidi (const juce::MidiBuffer& midi, int start, int numSamples) override;
    void setKnobs (const float* values, int n) override;
    void setChoices (const int* indices, int n) override;
    void processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing) override;

    const RollSettings& getSettings() const noexcept { return settings; }

    /** For the UI (and tests): read from any thread. */
    struct Telemetry
    {
        std::atomic<int> hits { 0 };              // hits since the start
        std::atomic<float> progress { 0.0f };     // the build, 0..1
        std::atomic<float> lastVelocity { 0.0f };
        std::atomic<float> intervalBeats { 0.0f };
        std::atomic<bool> building { false };
        std::atomic<std::int64_t> sampleClock { 0 };
    } telemetry;

    /** Tests: every hit (sample position since prepare, velocity) goes here,
        within its reserved capacity (never allocates). */
    struct HitRecord
    {
        std::int64_t sample;
        float velocity;
        double interval;
    };
    std::vector<HitRecord>* hitLog = nullptr;

private:
    void startVoice (float velocity) noexcept;
    void handleMidi (const juce::MidiMessage& m, double beat, bool playing) noexcept;

    struct Voice
    {
        int pos = -1; // -1 = free
        float gain = 0.0f;
        bool damped = false; // a newer hit started: it dies away (soft choke)
    };

    double sampleRate = 44100.0;
    std::vector<float> snare;
    std::array<Voice, maxVoices> voices {};
    RollEngine roll;
    RollSettings settings;
    int heldNote = -1;
    double lastBpm = 120.0;
    float dampCoef = 0.999f; // per sample, ~30 ms

    const juce::MidiBuffer* midi = nullptr;
    int midiStart = 0, midiCount = 0;
};
} // namespace hu
