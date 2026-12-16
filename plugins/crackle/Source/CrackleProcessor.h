#pragma once

#include "CrackleDsp.h"

namespace crackle
{
/** CRACKLE: the one-knob frame as an effect. GRAIN is the main knob; every
    effect has its own knob and an AUTO switch: on AUTO it follows GRAIN (its
    curve, GrainMap.h), moved by hand or automated it is its own (AUTO goes
    off; clicking the indicator gives it back to GRAIN). A preset sets GRAIN,
    its saturation TYPE and the knobs it names (the others back on AUTO). */
class CrackleProcessor final : public gk::OneKnobProcessor
{
public:
    CrackleProcessor();
    explicit CrackleProcessor (gk::PresetManager presets);
    ~CrackleProcessor() override;

    juce::AudioProcessorEditor* createEditor() override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static gk::PresetManager loadBuiltInPresets();

    CrackleDsp& getCrackleDsp() noexcept { return static_cast<CrackleDsp&> (getEngine()); }
    juce::AudioParameterChoice& getTypeParameter() noexcept { return getChoiceParameter (CrackleDsp::typeChoice); }
    /** AGE: Off, then the sound gets older (GRAIN from 0 up to the knob) over
        8 / 16 / 32 / 64 bars from the start of the song, then cleaner (from
        the knob down to 0) over 8 / 16 / 32 / 64 bars. */
    juce::AudioParameterChoice& getAgeParameter() noexcept { return getChoiceParameter (CrackleDsp::ageChoice); }
    static const juce::StringArray& ageNames();
    /** AGE's ramp (0..1, 1 = the knob) at a song position (quarter notes from
        PPQ 0) for an AGE index; deterministic. */
    static float ageRampAt (int ageIndex, double beats, double beatsPerBar) noexcept;
    /** (UI) AGE is acting now (on, the host playing with a position). The
        GRAIN heard is then getFeatures().amount, not the knob. */
    bool isAging() const noexcept { return aging.load (std::memory_order_relaxed); }

    float amountTargetFor (float amount01, const gk::BlockTiming& timing, bool& jump) noexcept override;
    /** An effect knob's AUTO switch (knob: CrackleDsp::bandKnob ... radioKnob). */
    juce::AudioParameterBool& getAutoParameter (int knob) noexcept { return getSwitchParameter (knob - CrackleDsp::firstEffect); }
    static bool isEffectKnob (int knob) noexcept { return knob >= CrackleDsp::firstEffect && knob < CrackleDsp::firstEffect + CrackleDsp::numEffects; }

    /** Sets GRAIN, TYPE and the knobs from preset `index` (message thread);
        `again`: even if it is the one applied last (re-picked by the player). */
    void applyPreset (int index, bool again = false);
    /** The player picks a preset (the preset bar's menu): the same one again
        gives its settings back after tweaks. Message thread. */
    void choosePreset (int index);

    void saveExtraState (juce::ValueTree& state) override;
    void loadExtraState (const juce::ValueTree& state) override;
    /** "New dust": another random sequence of crackles, hiss and dropouts. */
    void newDust();
    static std::uint32_t randomSeed();

private:
    class Watcher;
    std::unique_ptr<Watcher> watcher;
    int appliedPreset = -1;
    bool loadingState = false, applying = false;
    bool agePlaying = false;      // (audio thread) the transport was playing at the last block
    std::atomic<bool> aging { false };
    friend class Watcher;
};
} // namespace crackle
