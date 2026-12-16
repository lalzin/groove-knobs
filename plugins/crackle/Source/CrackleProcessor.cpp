#include "CrackleProcessor.h"
#include "CrackleGuide.h"
#include "CrackleEditor.h"
#include <CracklePresets.h>

namespace crackle
{
namespace
{
    const juce::StringArray typeNames { "Tube", "Transformer", "Speaker", "Tape", "Fold", "Hard" };

    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = CR_PRODUCT_NAME;
        cfg.version = CR_VERSION_STRING;
        cfg.updateSlug = "crackle"; // key in lalzin.com/plugins/versions.json
        cfg.guideFr = crackleGuideFr(); // the "?" guide (CrackleGuide.h, generated)
        cfg.guideEn = crackleGuideEn();
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.presets = std::move (presets);
        cfg.amountParamId = "grain";
        cfg.amountParamName = "Grain";
        cfg.knobLowLabel = "CLEAN";
        cfg.knobHighLabel = "GRAIN";
        // in CrackleDsp::Knob order; FOCUS on a log scale (1 kHz near the middle)
        const float hzSkew = 0.2f;
        cfg.knobs = { { "mix", "Mix", "MIX", 1.0f },
                      { "band", "Band", "BAND", 0.0f },
                      { "wow", "Wow", "WOW", 0.0f },
                      { "flutter", "Flutter", "FLUTTER", 0.0f },
                      { "hiss", "Hiss", "HISS", 0.0f },
                      { "saturation", "Saturation", "SAT", 0.0f },
                      { "vinyl", "Vinyl", "VINYL", 0.0f },
                      { "dropout", "Dropout", "DROPOUT", 0.0f },
                      { "crush", "Crush", "CRUSH", 0.0f },
                      { "radio", "Radio", "RADIO", 0.0f },
                      { "noise", "Noise", "NOISE", 0.5f },
                      { "focusLow", "Focus low", "FOCUS LO", 20.0f, 20.0f, 20000.0f, hzSkew, "Hz" },
                      { "focusHigh", "Focus high", "FOCUS HI", 20000.0f, 20.0f, 20000.0f, hzSkew, "Hz" },
                      { "level", "Volume", "VOL", 0.0f, -60.0f, 6.0f, 3.02f, "dB" } };
        // an effect's knob turns its AUTO off when moved: a meta parameter (auval)
        for (int k = CrackleDsp::firstEffect; k < CrackleDsp::firstEffect + CrackleDsp::numEffects; ++k)
            cfg.knobs[(size_t) k].meta = true;
        // AUTO: each effect follows GRAIN until it is moved
        for (const auto* id : { "band", "wow", "flutter", "hiss", "saturation", "vinyl", "dropout", "crush", "radio" })
            cfg.switches.push_back ({ juce::String (id) + "Auto", juce::String (id).substring (0, 1).toUpperCase() + juce::String (id).substring (1) + " auto",
                                      "AUTO", true });
        cfg.choices = { { "type", "Saturation type", "TYPE", typeNames, (int) SatType::tape, true },
                        // (appended after 0.2.0: Off is the old sound)
                        { "age", "Age", "AGE", CrackleProcessor::ageNames(), 0, true } };
        cfg.editorBuildsControls = false;
        cfg.presetSetsParameters = true; // a preset sets GRAIN, TYPE and the knobs (auval: a meta parameter)
        cfg.tailSeconds = 0.1;
        // VOL: the frame's output gain, after MIX and the GRAIN crossfade (it
        // used to be inside the effect: it did nothing at GRAIN 0)
        cfg.outputGainKnob = CrackleDsp::levelKnob;
        return cfg;
    }
} // namespace

/** Applies a preset when it changes, and turns an effect's AUTO off when its
    knob is moved (by hand or automation). Parameter callbacks may come from
    the audio thread: both are done on the message thread. */
