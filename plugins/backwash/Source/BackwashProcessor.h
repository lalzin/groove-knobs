#pragma once

#include "BackwashDsp.h"
#include "Studio/StudioState.h"
#include "FxStrip.h"

namespace bw
{
/** Backwash: the generic one-knob frame + the reverse-reverb engine, with two
    chips (LONG, SHIMMER), 2 s of latency or none in LIVE mode (LIVE, LOCK). */
class BackwashProcessor final : public gk::OneKnobProcessor
{
public:
    BackwashProcessor();
    explicit BackwashProcessor (gk::PresetManager presets);

    juce::AudioProcessorEditor* createEditor() override;

    static gk::PresetManager loadBuiltInPresets();

    BackwashDsp& getBackwashDsp() noexcept { return static_cast<BackwashDsp&> (getEngine()); }
    juce::AudioParameterBool& getLongParameter() noexcept { return getToggleParameter (BackwashDsp::longToggle); }
    juce::AudioParameterBool& getShimmerParameter() noexcept { return getToggleParameter (BackwashDsp::shimmerToggle); }
    juce::AudioParameterBool& getLiveParameter() noexcept { return getSwitchParameter (BackwashDsp::liveSwitch); }
    juce::AudioParameterBool& getLockParameter() noexcept { return getSwitchParameter (BackwashDsp::lockSwitch); }
    juce::AudioParameterChoice& getSwellLengthParameter() noexcept { return getChoiceParameter (BackwashDsp::lengthChoice); }
    juce::AudioParameterChoice& getHitsParameter() noexcept { return getChoiceParameter (BackwashDsp::targetChoice); }

    /** The last WAV written by the chip and what it was made of (message
        thread; not saved): the same request gives the same file back. */
    struct LastBounce
    {
        juce::String key;
        juce::File file;
    } lastBounce;
    /** The WAV chip's export choices (right-click), saved with the state. */
    std::atomic<int> wavBars { 1 };
    std::atomic<bool> wavWithDry { false };

    /** Backwash 2: the FX of the EFFECT page (on the swells, in real time; saved with the session). */
    FxParams liveFx { "lfx" };
    /** STUDIO (Backwash 2): the take, its words, the modes' settings. */
    studio::StudioState studio;
    /** The editor's page (0 LIVE, 1 STUDIO), saved with the session. */
    std::atomic<int> editorPage { 0 };
    /** GRAB: the last whole bars heard become the take. Empty: ok, else why not. */
    juce::String grabTake();

    /** REC (message thread): records the next CAPTURE bars from the next bar
        line played, then makes them the take. pollRecord() moves it on (the
        editor's timer); its text is the status to show. */
    struct RecordStatus
    {
        enum State { off, waiting, recording, done, failed } state = off;
        int bar = 0, bars = 0; // while recording: the bar under way (1..bars)
        juce::String error;
    };
    void startRecord();
    void cancelRecord() noexcept { recState = RecordStatus::off; }
    bool isRecording() const noexcept { return recState == RecordStatus::waiting || recState == RecordStatus::recording; }
    RecordStatus pollRecord();
    RecordStatus::State pollRecordState() const noexcept { return recState; }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    void processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override;
    using gk::OneKnobProcessor::processBlock;
    using gk::OneKnobProcessor::processBlockBypassed;

    void saveExtraState (juce::ValueTree& state) override;
    void loadExtraState (const juce::ValueTree& state) override;

private:
    RecordStatus::State recState = RecordStatus::off; // (message thread)
    int recBars = 1;
    double recStartBar = 0.0;
};
} // namespace bw
