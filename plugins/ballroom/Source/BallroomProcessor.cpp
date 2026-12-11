#include "BallroomProcessor.h"
#include "BallroomGuide.h"
#include "BallroomEditor.h"
#include "SpaceMap.h"
#include <BallroomPresets.h>

namespace bl
{
namespace
{
    /** A log range: the middle of the knob at the geometric middle. */
    gk::KnobSpec logKnob (const char* id, const char* name, const char* caption, float def, float lo, float hi, const char* unit)
    {
        const float mid = std::sqrt (lo * hi);
        gk::KnobSpec k { id, name, caption, def, lo, hi, (float) (std::log (0.5) / std::log ((mid - lo) / (hi - lo))), unit };
        return k;
    }

    juce::String hz (float v) { return v >= 1000.0f ? juce::String (v / 1000.0f, v < 10000.0f ? 1 : 0) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; }
    juce::String seconds (float v) { return v < 10.0f ? juce::String (v, 2) + " s" : juce::String (v, 1) + " s"; }
    juce::String times (float v) { return juce::String::fromUTF8 ("\xc3\x97") + juce::String (v, 2); }

    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = BL_PRODUCT_NAME;
        cfg.version = BL_VERSION_STRING;
        cfg.updateSlug = "ballroom";
        cfg.guideFr = ballroomGuideFr(); // the "?" guide (BallroomGuide.h, generated)
        cfg.guideEn = ballroomGuideEn();
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.presets = std::move (presets);
        cfg.amountParamId = "space";
        cfg.amountParamName = "Space";
        cfg.defaultAmount = 0.55f;
        cfg.knobLowLabel = "DRY";
        cfg.knobHighLabel = "WET";
        cfg.allowMonoToStereo = true;
        cfg.alwaysWet = true;          // the reverb's own MIX (= SPACE) makes the dry / wet
        cfg.engineAlwaysRuns = true;   // the tail rings on
        cfg.presetSetsParameters = true;
        cfg.amountIsMeta = true;       // SPACE sets MIX (and MIX sets SPACE): auval
        cfg.editorBuildsControls = false;
        cfg.tailSeconds = 30.0;        // Afterparty: 28 s
        cfg.knobs = {
            { "mix", "Mix", "MIX", 0.30f },
            { "predelay", "Predelay", "PREDELAY", 10.0f, 0.0f, 500.0f, 0.35f, "ms" },
            logKnob ("decay", "Decay", "DECAY", 2.0f, 0.1f, 100.0f, "s"),
            logKnob ("highCut", "High cut", "HIGH CUT", 8000.0f, 500.0f, 20000.0f, "Hz"),
            { "depth", "Depth", "DEPTH", 0.60f },
            { "earlySize", "Early size", "SIZE", 40.0f, 2.0f, 200.0f, 0.5f, "ms" },
            { "earlyCross", "Early cross", "CROSS", 0.20f },
            logKnob ("earlyModRate", "Early mod rate", "MOD RATE", 0.4f, 0.05f, 5.0f, "Hz"),
            { "earlyModDepth", "Early mod depth", "MOD DEPTH", 0.15f },
            { "earlySend", "Early send", "SEND", 0.5f },
            { "diffusion", "Diffusion", "DIFFUSION", 0.8f },
            { "lateSize", "Late size", "SIZE", 0.60f },
            { "lateCross", "Late cross", "CROSS", 0.30f },
            logKnob ("lateModRate", "Late mod rate", "MOD RATE", 0.5f, 0.05f, 5.0f, "Hz"),
            { "lateModDepth", "Late mod depth", "MOD DEPTH", 0.25f },
            logKnob ("bassMult", "Bass mult", "BASS MULT", 1.2f, 0.25f, 4.0f, "x"),
            logKnob ("bassXover", "Bass crossover", "BASS XOVER", 500.0f, 100.0f, 2000.0f, "Hz"),
            logKnob ("highMult", "High mult", "HIGH MULT", 0.5f, 0.1f, 1.0f, "x"),
            logKnob ("highXover", "High crossover", "HIGH XOVER", 5000.0f, 1000.0f, 12000.0f, "Hz"),
            { "clear", "Clear", "CLEAR", 0.0f } };
        auto& k = cfg.knobs;
        for (int i : { BallroomDsp::highCutKnob, BallroomDsp::bassXoverKnob, BallroomDsp::highXoverKnob })
            k[(size_t) i].textFromValue = hz;
        k[BallroomDsp::decayKnob].textFromValue = seconds;
        for (int i : { BallroomDsp::bassMultKnob, BallroomDsp::highMultKnob })
            k[(size_t) i].textFromValue = times;
        for (int i : { BallroomDsp::earlyModRateKnob, BallroomDsp::lateModRateKnob })
            k[(size_t) i].textFromValue = [] (float v) { return juce::String (v, 2) + " Hz"; };
        k[BallroomDsp::earlySendKnob].textFromValue = [] (float v) { return juce::String (v, 2); };
        k[BallroomDsp::lateCrossKnob].textFromValue = [] (float v) { return juce::String (v, 2); };
        juce::StringArray modes;
        for (int m = 0; m < (int) ballroom::Mode::count; ++m)
            modes.add (ballroom::modeName ((ballroom::Mode) m));
        cfg.choices = { { "mode", "Mode", "MODE", modes, (int) ballroom::Mode::club, true },
                        { "freeze", "Freeze", "FREEZE", { "Off", "On" }, 0, true } };
        return cfg;
    }

} // namespace

