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
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    using OneKnobProcessor::processBlock;
    using OneKnobProcessor::processBlockBypassed;

    juce::AudioParameterBool& getFreeTailParameter() noexcept { return getSwitchParameter (FrenchFilterDsp::freeTailSwitch); }

    //== DROP ====================================================================
    /** DROP: pressed while the knob is off-centre, the knob goes back to the
        centre exactly on the next beat / bar / 2 bars (DROP AT) of the host's
        transport, or at once when the transport is stopped or gives no
        position. Pressed again before the boundary: cancelled.
        "drop" is a host switch (MIDI-mappable): its rising edge arms or
        cancels, and the processor sets it back off. The return lands on the
        boundary: the knob glides to the centre in dropRampSeconds and the
        frame's dry / wet crossfade follows, both finished on the boundary's
        sample (dropLeadSamples before it), then the centre is the usual
        bit-exact centre. Once it happened, the "amount" parameter itself is set
        to the centre on the message thread (with a gesture); until then the
        frame holds the knob there (OneKnobProcessor::holdAmount). */
    static constexpr int dropSwitch = 1;
    static constexpr int dropAtChoice = 0;
    enum DropAt { dropAtBeat = 0, dropAtBar, dropAtTwoBars };
    static constexpr double dropRampSeconds = 0.003;
    juce::AudioParameterBool& getDropParameter() noexcept { return getSwitchParameter (dropSwitch); }
    juce::AudioParameterChoice& getDropAtParameter() noexcept { return getChoiceParameter (dropAtChoice); }
    /** UI: a drop is waiting for its boundary. */
    bool isDropArmed() const noexcept { return dropArmedUi.load (std::memory_order_relaxed); }
    /** UI: beats of the time signature left before the drop (while armed). */
    float getDropBeatsLeft() const noexcept { return dropBeatsLeftUi.load (std::memory_order_relaxed); }
    /** UI: incremented each time a drop happens. */
    int getDropCount() const noexcept { return dropCount.load (std::memory_order_relaxed); }
    /** Samples between the start of the glide and the boundary. */
    int dropLeadSamples() const noexcept;
    /** Message thread: what the audio thread asked (the knob to the centre
        after a drop, the DROP switch back off). Runs by itself (AsyncUpdater);
        tests call it directly. */
    void applyDropActions();
    /** The next boundary after `ppq` (quarter notes) for a DROP AT choice,
        with the host's bar start when it gives one (`lastBarStart` < 0: none). */
    static double nextDropBoundary (double ppq, int dropAt, double beatsPerBar, double beatLength, double lastBarStart) noexcept;

    void setStateInformation (const void* data, int sizeInBytes) override;

    /** The built-in presets, in display order (from BinaryData). */
    static gk::PresetManager loadBuiltInPresets();

    FrenchFilterDsp& getFrenchFilterDsp() noexcept { return static_cast<FrenchFilterDsp&> (getEngine()); }

private:
    void updateDrop (int numSamples) noexcept; // audio thread, before the frame
    void startDrop (int offset, float amount) noexcept;
    bool readTransport (double& ppq, double& beatsPerSample, double& beatsPerBar, double& beatLength, double& lastBarStart) const noexcept;

    struct DropMessenger final : public juce::AsyncUpdater
    {
        explicit DropMessenger (FrenchFilterProcessor& p) : owner (p) {}
        void handleAsyncUpdate() override { owner.applyDropActions(); }
        FrenchFilterProcessor& owner;
    };
    DropMessenger dropMessenger { *this };

    // audio thread
    bool dropArmed = false, lastDropPressed = false;
    int armedDropAt = -1;
    double dropBoundary = 0.0; // quarter notes
    double preparedRate = 44100.0;
    // between threads
    std::atomic<bool> dropArmedUi { false }, centrePending { false }, resetSwitchPending { false };
    std::atomic<bool> ignoreDropEdge { false }, disarmRequested { false };
    std::atomic<float> dropBeatsLeftUi { 0.0f }, amountAtDrop { 0.5f };
    std::atomic<int> dropCount { 0 };
};
} // namespace ff
