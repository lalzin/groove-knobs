#include "SpotlightProcessor.h"
#include "SpotlightEditor.h"
#include "SpotlightGuide.h"
#include <SpotlightPresets.h>

namespace sp
{
namespace
{
    juce::String dbText (float db) { return (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB"; }

    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = SP_PRODUCT_NAME;
        cfg.version = SP_VERSION_STRING;
        cfg.updateSlug = {}; // not on the website yet: no update check
        cfg.guideFr = spotlightGuideFr();
        cfg.guideEn = spotlightGuideEn();
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.presets = std::move (presets);
        cfg.amountParamId = "spotlight";
        cfg.amountParamName = "Spotlight";
        cfg.knobLowLabel = "OFF";
        cfg.knobHighLabel = "ON STAGE";
        cfg.allowMonoToStereo = true;
        cfg.tailSeconds = 0.5; // ambience (step 4) will set the real tail
        cfg.knobs = { { "tone", "Tone", "TONE", params::knobDefaults[params::tone] },
                      { "sibilance", "Sibilance", "SIBILANCE", params::knobDefaults[params::sibilance] },
                      { "double", "Double", "DOUBLE", params::knobDefaults[params::doubler] },
                      { "space", "Space", "SPACE", params::knobDefaults[params::space] } };
        gk::KnobSpec out { "output", "Output", "OUTPUT", 0.0f, params::outputMinDb, params::outputMaxDb, 1.0f, "dB" };
        out.textFromValue = [] (float v) { return dbText (v); };
        cfg.knobs.push_back (out);

        // the "..." panel (SpotlightEditor::SettingsPanel)
        auto percentOfCurve = [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; };
        auto trim = [&] (const char* id, const char* name, const char* caption, int k)
        {
            gk::KnobSpec s { id, name, caption, params::knobDefaults[k], 0.0f, params::trimMax, 1.0f, "" };
            s.textFromValue = percentOfCurve;
            s.late = true;
            cfg.knobs.push_back (s);
        };
        auto eqTrim = [&] (const char* id, const char* name, const char* caption)
        {
            gk::KnobSpec s { id, name, caption, 0.0f, -params::eqTrimDb, params::eqTrimDb, 1.0f, "" };
            s.textFromValue = [] (float v) { return dbText (v); };
            s.late = true;
            cfg.knobs.push_back (s);
        };
        trim ("levelTrim", "Leveler amount", "LEVEL", params::levelTrim);
        trim ("compTrim", "Compressor amount", "COMP", params::compTrim);
        gk::KnobSpec cut { "lowCut", "Low cut", "LOW CUT", 0.0f, 0.0f, params::lowCutMaxHz, 1.0f, "Hz" };
        cut.textFromValue = [] (float v) { return v < 20.0f ? juce::String ("AUTO") : juce::String (juce::roundToInt (v)) + " Hz"; };
        cut.late = true;
        cfg.knobs.push_back (cut);
        eqTrim ("bodyDb", "Body", "BODY");
        eqTrim ("presenceDb", "Presence", "PRESENCE");
        eqTrim ("airDb", "Air", "AIR");
        trim ("driveTrim", "Drive amount", "DRIVE", params::driveTrim);
        cfg.outputGainKnob = params::output;
        cfg.choices = { { "character", "Character", "CHARACTER", { "Tube", "Tape", "Console" }, params::tube } };
        cfg.switches = { { "hq", "High quality", "HQ", false, true } };
        return cfg;
    }
} // namespace

gk::PresetManager SpotlightProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { SPPresets::house_lead_json, SPPresets::house_lead_jsonSize },
        { SPPresets::disco_silk_json, SPPresets::disco_silk_jsonSize },
        { SPPresets::french_filtered_json, SPPresets::french_filtered_jsonSize },
        { SPPresets::radio_json, SPPresets::radio_jsonSize },
        { SPPresets::chop_punchy_json, SPPresets::chop_punchy_jsonSize },
        { SPPresets::natural_json, SPPresets::natural_jsonSize },
    };
    gk::PresetManager pm;
    for (const auto& e : entries)
    {
        const auto r = pm.add (juce::String::fromUTF8 (e.data, e.size));
        jassertquiet (r.wasOk());
    }
    return pm;
}

SpotlightProcessor::SpotlightProcessor() : SpotlightProcessor (loadBuiltInPresets()) {}

SpotlightProcessor::SpotlightProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<SpotlightEngine>())
{
}

juce::AudioProcessorEditor* SpotlightProcessor::createEditor()
{
    return new SpotlightEditor (*this);
}
} // namespace sp
