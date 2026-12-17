#pragma once

#include "MacroMapper.h"
#include "Telemetry.h"
#include "analysis/Analyzer.h"

namespace sp
{
/** The Spotlight wet path: the vocal chain, driven by the SPOTLIGHT macro
    (the frame's knob) and the small knobs.

        in -> [analysis] -> gain staging + HPF -> leveler -> de-esser -> FET
           -> (EQ, saturation, doubler, ambience, limiter: next steps) -> out

    Control rate: the settings are recomputed every `controlInterval`
    samples from the per-sample macro. No allocation, no lock. */
class SpotlightEngine final : public gk::OneKnobEngine
{
public:
    static constexpr int maxChannels = 2;
    static constexpr int controlInterval = 32;

    void setPresets (const gk::PresetManager& presets) override;
    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    int getLatencySamples() const override { return saturator.getLatencySamples(); }
    int getMaxLatencySamples() const override { return saturator.latencyFor (true); }
    int latencyForSwitches (const bool* on, int numSwitches) const override
    {
        return saturator.latencyFor (numSwitches > params::hq && on[params::hq]);
    }
    void setSwitches (const bool* on, int numSwitches) override { saturator.setHighQuality (numSwitches > params::hq && on[params::hq]); }
    void setPreset (int index) override { presetIndex = juce::jlimit (0, juce::jmax (0, (int) presets.size() - 1), index); }
    void setKnobs (const float* values, int numKnobs) override;
    void setChoices (const int* indices, int numChoices) override;
    void processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing) override;

    Telemetry& getTelemetry() noexcept { return telemetry; }
    const VoiceProfile& getProfile() const noexcept { return analyzer->profile(); }

    // Tests
    const Leveler& getLeveler() const noexcept { return leveler; }
    const DeEsser& getDeEsser() const noexcept { return deesser; }
    const FetComp& getComp() const noexcept { return comp; }
    const InputStage& getInputStage() const noexcept { return input; }
    const ToneEQ& getEQ() const noexcept { return eq; }

private:
    std::vector<SpotlightPreset> presets { SpotlightPreset {} };
    int presetIndex = 0;
    double sampleRate = 48000.0;
    int channels = 2;
    std::array<float, params::numKnobs> knobs { params::knobDefaults[0], params::knobDefaults[1], params::knobDefaults[2],
                                                params::knobDefaults[3], params::knobDefaults[4] };
    int character = params::tube;

    std::unique_ptr<IVoiceAnalyzer> analyzer = std::make_unique<Analyzer>();
    InputStage input;
    Leveler leveler;
    DeEsser deesser;
    FetComp comp;
    ToneEQ eq;
    Saturator saturator;
    std::vector<float> mono;
    float lastDeess = 0.0f;
    Telemetry telemetry;
};
} // namespace sp
