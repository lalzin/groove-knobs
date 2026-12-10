#include "HeadSpinProcessor.h"
#include "HeadSpinGuide.h"
#include "HeadSpinEditor.h"
#include <HeadSpinPresets.h>

namespace hs
{
namespace
{
    juce::StringArray divisionNames()
    {
        juce::StringArray names;
        for (int i = 0; i < headspin::division::count; ++i)
            names.add (headspin::division::name (i));
        return names;
    }

    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = HS_PRODUCT_NAME;
        cfg.version = HS_VERSION_STRING;
        cfg.updateSlug = "head-spin";
        cfg.guideFr = headSpinGuideFr(); // the "?" guide (HeadSpinGuide.h, generated)
        cfg.guideEn = headSpinGuideEn();
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.presets = std::move (presets);
        cfg.amountParamId = "mix";
        cfg.amountParamName = "Mix";
        cfg.defaultAmount = 1.0f;
        cfg.knobLowLabel = "DRY";
        cfg.knobHighLabel = "SPIN";
        cfg.allowMonoToStereo = true;
        cfg.wantsMidi = true;          // RETRIGGER MIDI
        cfg.engineAlwaysRuns = true;   // the motion keeps time at MIX 0 too (and the room's tail)
        cfg.transparencyZone = 0.01f;  // (MIX 0 is the input exactly in the engine already)
        cfg.presetSetsParameters = true;
        cfg.editorBuildsControls = false;
        cfg.editorWidth = 760; // the canvas of Kick Lock, whose layout HEAD SPIN takes (Alan)
        cfg.editorHeight = 480;
        cfg.tailSeconds = 0.5;         // the small room
        const auto shapeText = [] (float v)
        {
            const char* names[] { "Circle", "Oval", "Triangle", "Square", "Eight", "Star", "Custom" };
            const int a = juce::jlimit (0, 6, (int) std::floor (v + 1.0e-4f));
            const float f = v - (float) a;
            if (f < 0.01f || a == 6)
                return juce::String (names[a]);
            return juce::String (names[a]) + " > " + names[a + 1] + " " + juce::String (juce::roundToInt (f * 100.0f)) + " %";
        };
        cfg.knobs = { { "shape", "Shape", "SHAPE", 0.0f, 0.0f, 6.0f, 1.0f, "" }, // 6: the custom shape (drawn)
                      { "width", "Width", "WIDTH", 1.0f, 0.2f, 1.0f, 1.0f, "%" },
                      { "depth", "Depth", "DEPTH", 1.0f, 0.2f, 1.0f, 1.0f, "%" },
                      { "rotation", "Rotation", "ROTATION", 0.0f, -180.0f, 180.0f, 1.0f, "\xc2\xb0" },
                      { "rateHz", "Rate", "RATE", 0.5f, 0.01f, 20.0f, 0.2306f, "Hz" }, // 1 Hz at the middle
                      { "phase", "Start", "START", 0.0f, 0.0f, 360.0f, 1.0f, "\xc2\xb0" },
                      { "distance", "Distance", "DISTANCE", 0.5f },
                      { "groove", "Groove", "GROOVE", 0.0f },
                      { "level", "Level", "LEVEL", 0.0f, -12.0f, 6.0f, 1.0f, "dB" },
                      // 3D: how far the front / back and distance cues are pushed (Alan: "I can't hear front or back")
                      { "focus", "3D", "3D", 0.7f },
                      // FOLLOW: the louder the input, the faster it spins (0: the rate alone); added in 0.1.12
                      { "follow", "Follow", "FOLLOW", 0.0f } };
        cfg.knobs[HeadSpinDsp::followKnob].late = true; // (after the choices: the earlier parameters keep their places)
        cfg.knobs[HeadSpinDsp::shapeKnob].textFromValue = shapeText;
        cfg.knobs[HeadSpinDsp::rateHzKnob].textFromValue = [] (float v) { return juce::String (v, v < 1.0f ? 2 : 1) + " Hz"; };
        cfg.knobs[HeadSpinDsp::levelKnob].textFromValue = [] (float v) { return juce::String (v, 1) + " dB"; };
        cfg.choices = { { "direction", "Direction", "DIRECTION", { "Left to right", "Right to left" }, 0, true },
                        { "rateMode", "Mode", "MODE", { "Hz", "Sync" }, 1, true },
                        { "rateSync", "Division", "DIVISION", divisionNames(), headspin::division::oneBar, true },
                        { "render", "Render", "RENDER", { "Speakers", "Headphones" }, 0, true },
                        { "retrigger", "Retrigger", "RETRIGGER", { "Off", "MIDI", "Transient" }, 0, true } };
        return cfg;
    }
} // namespace

