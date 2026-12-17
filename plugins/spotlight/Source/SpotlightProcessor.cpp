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
        cfg.tailSeconds = SpotlightEngine::tailSeconds();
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
        trim ("deessTrim", "De-esser amount", "DE-ESS", params::deessTrim);
        gk::KnobSpec sFreq { "deessFreq", "De-esser frequency", "S FREQ", 0.0f, 0.0f, params::deessFreqMaxHz, 1.0f, "Hz" };
        sFreq.textFromValue = [] (float v) { return v < params::deessFreqMinHz ? juce::String ("AUTO") : juce::String (v / 1000.0f, 1) + " kHz"; };
        sFreq.late = true;
        cfg.knobs.push_back (sFreq);
        auto freq = [&] (const char* id, const char* name, const char* caption, int k, float lo, float hi)
        {
            gk::KnobSpec s { id, name, caption, params::knobDefaults[k], lo, hi, 1.0f, "Hz" };
            s.skew = std::log (0.5f) / std::log ((std::sqrt (lo * hi) - lo) / (hi - lo)); // geometric middle at the centre
            s.textFromValue = [] (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
            s.late = true;
            cfg.knobs.push_back (s);
        };
        freq ("bodyHz", "Body frequency", "BODY FREQ", params::bodyHz, params::bodyHzMin, params::bodyHzMax);
        freq ("presenceHz", "Presence frequency", "PRESENCE FREQ", params::presenceHz, params::presenceHzMin, params::presenceHzMax);
        freq ("airHz", "Air frequency", "AIR FREQ", params::airHz, params::airHzMin, params::airHzMax);
        trim ("reso", "Resonance suppressor amount", "RESO", params::reso);
        // SPACE row (step 4)
        gk::KnobSpec div { "delayDiv", "Delay division", "DELAY", params::knobDefaults[params::delayDiv], 0.0f,
                           (float) (params::numDelayDivisions - 1), 1.0f, "" };
        div.textFromValue = [] (float v) {
            const char* names[] { "1/8", "1/8 D", "1/4", "1/4 D" };
            return juce::String (names[juce::jlimit (0, params::numDelayDivisions - 1, juce::roundToInt (v))]);
        };
        div.late = true;
        cfg.knobs.push_back (div);
        trim ("echoTrim", "Echo amount", "ECHO", params::echoTrim);
        gk::KnobSpec decay { "decay", "Plate decay", "DECAY", params::knobDefaults[params::decay], params::decayMinSeconds,
                             params::decayMaxSeconds, 1.0f, "s" };
        decay.textFromValue = [] (float v) { return juce::String (v, 1) + " s"; };
        decay.late = true;
        cfg.knobs.push_back (decay);
        gk::KnobSpec duck { "duck", "Ambience ducking", "DUCK", params::knobDefaults[params::duck], 0.0f, 1.0f, 1.0f, "%" };
        duck.late = true;
        cfg.knobs.push_back (duck);
        jassert (cfg.knobs.size() == (size_t) params::numKnobs);
        cfg.presetSetsParameters = true; // a preset sets TONE, SIBILANCE, CHARACTER and the fine settings
        cfg.outputGainKnob = params::output;
        cfg.choices = { { "character", "Character", "CHARACTER", { "Tube", "Tape", "Console" }, params::tube } };
        cfg.switches = { { "hq", "High quality", "HQ", false, true },
                         { "listen", "De-esser listen", "LISTEN", false, true } };
        return cfg;
    }
} // namespace

gk::PresetManager SpotlightProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { SPPresets::house_lead_json, SPPresets::house_lead_jsonSize },
        { SPPresets::pop_shine_json, SPPresets::pop_shine_jsonSize },
        { SPPresets::disco_silk_json, SPPresets::disco_silk_jsonSize },
        { SPPresets::soul_warm_json, SPPresets::soul_warm_jsonSize },
        { SPPresets::french_filtered_json, SPPresets::french_filtered_jsonSize },
        { SPPresets::chop_punchy_json, SPPresets::chop_punchy_jsonSize },
        { SPPresets::rap_front_json, SPPresets::rap_front_jsonSize },
        { SPPresets::airy_backs_json, SPPresets::airy_backs_jsonSize },
        { SPPresets::natural_json, SPPresets::natural_jsonSize },
        { SPPresets::podcast_clear_json, SPPresets::podcast_clear_jsonSize },
        { SPPresets::radio_json, SPPresets::radio_jsonSize },
        { SPPresets::telephone_json, SPPresets::telephone_jsonSize },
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