gk::PresetManager BallroomProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { BLPresets::disco_ballroom_json, BLPresets::disco_ballroom_jsonSize }, // the default: the disco reverb
        { BLPresets::tight_club_json, BLPresets::tight_club_jsonSize },
        { BLPresets::drum_room_json, BLPresets::drum_room_jsonSize },
        { BLPresets::snare_chamber_json, BLPresets::snare_chamber_jsonSize },
        { BLPresets::gated_80s_json, BLPresets::gated_80s_jsonSize },
        { BLPresets::vocal_plate_json, BLPresets::vocal_plate_jsonSize },
        { BLPresets::mirror_ball_json, BLPresets::mirror_ball_jsonSize },
        { BLPresets::warm_hall_json, BLPresets::warm_hall_jsonSize },
        { BLPresets::cathedral_json, BLPresets::cathedral_jsonSize },
        { BLPresets::velvet_pad_json, BLPresets::velvet_pad_jsonSize },
        { BLPresets::afterparty_json, BLPresets::afterparty_jsonSize },
        { BLPresets::frozen_floor_json, BLPresets::frozen_floor_jsonSize },
        { BLPresets::clear_vocal_json, BLPresets::clear_vocal_jsonSize },
        { BLPresets::power_snare_json, BLPresets::power_snare_jsonSize },
        { BLPresets::disco_strings_json, BLPresets::disco_strings_jsonSize },
        { BLPresets::funk_room_json, BLPresets::funk_room_jsonSize },
        { BLPresets::glitter_plate_json, BLPresets::glitter_plate_jsonSize },
        { BLPresets::dub_chamber_json, BLPresets::dub_chamber_jsonSize },
        { BLPresets::slapback_club_json, BLPresets::slapback_club_jsonSize },
        { BLPresets::chrome_room_json, BLPresets::chrome_room_jsonSize },
        { BLPresets::breathing_sky_json, BLPresets::breathing_sky_jsonSize },
        { BLPresets::tiny_booth_json, BLPresets::tiny_booth_jsonSize },
    };
    gk::PresetManager pm;
    for (const auto& e : entries)
    {
        const auto r = pm.add (juce::String::fromUTF8 (e.data, e.size));
        jassertquiet (r.wasOk());
    }
    return pm;
}

BallroomProcessor::BallroomProcessor() : BallroomProcessor (loadBuiltInPresets()) {}