/** Applies a preset's motion when the preset changes (the preset parameter
    may move on the audio thread: deferred to the message thread). */
class HeadSpinProcessor::PresetWatcher final : private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    explicit PresetWatcher (HeadSpinProcessor& p) : proc (p) { proc.getValueTreeState().addParameterListener ("preset", this); }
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
    HeadSpinProcessor& proc;
};

gk::PresetManager HeadSpinProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { HSPresets::merry_go_round_json, HSPresets::merry_go_round_jsonSize }, // the default
        { HSPresets::ping_pong_club_json, HSPresets::ping_pong_club_jsonSize },
        { HSPresets::triangle_trance_json, HSPresets::triangle_trance_jsonSize },
        { HSPresets::behind_you_json, HSPresets::behind_you_jsonSize },
        { HSPresets::headspin_json, HSPresets::headspin_jsonSize },
        { HSPresets::figure_eight_json, HSPresets::figure_eight_jsonSize },
        { HSPresets::reverse_ride_json, HSPresets::reverse_ride_jsonSize },
    };
    gk::PresetManager pm;
    for (const auto& e : entries)
    {
        const auto r = pm.add (juce::String::fromUTF8 (e.data, e.size));
        jassertquiet (r.wasOk());
    }
    return pm;
}

HeadSpinProcessor::HeadSpinProcessor() : HeadSpinProcessor (loadBuiltInPresets()) {}

HeadSpinProcessor::HeadSpinProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<HeadSpinDsp>())
{
    applyPreset (0);
    watcher = std::make_unique<PresetWatcher> (*this);
    startTimerHz (30);
}

HeadSpinProcessor::~HeadSpinProcessor()
{
    stopTimer();
}

juce::AudioProcessorEditor* HeadSpinProcessor::createEditor()
{
    return new HeadSpinEditor (*this);
}

void HeadSpinProcessor::applyPreset (int index, bool force)
{
    if (loadingState || (index == appliedPreset && ! force) || index < 0 || index >= getPresets().size())
        return;
    appliedPreset = index;
    const auto params = getPresets()[index].json.getProperty ("params", {});
    auto set = [] (juce::RangedAudioParameter& p, float plain)
    {
        if (std::abs (p.convertTo0to1 (plain) - p.getValue()) <= 1.0e-6f)
            return; // (unchanged: no change for the host)
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.convertTo0to1 (plain));
        p.endChangeGesture();
    };
    // the motion; LEVEL stays the user's (its volume, not the preset's)
    const auto& knobs = getConfig().knobs;
    for (int k = 0; k < (int) knobs.size(); ++k)
        if (k != HeadSpinDsp::levelKnob)
            set (getKnobParameter (k), (float) params.getProperty (knobs[(size_t) k].id, knobs[(size_t) k].defaultValue));
    // direction and speed by name; RENDER and RETRIGGER stay the user's
    const auto& choices = getConfig().choices;
    for (int c : { (int) HeadSpinDsp::directionChoice, (int) HeadSpinDsp::rateModeChoice, (int) HeadSpinDsp::rateSyncChoice })
    {
        const auto& spec = choices[(size_t) c];
        const int i = spec.options.indexOf (params.getProperty (spec.id, {}).toString());
        set (getChoiceParameter (c), (float) (i >= 0 ? i : spec.defaultIndex));
    }
    updateShapeNow();
}

bool HeadSpinProcessor::isCustom()
{
    const int index = appliedPreset >= 0 ? appliedPreset.load() : getPresetParameter().getIndex();
    if (index < 0 || index >= getPresets().size())
        return false;
    const auto params = getPresets()[index].json.getProperty ("params", {});
    const auto& knobs = getConfig().knobs;
    for (int k = 0; k < (int) knobs.size(); ++k)
    {
        if (k == HeadSpinDsp::levelKnob)
            continue;
        auto& p = getKnobParameter (k);
        if (std::abs (p.convertTo0to1 ((float) params.getProperty (knobs[(size_t) k].id, knobs[(size_t) k].defaultValue)) - p.getValue()) > 1.0e-3f)
            return true;
    }
    const auto& choices = getConfig().choices;
    for (int c : { (int) HeadSpinDsp::directionChoice, (int) HeadSpinDsp::rateModeChoice, (int) HeadSpinDsp::rateSyncChoice })
    {
        const auto& spec = choices[(size_t) c];
        const int i = spec.options.indexOf (params.getProperty (spec.id, {}).toString());
        if (getChoiceParameter (c).getIndex() != (i >= 0 ? i : spec.defaultIndex))
            return true;
    }
    return false;
}

void HeadSpinProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // an offline bounce: the path for SHAPE built here, before the block (the
    // message thread's timer may run late, or not at all, while rendering)
    if (isNonRealtime())
        updateShapeNow();
    OneKnobProcessor::processBlock (buffer, midi);
}

juce::File HeadSpinProcessor::shapesFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Head Spin").getChildFile ("Shapes");
}

bool HeadSpinProcessor::writeShapeFile (const juce::File& file, const std::vector<headspin::Point>& points)
{
    if (points.size() < 8)
        return false;
    juce::Array<juce::var> pts;
    for (const auto& q : points)
        pts.add (juce::Array<juce::var> { juce::var (std::round (q.x * 1000.0) / 1000.0), juce::var (std::round (q.y * 1000.0) / 1000.0) });
    auto* o = new juce::DynamicObject();
    o->setProperty ("type", "Head Spin shape");
    o->setProperty ("name", file.getFileNameWithoutExtension());
    o->setProperty ("points", pts);
    file.getParentDirectory().createDirectory();
    return file.replaceWithText (juce::JSON::toString (juce::var (o)));
}

std::vector<headspin::Point> HeadSpinProcessor::readShapeFile (const juce::File& file)
{
    std::vector<headspin::Point> pts;
    const auto json = juce::JSON::parse (file);
    if (const auto* arr = json.getProperty ("points", {}).getArray())
        for (const auto& v : *arr)
            if (const auto* xy = v.getArray(); xy != nullptr && xy->size() == 2)
            {
                const double x = (double) (*xy)[0], y = (double) (*xy)[1];
                if (std::isfinite (x) && std::isfinite (y))
                    pts.push_back ({ x, y });
            }
    if (pts.size() < 8)
        return {};
    return pts;
}

bool HeadSpinProcessor::loadCustomShapeFile (const juce::File& file)
{
    const auto pts = readShapeFile (file);
    if (pts.empty())
        return false;
    setCustomShape (pts); // (normalised again: a file edited by hand stays a clean path)
    auto& shape = getKnob (HeadSpinDsp::shapeKnob);
    shape.beginChangeGesture();
    shape.setValueNotifyingHost (shape.convertTo0to1 ((float) headspin::shapes::custom));
    shape.endChangeGesture();
    updateShapeNow();
    return true;
}

void HeadSpinProcessor::setCustomShape (const std::vector<headspin::Point>& drawing)
{
    useCustomShape (headspin::ShapeBank::normaliseDrawing (drawing));
}

void HeadSpinProcessor::useCustomShape (std::vector<headspin::Point> normalised)
{
    // (a session may be restored off the message thread: the copy under its
    // lock, the path built under the engine's build lock)
    {
        const juce::ScopedLock sl (customLock);
        customShape = normalised;
    }
    getDsp().setCustomShape (normalised, getKnob (HeadSpinDsp::shapeKnob).convertFrom0to1 (getKnob (HeadSpinDsp::shapeKnob).getValue()));
    ++customVersion;
}

void HeadSpinProcessor::saveExtraState (juce::ValueTree& state)
{
    // the custom shape: "x,y;x,y;..." (units, 3 decimals)
    juce::String s;
    for (const auto& p : getCustomShape())
        s << juce::String (p.x, 3) << "," << juce::String (p.y, 3) << ";";
    state.setProperty ("customShape", s, nullptr);
    state.setProperty ("monoSafe", getMonoSafe(), nullptr);
}

void HeadSpinProcessor::loadExtraState (const juce::ValueTree& state)
{
    std::vector<headspin::Point> pts;
    for (const auto& pair : juce::StringArray::fromTokens (state.getProperty ("customShape").toString(), ";", ""))
        if (const auto xy = juce::StringArray::fromTokens (pair, ",", ""); xy.size() == 2)
            pts.push_back ({ xy[0].getDoubleValue(), xy[1].getDoubleValue() });
    useCustomShape (pts.size() >= 8 ? std::move (pts) : std::vector<headspin::Point>()); // (saved normalised: used as is)
    setMonoSafe ((bool) state.getProperty ("monoSafe", false));
}

void HeadSpinProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // the saved settings win over the preset's: the restored preset is marked applied
    loadingState = true;
    OneKnobProcessor::setStateInformation (data, sizeInBytes);
    loadingState = false;
    // (an older session: no FOLLOW saved, it stays 0, the motion as it was)
    appliedPreset = getPresetParameter().getIndex();
    updateShapeNow();
}
} // namespace hs
