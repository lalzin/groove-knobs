#pragma once

#include "PewPewDsp.h"

namespace pp
{
/** Pew Pew: the generic one-knob frame as an instrument (MIDI in, no audio
    input) + the drum-voice engine, with ROOM / ECHO knobs and the echo
    division. */
class PewPewProcessor final : public gk::OneKnobProcessor
{
public:
    PewPewProcessor();
    explicit PewPewProcessor (gk::PresetManager presets);

    juce::AudioProcessorEditor* createEditor() override;

    static gk::PresetManager loadBuiltInPresets();

    PewPewDsp& getPewDsp() noexcept { return static_cast<PewPewDsp&> (getEngine()); }
    juce::RangedAudioParameter& getRoomParameter() noexcept { return getKnobParameter (PewPewDsp::roomKnob); }
    juce::RangedAudioParameter& getEchoParameter() noexcept { return getKnobParameter (PewPewDsp::echoKnob); }
    juce::RangedAudioParameter& getVolumeParameter() noexcept { return getKnobParameter (PewPewDsp::volumeKnob); }
    juce::AudioParameterChoice& getDivisionParameter() noexcept { return getChoiceParameter (PewPewDsp::divChoice); }
    juce::AudioParameterBool& getUpParameter() noexcept { return getToggleParameter (PewPewDsp::upToggle); }
    juce::AudioParameterBool& getLongParameter() noexcept { return getToggleParameter (PewPewDsp::longToggle); }
    juce::AudioParameterBool& getRollParameter() noexcept { return getToggleParameter (PewPewDsp::rollToggle); }
    juce::AudioParameterChoice& getModeParameter() noexcept { return getChoiceParameter (PewPewDsp::modeChoice); }
    juce::AudioParameterChoice& getWaveParameter() noexcept { return getChoiceParameter (PewPewDsp::waveChoice); }

    /** The last WAV written by the chip and what it was made of (message
        thread; not saved): the same hit with the same settings gives it back. */
    struct LastHitFile
    {
        juce::String key;
        juce::File file;
    } lastHitFile;
};
} // namespace pp