BallroomProcessor::BallroomProcessor (gk::PresetManager presets) : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<BallroomDsp>())
{
    updater.fn = [this] { handleUpdate(); };
    applyPreset (0);
    auto& vts = getValueTreeState();
    vts.addParameterListener ("space", this);
    vts.addParameterListener ("preset", this);
    for (const auto& k : getConfig().knobs)
        vts.addParameterListener (k.id, this);
    for (const auto& c : getConfig().choices)
        vts.addParameterListener (c.id, this);
}

BallroomProcessor::~BallroomProcessor()
{
    auto& vts = getValueTreeState();
    vts.removeParameterListener ("space", this);
    vts.removeParameterListener ("preset", this);
    for (const auto& k : getConfig().knobs)
        vts.removeParameterListener (k.id, this);
    for (const auto& c : getConfig().choices)
        vts.removeParameterListener (c.id, this);
    updater.cancelPendingUpdate();
}

juce::AudioProcessorEditor* BallroomProcessor::createEditor()
{
    return new BallroomEditor (*this);
}

void BallroomProcessor::set (juce::RangedAudioParameter& p, float plain)
{
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 (plain));
    p.endChangeGesture();
}

void BallroomProcessor::parameterChanged (const juce::String& id, float)
{
    if (applying || loadingState)
        return;
    if (id == "space" || id == "mix")
    {
        mixFollows = id == "space" ? 1 : 2; // SPACE and MIX are the same thing: the other follows
        // the engine reads the one that moved (SPACE: its own per-sample ramp,
        // exact in a bounce even before MIX catches up on the message thread)
        getDsp().getOptions().mixFromSpace = id == "space";
        macroPending = true;
    }
    else if (id == "preset")
        presetPending = true;
    else if (id != "freeze")
        custom = true; // a ROOM setting moved: out of the macro (FREEZE is the player's, not the room)
    if (macroPending || presetPending)
    {
        if (juce::MessageManager::existsAndIsCurrentThread())
            handleUpdate();
        else
            updater.triggerAsyncUpdate();
    }
}

void BallroomProcessor::handleUpdate()
{
    if (presetPending.exchange (false))
    {
        macroPending = false;
        applyPreset (getPresetParameter().getIndex());
    }
    if (macroPending.exchange (false))
        applyMacro();
}

void BallroomProcessor::applyMacro()
{
    const Raise guard (applying);
    auto& space = getAmountParameter();
    auto& mix = getKnobParameter (BallroomDsp::mixKnob);
    if (mixFollows.exchange (1) == 2) // MIX moved (ROOM, automation): SPACE follows
        set (space, mix.convertFrom0to1 (mix.getValue()));
    else
        set (mix, (float) ballroom::space::mix (space.convertFrom0to1 (space.getValue())));
}

void BallroomProcessor::applyPreset (int index)
{
    applyPresetKeeping (index, -1.0f);
}

void BallroomProcessor::applyPresetKeeping (int index, float keepSpace)
{
    if (loadingState || index < 0 || index >= getPresets().size())
        return;
    const Raise guard (applying);
    appliedPreset = index;
    if (getPresetParameter().getIndex() != index) // (called directly: the parameter follows)
        set (getPresetParameter(), (float) index);
    const auto& json = getPresets()[index].json;
    // the final values first (every setting at its default, then the
    // preset's), each parameter then set once: one change per parameter for
    // the host (its undo, its automation), never a pass through the defaults
    const auto& knobs = getConfig().knobs;
    std::vector<float> values;
    for (const auto& k : knobs)
        values.push_back (k.defaultValue);
    if (const auto* o = json.getProperty ("room", {}).getDynamicObject())
        for (const auto& prop : o->getProperties())
            for (size_t k = 0; k < knobs.size(); ++k)
                if (knobs[k].id == prop.name.toString())
                    values[k] = (float) prop.value;
    const float space = keepSpace >= 0.0f ? keepSpace : (float) json.getProperty ("space", 0.35);
    values[(size_t) BallroomDsp::mixKnob] = (float) ballroom::space::mix (space); // MIX = SPACE
    auto setIfNew = [this] (juce::RangedAudioParameter& p, float plain)
    {
        if (std::abs (p.convertTo0to1 (plain) - p.getValue()) > 1.0e-6f)
            set (p, plain);
    };
    const auto& modes = getConfig().choices[BallroomDsp::modeChoice].options;
    setIfNew (getChoice (BallroomDsp::modeChoice), (float) juce::jmax (0, modes.indexOf (json.getProperty ("mode", "Club").toString())));
    if (json.hasProperty ("freeze")) // (FREEZE is the player's: a preset without it keeps it as it is)
        setIfNew (getChoice (BallroomDsp::freezeChoice), (bool) json.getProperty ("freeze", false) ? 1.0f : 0.0f);
    for (size_t k = 0; k < knobs.size(); ++k)
        setIfNew (getKnobParameter ((int) k), values[k]);
    setIfNew (getAmountParameter(), space);
    mixFollows = 1;
    getDsp().getOptions().mixFromSpace = true;
    custom = false;
}

