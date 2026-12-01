#pragma once

#include "SingItBackDsp.h"
#include "KeyListener.h"

namespace sib
{
/** Sing It Back: the generic one-knob frame (CROWD, no presets) + the crowd
    engine, with the scale bar (key, scale, snap) and the advanced panel. */
class SingItBackProcessor final : public gk::OneKnobProcessor, private juce::Timer
{
public:
    SingItBackProcessor();
    ~SingItBackProcessor() override;

    juce::AudioProcessorEditor* createEditor() override;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    /** Sessions saved before the names were in English ("Majeure", "Unisson",
        "Muette"...: the choices are saved by name) load the same choices. */
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** The English name of a choice saved by an older version (French), or the name itself. */
    static juce::String migrateChoiceName (const juce::String& paramId, const juce::String& saved);

    /** LISTEN: hears the input for ~8 bars (at the host's tempo, between 4
        and 30 s), then sets KEY and SCALE (Major / Minor). Message thread. */
    void startListening();
    void cancelListening() { listener.cancel(); }
    bool isListening() const noexcept { return listener.isListening(); }
    float listenProgress() const noexcept { return listener.progress(); }
    /** The last result (valid once a listening ended with something heard). */
    KeyListener::Result lastListenResult() const noexcept { return listener.result(); }
    /** Tests: runs the analysis of what was heard so far (the timer's job). */
    void pumpListener();

    SingItBackDsp& getDsp() noexcept { return static_cast<SingItBackDsp&> (getEngine()); }
    juce::RangedAudioParameter& getCrowdParameter() noexcept { return getAmountParameter(); }
    juce::AudioParameterBool& getSnapParameter() noexcept { return getSwitchParameter (SingItBackDsp::snapSwitch); }
    juce::RangedAudioParameter& getSpreadParameter() noexcept { return getKnobParameter (SingItBackDsp::spreadKnob); }
    juce::RangedAudioParameter& getHumanizeParameter() noexcept { return getKnobParameter (SingItBackDsp::humanizeKnob); }
    juce::RangedAudioParameter& getDropoutsParameter() noexcept { return getKnobParameter (SingItBackDsp::dropoutsKnob); }
    juce::RangedAudioParameter& getRoomParameter() noexcept { return getKnobParameter (SingItBackDsp::roomKnob); }
    juce::RangedAudioParameter& getVolumeParameter() noexcept { return getKnobParameter (SingItBackDsp::volumeKnob); }
    juce::AudioParameterChoice& getKeyParameter() noexcept { return getChoiceParameter (SingItBackDsp::keyChoice); }
    juce::AudioParameterChoice& getScaleParameter() noexcept { return getChoiceParameter (SingItBackDsp::scaleChoice); }
    juce::AudioParameterChoice& getHarmonyParameter() noexcept { return getChoiceParameter (SingItBackDsp::harmonyChoice); }
    juce::AudioParameterChoice& getVoicesParameter() noexcept { return getChoiceParameter (SingItBackDsp::voicesChoice); }
    juce::AudioParameterChoice& getRoomSizeParameter() noexcept { return getChoiceParameter (SingItBackDsp::roomSizeChoice); }
    juce::AudioParameterChoice& getStyleParameter() noexcept { return getChoiceParameter (SingItBackDsp::styleChoice); }
    juce::AudioParameterChoice& getResponseParameter() noexcept { return getChoiceParameter (SingItBackDsp::responseChoice); }
    juce::AudioParameterChoice& getNotationParameter() noexcept { return getChoiceParameter (SingItBackDsp::notationChoice); }
    juce::AudioParameterChoice& getHarmonySourceParameter() noexcept { return getChoiceParameter (SingItBackDsp::harmonySourceChoice); }
    // the voice panel
    juce::AudioParameterChoice& getPartParameter (int voice) noexcept { return getChoiceParameter (SingItBackDsp::partChoice0 + voice); }
    juce::RangedAudioParameter& getVoiceLevelParameter (int voice) noexcept { return getKnobParameter (SingItBackDsp::levelKnob0 + voice); }
    juce::RangedAudioParameter& getVoicePanParameter (int voice) noexcept { return getKnobParameter (SingItBackDsp::panKnob0 + voice); }
    juce::RangedAudioParameter& getVoiceSizeParameter (int voice) noexcept { return getKnobParameter (SingItBackDsp::sizeKnob0 + voice); }

private:
    void timerCallback() override { pumpListener(); }
    KeyListener listener;
};
} // namespace sib