class CrackleProcessor::Watcher final : private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    explicit Watcher (CrackleProcessor& p) : proc (p)
    {
        auto& s = proc.getValueTreeState();
        s.addParameterListener ("preset", this);
        for (int k = CrackleDsp::firstEffect; k < CrackleDsp::firstEffect + CrackleDsp::numEffects; ++k)
            s.addParameterListener (proc.getConfig().knobs[(size_t) k].id, this);
    }
    ~Watcher() override
    {
        auto& s = proc.getValueTreeState();
        s.removeParameterListener ("preset", this);
        for (int k = CrackleDsp::firstEffect; k < CrackleDsp::firstEffect + CrackleDsp::numEffects; ++k)
            s.removeParameterListener (proc.getConfig().knobs[(size_t) k].id, this);
        cancelPendingUpdate();
    }

private:
    void parameterChanged (const juce::String& id, float) override
    {
        if (id != "preset")
        {
            if (proc.applying || proc.loadingState)
                return;
            for (int k = CrackleDsp::firstEffect; k < CrackleDsp::firstEffect + CrackleDsp::numEffects; ++k)
                if (proc.getConfig().knobs[(size_t) k].id == id)
                    moved.fetch_or (1u << (k - CrackleDsp::firstEffect));
        }
        else
            presetMoved.store (true);
        if (juce::MessageManager::existsAndIsCurrentThread())
            handleAsyncUpdate();
        else
            triggerAsyncUpdate();
    }

    void handleAsyncUpdate() override
    {
        if (presetMoved.exchange (false))
            proc.applyPreset (proc.getPresetParameter().getIndex());
        const auto bits = moved.exchange (0u);
        for (int i = 0; i < CrackleDsp::numEffects; ++i)
            if ((bits >> i) & 1u)
            {
                auto& a = proc.getAutoParameter (CrackleDsp::firstEffect + i);
                if (a.get())
                {
                    a.beginChangeGesture();
                    a.setValueNotifyingHost (0.0f);
                    a.endChangeGesture();
                }
            }
    }

    CrackleProcessor& proc;
    std::atomic<std::uint32_t> moved { 0 };
    std::atomic<bool> presetMoved { false };
};

gk::PresetManager CrackleProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { CRPresets::dust_only_json, CRPresets::dust_only_jsonSize }, // the default
        { CRPresets::vinyl_sunday_json, CRPresets::vinyl_sunday_jsonSize },
        { CRPresets::cassette_dream_json, CRPresets::cassette_dream_jsonSize },
        { CRPresets::walkman_bus_json, CRPresets::walkman_bus_jsonSize },
        { CRPresets::basement_tape_json, CRPresets::basement_tape_jsonSize },
        { CRPresets::dusty_drum_loop_json, CRPresets::dusty_drum_loop_jsonSize },
        { CRPresets::sunday_kitchen_json, CRPresets::sunday_kitchen_jsonSize },
        { CRPresets::am_radio_ghost_json, CRPresets::am_radio_ghost_jsonSize },
        { CRPresets::telephone_booth_json, CRPresets::telephone_booth_jsonSize },
        { CRPresets::broken_sampler_json, CRPresets::broken_sampler_jsonSize },
        { CRPresets::fold_fuzz_json, CRPresets::fold_fuzz_jsonSize },
        { CRPresets::crushed_dub_tape_json, CRPresets::crushed_dub_tape_jsonSize },
    };
    gk::PresetManager pm;
    for (const auto& e : entries)
    {
        const auto r = pm.add (juce::String::fromUTF8 (e.data, e.size));
        jassertquiet (r.wasOk());
    }
    return pm;
}

CrackleProcessor::CrackleProcessor() : CrackleProcessor (loadBuiltInPresets()) {}

CrackleProcessor::CrackleProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<CrackleDsp>())
{
    // each new instance its own dust (kept in the state)
    getCrackleDsp().setSeed (randomSeed());
    applyPreset (0);
    watcher = std::make_unique<Watcher> (*this);
}

std::uint32_t CrackleProcessor::randomSeed()
{
    return (std::uint32_t) juce::Random::getSystemRandom().nextInt64() | 1u;
}

void CrackleProcessor::newDust()
{
    getCrackleDsp().setSeed (randomSeed());
}

void CrackleProcessor::saveExtraState (juce::ValueTree& state)
{
    state.setProperty ("dustSeed", (juce::int64) getCrackleDsp().getSeed(), nullptr);
}