/** Applies a preset's settings when it is chosen (on the message thread). */
class SpotlightProcessor::PresetWatcher final : private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    explicit PresetWatcher (SpotlightProcessor& p) : proc (p) { proc.getValueTreeState().addParameterListener ("preset", this); }
    ~PresetWatcher() override
    {
        proc.getValueTreeState().removeParameterListener ("preset", this);
        cancelPendingUpdate();
    }

private:
    void parameterChanged (const juce::String&, float) override
    {
        if (juce::MessageManager::existsAndIsCurrentThread())
            handleAsyncUpdate();
        else
            triggerAsyncUpdate();
    }
    void handleAsyncUpdate() override { proc.applyPreset (proc.getPresetParameter().getIndex()); }
    SpotlightProcessor& proc;
};

SpotlightProcessor::SpotlightProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<SpotlightEngine>())
{
    applyPreset (0);
    watcher = std::make_unique<PresetWatcher> (*this);
}

SpotlightProcessor::~SpotlightProcessor() = default;

void SpotlightProcessor::applyPreset (int index)
{
    if (loadingState || index == appliedPreset || index < 0 || index >= getPresets().size())
        return;
    appliedPreset = index;
    const auto values = getPresets()[index].json.getProperty ("params", {});
    auto set = [] (juce::RangedAudioParameter& p, float plain)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.convertTo0to1 (plain));
        p.endChangeGesture();
    };
    // every knob but OUTPUT (the player's level): the preset's value, or the default
    const auto& knobs = getConfig().knobs;
    for (int k = 0; k < (int) knobs.size(); ++k)
        if (k != params::output)
            set (getKnobParameter (k), (float) values.getProperty (knobs[(size_t) k].id, knobs[(size_t) k].defaultValue));
    auto& ch = getChoiceParameter (params::character);
    const int c = juce::jmax (0, ch.choices.indexOf (values.getProperty ("character", "Tube").toString()));
    set (ch, (float) c);
    // LISTEN is a monitoring switch: a new preset is heard in full
    auto& listen = getSwitchParameter (params::listen);
    if (listen.get())
        set (listen, 0.0f);
}

void SpotlightProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // the saved settings win over the preset's: the restored preset counts as applied
    loadingState = true;
    OneKnobProcessor::setStateInformation (data, sizeInBytes);
    loadingState = false;
    appliedPreset = getPresetParameter().getIndex();
}

//==============================================================================
// A/B compare: a slot is a ValueTree "Slot" (plain values, choices by name),
// saved with the plugin state as a child "ABCompare" { active, Slot A, Slot B }.
namespace
{
    const juce::Identifier slotTag ("Slot"), abTag ("ABCompare"), abAmountId ("amount"), abPresetId ("preset"), abActiveId ("active"),
        abNameId ("name");

    void setPlain (juce::RangedAudioParameter& p, float plain)
    {
        const float v = p.convertTo0to1 (plain);
        if (juce::exactlyEqual (v, p.getValue()))
            return;
        p.beginChangeGesture();
        p.setValueNotifyingHost (v);
        p.endChangeGesture();
    }
} // namespace

juce::ValueTree SpotlightProcessor::captureSlot()
{
    juce::ValueTree slot (slotTag);
    auto& amount = getAmountParameter();
    slot.setProperty (abAmountId, amount.convertFrom0to1 (amount.getValue()), nullptr);
    if (hasPresetParameter())
        slot.setProperty (abPresetId, getPresetParameter().getIndex(), nullptr);
    const auto& cfg = getConfig();
    for (int k = 0; k < getNumKnobs(); ++k)
    {
        auto& p = getKnobParameter (k);
        slot.setProperty (cfg.knobs[(size_t) k].id, p.convertFrom0to1 (p.getValue()), nullptr);
    }
    for (int c = 0; c < getNumChoices(); ++c)
        slot.setProperty (cfg.choices[(size_t) c].id, getChoiceParameter (c).getCurrentChoiceName(), nullptr);
    for (int w = 0; w < getNumSwitches(); ++w)
        if (w != params::listen)
            slot.setProperty (cfg.switches[(size_t) w].id, getSwitchParameter (w).get(), nullptr);
    return slot;
}

