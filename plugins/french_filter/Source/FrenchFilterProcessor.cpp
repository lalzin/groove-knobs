#include "FrenchFilterProcessor.h"
#include "FrenchFilterGuide.h"
#include "FrenchFilterEditor.h"
#include <FrenchFilterPresets.h>

namespace ff
{
namespace
{
    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = FF_PRODUCT_NAME;
        cfg.version = FF_VERSION_STRING;
        cfg.updateSlug = "french-filter"; // key in lalzin.com/plugins/versions.json
        cfg.guideFr = frenchFilterGuideFr(); // the "?" guide (FrenchFilterGuide.h, generated)
        cfg.guideEn = frenchFilterGuideEn();
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.bipolar = true; // centre = neutral, left = low-pass side, right = high-pass side
        cfg.presets = std::move (presets);
        // FREE TAIL (off: the room is cut when the knob is back at the centre,
        // as on a DJM - see FrenchFilterDsp::beginHostBlock)
        cfg.switches = { { "freeTail", "Free tail", "TAIL", false } };
        // the longest room (Dub Wash: size 0.95) falls by 60 dB in ~6.6 s after
        // a loud input (test "9. Tail"): 8 s
        cfg.tailSeconds = FrenchFilterProcessor::tailSeconds;
        return cfg;
    }
} // namespace

gk::PresetManager FrenchFilterProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { FFPresets::filtered_disco_json, FFPresets::filtered_disco_jsonSize },
        { FFPresets::sunrise_sweep_json, FFPresets::sunrise_sweep_jsonSize },
        { FFPresets::muffled_club_json, FFPresets::muffled_club_jsonSize },
        { FFPresets::acid_disco_json, FFPresets::acid_disco_jsonSize },
        { FFPresets::touch_98_json, FFPresets::touch_98_jsonSize },
        { FFPresets::robot_funk_json, FFPresets::robot_funk_jsonSize },
        { FFPresets::sounds_better_json, FFPresets::sounds_better_jsonSize },
        { FFPresets::lady_groove_json, FFPresets::lady_groove_jsonSize },
        { FFPresets::space_json, FFPresets::space_jsonSize },
        { FFPresets::clean_cut_json, FFPresets::clean_cut_jsonSize },
        { FFPresets::sub_diver_json, FFPresets::sub_diver_jsonSize },
        { FFPresets::dub_wash_json, FFPresets::dub_wash_jsonSize },
        { FFPresets::stereo_swirl_json, FFPresets::stereo_swirl_jsonSize },
        { FFPresets::hard_pump_json, FFPresets::hard_pump_jsonSize },
        { FFPresets::crunch_loop_json, FFPresets::crunch_loop_jsonSize },
        { FFPresets::laser_riser_json, FFPresets::laser_riser_jsonSize },
        // build-ups / risers (0.1.12): appended, the earlier indices stay
        { FFPresets::soft_build_json, FFPresets::soft_build_jsonSize },
        { FFPresets::festival_build_json, FFPresets::festival_build_jsonSize },
        { FFPresets::barber_pole_json, FFPresets::barber_pole_jsonSize },
        { FFPresets::noise_wash_json, FFPresets::noise_wash_jsonSize },
        { FFPresets::snare_roll_json, FFPresets::snare_roll_jsonSize },
        { FFPresets::drop_ready_json, FFPresets::drop_ready_jsonSize },
    };

    gk::PresetManager pm;
    for (const auto& e : entries)
    {
        const auto r = pm.add (juce::String::fromUTF8 (e.data, e.size));
        jassertquiet (r.wasOk());
    }
    return pm;
}

FrenchFilterProcessor::FrenchFilterProcessor()
    : FrenchFilterProcessor (loadBuiltInPresets())
{
}

FrenchFilterProcessor::FrenchFilterProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<FrenchFilterDsp>())
{
}

void FrenchFilterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto& dsp = getFrenchFilterDsp();
    dsp.beginHostBlock();
    OneKnobProcessor::processBlock (buffer, midi);
    dsp.finishHostBlock (buffer, buffer.getNumSamples(), getBypassParameterObject().get());
}

void FrenchFilterProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto& dsp = getFrenchFilterDsp();
    dsp.beginHostBlock();
    OneKnobProcessor::processBlockBypassed (buffer, midi);
    dsp.finishHostBlock (buffer, buffer.getNumSamples(), true);
}

void FrenchFilterProcessor::reset()
{
    OneKnobProcessor::reset();
    getFrenchFilterDsp().clearTail();
}

juce::AudioProcessorEditor* FrenchFilterProcessor::createEditor()
{
    return new FrenchFilterEditor (*this);
}
} // namespace ff
