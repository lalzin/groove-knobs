#pragma once

#include "HandsUpDsp.h"

namespace hu
{
/** HANDS UP: the one-knob frame as an instrument (MIDI in, no audio input);
    the big knob is HYPE. Step 1: the roll engine, a generic editor. */
class HandsUpProcessor final : public gk::OneKnobProcessor
{
public:
    HandsUpProcessor();
    explicit HandsUpProcessor (gk::PresetManager presets);

    juce::AudioProcessorEditor* createEditor() override;

    static gk::PresetManager loadBuiltInPresets();

    HandsUpDsp& getHandsUpDsp() noexcept { return static_cast<HandsUpDsp&> (getEngine()); }
    juce::RangedAudioParameter& getHypeParameter() noexcept { return getAmountParameter(); }
    juce::RangedAudioParameter& getKnob (HandsUpDsp::Knob k) noexcept { return getKnobParameter (k); }
    juce::AudioParameterChoice& getChoice (HandsUpDsp::Choice c) noexcept { return getChoiceParameter (c); }
};
} // namespace hu