void BallroomProcessor::restoreRoom()
{
    auto& space = getAmountParameter();
    applyPresetKeeping (juce::jmax (0, appliedPreset), space.convertFrom0to1 (space.getValue()));
}

void BallroomProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // the saved settings as they were (no macro, no preset applied over them)
    {
        const Raise guard (loadingState);
        OneKnobProcessor::setStateInformation (data, sizeInBytes);
    }
    macroPending = false;
    presetPending = false;
    appliedPreset = getPresetParameter().getIndex();
    getDsp().getOptions().mixFromSpace = false; // (the saved MIX, as before; SPACE takes over when it moves)
}

void BallroomProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    OneKnobProcessor::prepareToPlay (sampleRate, samplesPerBlock);
    tailGain.prepare (sampleRate, getConfig().bypassRampSeconds);
    tailGain.snap (0.0f);
}

void BallroomProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    process (buffer, midi, false);
}

void BallroomProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    process (buffer, midi, true);
}

void BallroomProcessor::process (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi, bool hostBypassed)
{
    // TAIL ON BYPASS: bypassed, the frame gives the dry; the reverb's input is
    // cut and what it still holds is added over the dry (faded in and out
    // with the frame's bypass ramp)
    const bool bypassed = hostBypassed || getBypassParameterObject().get();
    const bool ringOn = tailAfterBypass.load() && bypassed;
    auto& dsp = getDsp();
    dsp.getOptions().inputCut = ringOn;
    dsp.beginHostBlock();
    if (hostBypassed)
        OneKnobProcessor::processBlockBypassed (buffer, midi);
    else
        OneKnobProcessor::processBlock (buffer, midi);
    tailGain.setTarget (ringOn ? 1.0f : 0.0f);
    if (! tailGain.isSmoothing() && tailGain.getCurrent() <= 0.0f)
        return;
    const int numSamples = buffer.getNumSamples(), withTail = juce::jmin (numSamples, dsp.getTailSamples());
    const int nch = juce::jmin (2, buffer.getNumChannels());
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = gk::dspmath::smoothstep (0.0f, 1.0f, tailGain.next());
        if (i < withTail)
            for (int ch = 0; ch < nch; ++ch)
                buffer.getWritePointer (ch)[i] += g * dsp.getTail (ch)[i];
    }
}

void BallroomProcessor::saveExtraState (juce::ValueTree& state)
{
    state.setProperty ("custom", custom.load(), nullptr);
    state.setProperty ("predelaySync", getPredelaySync(), nullptr);
    state.setProperty ("tailAfterBypass", tailAfterBypass.load(), nullptr);
}

void BallroomProcessor::loadExtraState (const juce::ValueTree& state)
{
    custom = (bool) state.getProperty ("custom", false);
    setPredelaySync ((int) state.getProperty ("predelaySync", 0));
    tailAfterBypass = (bool) state.getProperty ("tailAfterBypass", false);
}
} // namespace bl
