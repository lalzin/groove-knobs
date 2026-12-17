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

    //== A/B compare (message thread) ============================================
    /** Two slots of the whole sound: SPOTLIGHT, the preset, every knob (front
        and "..."), CHARACTER and HQ; not the bypass, not LISTEN (monitoring).
        The active slot is what is heard; the other one is kept aside. */
    int getActiveSlot() const noexcept { return activeSlot; }
    /** Keeps the current settings in the active slot, then sets those of
        `slot` (a slot never filled starts as a copy: nothing changes). */
    void selectSlot (int slot);
    /** The current settings into the other slot (A -> B when on A). */
    void copyToOtherSlot();
    /** The settings as they are now (a slot), and back. */
    juce::ValueTree captureSlot();
    void restoreSlot (const juce::ValueTree& slot);

    SpotlightEngine& getSpotlightEngine() noexcept { return static_cast<SpotlightEngine&> (getEngine()); }
    Telemetry& getTelemetry() noexcept { return getSpotlightEngine().getTelemetry(); }

protected:
    void saveExtraState (juce::ValueTree& state) override;
    void loadExtraState (const juce::ValueTree& state) override;

private:
    class PresetWatcher;
    juce::CriticalSection slotLock; // the host may save from another thread
    juce::ValueTree slots[2];
    int activeSlot = 0;
    std::unique_ptr<PresetWatcher> watcher;
    int appliedPreset = -1;
    bool loadingState = false;
};
} // namespace sp