void CrackleProcessor::loadExtraState (const juce::ValueTree& state)
{
    // a session saved before the seed existed keeps the noise it had
    getCrackleDsp().setSeed (state.hasProperty ("dustSeed") ? (std::uint32_t) (juce::int64) state.getProperty ("dustSeed") : Chain::legacySeed);
}

void CrackleProcessor::choosePreset (int index)
{
    if (index < 0 || index >= getPresets().size())
        return;
    auto& param = getPresetParameter();
    if (index == param.getIndex())
    {
        // the same preset again: back to its settings (the parameter does not change)
        applyPreset (index, true);
        return;
    }
    param.beginChangeGesture();
    param.setValueNotifyingHost (param.convertTo0to1 ((float) index));
    param.endChangeGesture();
}

CrackleProcessor::~CrackleProcessor() = default;

const juce::StringArray& CrackleProcessor::ageNames()
{
    // (values only ever appended)
    static const juce::StringArray names { "Off", "8 bars", "16 bars", "32 bars", "64 bars",
                                           "Clean 8 bars", "Clean 16 bars", "Clean 32 bars", "Clean 64 bars" };
    return names;
}

float CrackleProcessor::ageRampAt (int age, double beats, double beatsPerBar) noexcept
{
    if (age <= 0 || age > 8)
        return 1.0f;
    static constexpr double bars[] { 8.0, 16.0, 32.0, 64.0 };
    const double length = bars[(age - 1) % 4] * juce::jmax (0.25, beatsPerBar);
    const auto x = (float) juce::jlimit (0.0, 1.0, beats / length);
    return age <= 4 ? x : 1.0f - x; // older: 0 -> the knob; cleaner: the knob -> 0
}

float CrackleProcessor::amountTargetFor (float knob, const gk::BlockTiming& timing, bool& jump) noexcept
{
    // AGE: from the song position (PPQ 0 = its start), so scrubbing or looping
    // gives the same GRAIN at the same place; stopped or no position: the knob
    const int age = getAgeParameter().getIndex();
    const bool active = age > 0 && timing.isPlaying && timing.hasPosition;
    const float ramp = active ? ageRampAt (age, timing.beatsAtStart, timing.beatsPerBar) : 1.0f;
    // the transport starts: straight to the position's GRAIN (a bounce from
    // the start begins clean, not with 20 ms of the knob's grain)
    jump = active && ! agePlaying;
    agePlaying = timing.isPlaying;
    aging.store (active, std::memory_order_relaxed);
    getCrackleDsp().setAgeRamp (ramp);
    return active ? knob * ramp : knob;
}

void CrackleProcessor::applyPreset (int index, bool again)
{
    if (loadingState || (index == appliedPreset && ! again) || index < 0 || index >= getPresets().size())
        return;
    appliedPreset = index;
    const juce::ScopedValueSetter<bool> busy (applying, true);
    const auto& json = getPresets()[index].json;
    auto set = [] (juce::RangedAudioParameter& p, float plain)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.convertTo0to1 (plain));
        p.endChangeGesture();
    };
    set (getAmountParameter(), (float) json.getProperty ("grain", 0.3));
    const int type = typeNames.indexOf (json.getProperty ("type", "tape").toString(), true);
    set (getTypeParameter(), (float) (type >= 0 ? type : (int) SatType::tape));
    const auto params = json.getProperty ("params", {});
    const auto& knobs = getConfig().knobs;
    for (int k = 0; k < (int) knobs.size(); ++k)
    {
        const auto& id = knobs[(size_t) k].id;
        if (id == "level")
            continue; // (the volume is the player's, not the preset's)
        const bool named = params.hasProperty (id);
        set (getKnobParameter (k), named ? (float) params.getProperty (id, 0.0) : knobs[(size_t) k].defaultValue);
        if (isEffectKnob (k))
            set (getAutoParameter (k), named ? 0.0f : 1.0f); // named: its own; the others follow GRAIN
    }
}

void CrackleProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // the saved GRAIN, knobs and AUTOs win over the preset's
    loadingState = true;
    OneKnobProcessor::setStateInformation (data, sizeInBytes);
    loadingState = false;
    appliedPreset = getPresetParameter().getIndex();
}

juce::AudioProcessorEditor* CrackleProcessor::createEditor()
{
    return new CrackleEditor (*this);
}
} // namespace crackle
