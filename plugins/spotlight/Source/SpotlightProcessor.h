#pragma once

#include "SpotlightEngine.h"

namespace sp
{
/** Spotlight: the generic one-knob frame (SPOTLIGHT is its "amount") + the
    vocal-chain engine, mono or stereo, mono -> stereo allowed. */
class SpotlightProcessor final : public gk::OneKnobProcessor
{
public:
    SpotlightProcessor();
    explicit SpotlightProcessor (gk::PresetManager presets);

    juce::AudioProcessorEditor* createEditor() override;

    static gk::PresetManager loadBuiltInPresets();

    SpotlightEngine& getSpotlightEngine() noexcept { return static_cast<SpotlightEngine&> (getEngine()); }
    Telemetry& getTelemetry() noexcept { return getSpotlightEngine().getTelemetry(); }
};
} // namespace sp