void SpotlightProcessor::restoreSlot (const juce::ValueTree& slot)
{
    if (! slot.hasType (slotTag))
        return;
    // the preset first (it sets the knobs), then the slot's own values over
    // it; LISTEN (monitoring) stays as it is, even if the preset changes
    auto& listen = getSwitchParameter (params::listen);
    const bool listening = listen.get();
    if (hasPresetParameter() && slot.hasProperty (abPresetId))
        setPlain (getPresetParameter(), (float) juce::jlimit (0, getPresets().size() - 1, (int) slot.getProperty (abPresetId)));
    const auto& cfg = getConfig();
    for (int k = 0; k < getNumKnobs(); ++k)
    {
        const auto& spec = cfg.knobs[(size_t) k];
        if (slot.hasProperty (spec.id))
            setPlain (getKnobParameter (k), juce::jlimit (spec.minimum, spec.maximum, (float) slot.getProperty (spec.id)));
    }
    for (int c = 0; c < getNumChoices(); ++c)
    {
        const auto& spec = cfg.choices[(size_t) c];
        if (const int idx = spec.options.indexOf (slot.getProperty (spec.id).toString()); idx >= 0)
            setPlain (getChoiceParameter (c), (float) idx);
    }
    for (int w = 0; w < getNumSwitches(); ++w)
        if (w != params::listen && slot.hasProperty (cfg.switches[(size_t) w].id))
            setPlain (getSwitchParameter (w), (bool) slot.getProperty (cfg.switches[(size_t) w].id) ? 1.0f : 0.0f);
    if (slot.hasProperty (abAmountId))
        setPlain (getAmountParameter(), juce::jlimit (0.0f, 1.0f, (float) slot.getProperty (abAmountId)));
    setPlain (listen, listening ? 1.0f : 0.0f);
}

void SpotlightProcessor::selectSlot (int slot)
{
    JUCE_ASSERT_MESSAGE_THREAD
    slot = juce::jlimit (0, 1, slot);
    if (slot == activeSlot)
        return;
    juce::ValueTree target;
    {
        const juce::ScopedLock sl (slotLock);
        slots[activeSlot] = captureSlot();
        if (! slots[slot].isValid())
            slots[slot] = slots[activeSlot].createCopy();
        target = slots[slot];
        activeSlot = slot;
    }
    restoreSlot (target);
}

void SpotlightProcessor::copyToOtherSlot()
{
    JUCE_ASSERT_MESSAGE_THREAD
    const juce::ScopedLock sl (slotLock);
    slots[1 - activeSlot] = captureSlot();
}

void SpotlightProcessor::saveExtraState (juce::ValueTree& state)
{
    juce::ValueTree ab (abTag);
    const juce::ScopedLock sl (slotLock);
    ab.setProperty (abActiveId, activeSlot, nullptr);
    for (int i = 0; i < 2; ++i)
    {
        // the active slot is what is heard now; the other one as kept
        auto slot = i == activeSlot ? captureSlot() : slots[i].createCopy();
        if (slot.isValid())
        {
            slot.setProperty (abNameId, i == 0 ? "A" : "B", nullptr);
            ab.appendChild (slot, nullptr);
        }
    }
    state.appendChild (ab, nullptr);
}

void SpotlightProcessor::loadExtraState (const juce::ValueTree& state)
{
    const juce::ScopedLock sl (slotLock);
    slots[0] = slots[1] = {};
    activeSlot = 0;
    const auto ab = state.getChildWithName (abTag);
    if (! ab.isValid())
        return;
    activeSlot = juce::jlimit (0, 1, (int) ab.getProperty (abActiveId, 0));
    for (const auto& slot : ab)
        if (slot.hasType (slotTag))
            slots[slot.getProperty (abNameId).toString() == "B" ? 1 : 0] = slot.createCopy();
}

juce::AudioProcessorEditor* SpotlightProcessor::createEditor()
{
    return new SpotlightEditor (*this);
}
} // namespace sp
