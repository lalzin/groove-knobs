#include "HandsUpProcessor.h"
#include <HandsUpPresets.h>

namespace hu
{
namespace
{
    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = HU_PRODUCT_NAME;
        cfg.version = HU_VERSION_STRING;
        cfg.updateSlug = "hands-up"; // key in lalzin.com/plugins/versions.json
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.presets = std::move (presets);
        cfg.isInstrument = true;
        // one preset until step 5 (the 12 presets): no "preset" parameter yet
        // (auval refuses a list with a single entry)
        cfg.hasPresetParameter = false;
        cfg.amountParamId = "hype";
        cfg.amountParamName = "Hype";
        cfg.defaultAmount = 0.0f;
        cfg.knobLowLabel = "CHILL";
        cfg.knobHighLabel = "HYPE";
        // HandsUpDsp::Knob order
        cfg.knobs = { { "swing", "Swing", "SWING", 0.0f, 0.0f, 0.75f },
                      { "human", "Human", "HUMAN", 0.05f, 0.0f, 0.2f },
                      { "freeRate", "Free rate", "RATE", 16.0f, 2.0f, 64.0f, 0.5f, "Hz" },
                      { "volume", "Volume", "VOL", 0.0f, -60.0f, 6.0f, 3.02f, "dB" } };
        cfg.outputGainKnob = HandsUpDsp::volumeKnob;
        // HandsUpDsp::Choice order
        cfg.choices = { { "autoRise", "Auto rise", "AUTO RISE", { "Off", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars" }, 4 },
                        { "roll", "Roll", "ROLL", { "Ramp", "Fixed", "Free" }, 0 },
                        { "rampStyle", "Ramp style", "RAMP", { "Step", "Smooth" }, 0 },
                        { "rampTop", "Ramp top", "TOP", { "1/32", "1/64" }, 0 },
                        { "division", "Division", "DIV", { "1/4", "1/8", "1/16", "1/32", "1/64", "1/128" }, 2 },
                        { "feel", "Feel", "FEEL", { "Straight", "Triplet", "Dotted" }, 0 } };
        cfg.engineAlwaysRuns = true; // hits keep ringing at any knob position
        cfg.featuresFromOutput = true;
        cfg.tailSeconds = 1.0;
        return cfg;
    }
} // namespace

gk::PresetManager HandsUpProcessor::loadBuiltInPresets()
{
    gk::PresetManager pm;
    const auto r = pm.add (juce::String::fromUTF8 (HUPresets::hands_up_json, HUPresets::hands_up_jsonSize));
    jassertquiet (r.wasOk());
    return pm;
}

HandsUpProcessor::HandsUpProcessor() : HandsUpProcessor (loadBuiltInPresets()) {}

HandsUpProcessor::HandsUpProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<HandsUpDsp>())
{
}

juce::AudioProcessorEditor* HandsUpProcessor::createEditor()
{
    // step 1: the host's generic controls (the real editor comes at step 6)
    return new juce::GenericAudioProcessorEditor (*this);
}
} // namespace hu
