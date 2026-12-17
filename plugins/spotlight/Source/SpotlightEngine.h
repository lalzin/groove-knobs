#pragma once

#include "MacroMapper.h"
#include "stages/AutoGain.h"
#include "stages/Limiter.h"
#include "Telemetry.h"
#include "analysis/Analyzer.h"

namespace sp
{
/** The Spotlight wet path: the vocal chain, driven by the SPOTLIGHT macro
    (the frame's knob) and the small knobs.

        in -> [analysis] -> gain staging + HPF (AUTO: follows the voice)
           -> leveler -> de-esser -> resonance suppressor -> FET
           -> tone EQ -> saturation (2x / 4x) -> staging undone
           -> doubler -> ambience (plate + echo, ducked by the voice; added
              after the auto level's measurement) -> staging undone
           -> auto level (as loud as the input) -> lookahead limiter -> out

    Control rate: the settings are recomputed every `controlInterval`
    samples from the per-sample macro. No allocation, no lock. */
class SpotlightEngine final : public gk::OneKnobEngine
{
public:
    static constexpr int maxChannels = 2;
    static constexpr int controlInterval = 32;

    void setPresets (const gk::PresetManager& presets) override;
    /** The output's tail after the input stops (the ambience's). */
    static double tailSeconds() noexcept { return Ambience::tailSeconds(); }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    int getLatencySamples() const override { return saturator.getLatencySamples() + limiter.getLatencySamples(); }
    int getMaxLatencySamples() const override { return saturator.latencyFor (true) + limiter.getLatencySamples(); }
    int latencyForSwitches (const bool* on, int numSwitches) const override
    {
        return saturator.latencyFor (numSwitches > params::hq && on[params::hq]) + limiter.getLatencySamples();
    }
    void setSwitches (const bool* on, int numSwitches) override
    {
        saturator.setHighQuality (numSwitches > params::hq && on[params::hq]);
        listen = numSwitches > params::listen && on[params::listen];
    }
    bool wantsFullWet() const noexcept override { return listen; }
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
    const ResonanceSuppressor& getResonance() const noexcept { return reso; }
    /** The AUTO low cut now (Hz, glided), used when LOW CUT is AUTO. */
    float getAutoLowCutHz() const noexcept { return autoCutHz; }
    const Ambience& getAmbience() const noexcept { return ambience; }
    /** The settings of preset `index` (the presets are set once, before playing). */
    const SpotlightPreset& getPresetSettings (int index) const noexcept
    {
        return presets[(size_t) juce::jlimit (0, (int) presets.size() - 1, index)];
    }

private:
    std::vector<SpotlightPreset> presets { SpotlightPreset {} };
    int presetIndex = 0;
    double sampleRate = 48000.0;
    int channels = 2;
    std::array<float, params::numKnobs> knobs = [] {
        std::array<float, params::numKnobs> k {};
        for (size_t i = 0; i < k.size(); ++i)
            k[i] = params::knobDefaults[i];
        return k;
    }();
    int character = params::tube;

    std::unique_ptr<IVoiceAnalyzer> analyzer = std::make_unique<Analyzer>();
    InputStage input;
    Leveler leveler;
    DeEsser deesser;
    ResonanceSuppressor reso;
    FetComp comp;
    ToneEQ eq;
    Saturator saturator;
    Doubler doubler;
    Ambience ambience;
    AutoGain autoGain;
    Limiter limiter;
    std::vector<Doubler::Targets> doublerAt;   // per control chunk of the block
    std::vector<Ambience::Targets> ambienceAt;
    std::array<std::vector<float>, maxChannels> ambienceOut;
    std::vector<float> voice;
    std::vector<float> monoOut, sideOut;
    std::vector<float> mono, side; // the input's mid and side
    std::array<std::vector<float>, maxChannels> beforeDeess; // LISTEN: the signal before the de-esser
    bool listen = false;
    float lastAmount = 0.0f;
    int lastPreset = 0;
    float lastDeess = 0.0f;
    float autoCutHz = 0.0f; // 0 = not set yet (snaps to the first target)
    Telemetry telemetry;
};
} // namespace sp
