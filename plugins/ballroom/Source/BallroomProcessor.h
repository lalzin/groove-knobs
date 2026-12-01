#pragma once

#include "BallroomDsp.h"

namespace bl
{
/** BALLROOM: an algorithmic reverb, SPACE as the one knob: the dry / wet,
    0 .. 100 % (SpaceMap.h). SPACE and MIX are one: moving either moves the
    other. The room is the preset's: its mode and every setting (the JSON
    "room"), all of it in the ROOM panel; moving one of them there lights
    CUSTOM (the room is no longer the preset's) until a preset is loaded. */
class BallroomProcessor final : public gk::OneKnobProcessor, private juce::AudioProcessorValueTreeState::Listener
{
public:
    BallroomProcessor();
    explicit BallroomProcessor (gk::PresetManager presets);
    ~BallroomProcessor() override;

    juce::AudioProcessorEditor* createEditor() override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;
    static gk::PresetManager loadBuiltInPresets();

    BallroomDsp& getDsp() noexcept { return static_cast<BallroomDsp&> (getEngine()); }
    juce::RangedAudioParameter& getKnob (BallroomDsp::Knob k) noexcept { return getKnobParameter (k); }
    juce::AudioParameterChoice& getChoice (BallroomDsp::Choice c) noexcept { return getChoiceParameter (c); }

    /** Sets everything from preset `index` (message thread). */
    void applyPreset (int index);
    /** The current preset's room back, SPACE (the dry / wet) kept: CUSTOM's click (message thread). */
    void restoreRoom();
    /** SPACE -> MIX, or MIX -> SPACE when MIX moved last (message thread; it also runs on its own). */
    void applyMacro();
    /** A ROOM setting (other than MIX) moved since the preset was loaded: the editor shows "custom". */
    bool isCustom() const noexcept { return custom.load(); }

    /** PREDELAY synced to the tempo (BallroomDsp::PredelaySync; saved with the session). */
    void setPredelaySync (int s) { getDsp().getOptions().predelaySync = juce::jlimit (0, (int) BallroomDsp::numSyncs - 1, s); }
    int getPredelaySync() noexcept { return getDsp().getOptions().predelaySync.load(); }
    /** TAIL ON BYPASS: bypassed, the reverb's input is cut but its tail rings
        on over the dry (off: bypass is the dry at once, as before). Saved with the session. */
    void setTailAfterBypass (bool on) noexcept { tailAfterBypass = on; }
    bool getTailAfterBypass() const noexcept { return tailAfterBypass.load(); }

protected:
    void saveExtraState (juce::ValueTree& state) override;
    void loadExtraState (const juce::ValueTree& state) override;

private:
    void parameterChanged (const juce::String& id, float value) override;
    void handleUpdate();
    /** Runs handleUpdate on the message thread (the frame has its own AsyncUpdater). */
    struct Updater final : juce::AsyncUpdater
    {
        std::function<void()> fn;
        void handleAsyncUpdate() override { fn(); }
    };
    Updater updater;
    void set (juce::RangedAudioParameter& p, float plain);
    void process (juce::AudioBuffer<float>&, juce::MidiBuffer&, bool hostBypassed);
    /** applyPreset; keepSpace >= 0: SPACE kept at that value (restoreRoom). */
    void applyPresetKeeping (int index, float keepSpace);
    /** Sets a flag for a scope (atomics: the flags are read on the audio thread). */
    struct Raise
    {
        explicit Raise (std::atomic<bool>& f) : flag (f), old (f.exchange (true)) {}
        ~Raise() { flag = old; }
        std::atomic<bool>& flag;
        const bool old;
    };

    std::atomic<bool> custom { false }, macroPending { false }, presetPending { false };
    std::atomic<int> mixFollows { 1 }; // 1: MIX follows SPACE, 2: SPACE follows MIX
    std::atomic<bool> applying { false }; // our own changes do not mark "custom" (read on the audio thread too: automation)
    std::atomic<bool> loadingState { false };
    std::atomic<bool> tailAfterBypass { false };
    gk::LinearSmoother tailGain; // TAIL ON BYPASS: the tail added over the dry while bypassed
    int appliedPreset = -1;
};
} // namespace bl
