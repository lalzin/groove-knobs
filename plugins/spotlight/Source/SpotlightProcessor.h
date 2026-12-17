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
    ~SpotlightProcessor() override;

    juce::AudioProcessorEditor* createEditor() override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Sets TONE, SIBILANCE, CHARACTER and the fine settings from preset
        `index` (message thread; OUTPUT and SPOTLIGHT stay the player's). */
    void applyPreset (int index);

    static gk::PresetManager loadBuiltInPresets();

    SpotlightEngine& getSpotlightEngine() noexcept { return static_cast<SpotlightEngine&> (getEngine()); }
    Telemetry& getTelemetry() noexcept { return getSpotlightEngine().getTelemetry(); }

private:
    class PresetWatcher;
    std::unique_ptr<PresetWatcher> watcher;
    int appliedPreset = -1;
    bool loadingState = false;
};
} // namespace sp
