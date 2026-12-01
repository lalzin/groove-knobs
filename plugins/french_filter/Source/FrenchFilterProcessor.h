#pragma once

#include "FrenchFilterDsp.h"

namespace ff
{
/** French Filter: the generic one-knob frame + the French Filter engine. */
class FrenchFilterProcessor final : public gk::OneKnobProcessor
{
public:
    FrenchFilterProcessor();

    /** Uses a custom preset list (calibration tool, tests). */
    explicit FrenchFilterProcessor (gk::PresetManager presets);

    juce::AudioProcessorEditor* createEditor() override;

    /** The longest room's ring-out (getTailLengthSeconds). */
    static constexpr double tailSeconds = 8.0;

    // FREE TAIL: the room's return is added after the generic frame
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void reset() override;
    using OneKnobProcessor::processBlock;
    using OneKnobProcessor::processBlockBypassed;

    juce::AudioParameterBool& getFreeTailParameter() noexcept { return getSwitchParameter (FrenchFilterDsp::freeTailSwitch); }

    /** The built-in presets, in display order (from BinaryData). */
    static gk::PresetManager loadBuiltInPresets();

    FrenchFilterDsp& getFrenchFilterDsp() noexcept { return static_cast<FrenchFilterDsp&> (getEngine()); }
};
} // namespace ff
