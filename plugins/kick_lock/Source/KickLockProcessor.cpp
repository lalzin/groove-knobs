#include "KickLockProcessor.h"
#include "KickLockGuide.h"
#include "KickLockEditor.h"
#include <KickLockPresets.h>

namespace kl
{
namespace
{
    gk::OneKnobConfig makeConfig()
    {
        gk::OneKnobConfig cfg;
        cfg.productName = KL_PRODUCT_NAME;
        cfg.version = KL_VERSION_STRING;
        cfg.updateSlug = "kick-lock"; // key in lalzin.com/plugins/versions.json
        cfg.guideFr = kickLockGuideFr(); // the "?" guide (KickLockGuide.h, generated)
        cfg.guideEn = kickLockGuideEn();
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        gk::PresetManager pm;
        const auto added = pm.add (juce::String::fromUTF8 (KLPresets::default_json, KLPresets::default_jsonSize));
        jassertquiet (added.wasOk());
        cfg.presets = std::move (pm);
        cfg.hasPresetParameter = false;
        cfg.sidechain = true;              // the kick, routed from another track
        cfg.amountParamId = "mix";
        cfg.amountParamName = "Mix";
        cfg.defaultAmount = 1.0f; // (Alan: a sidechain at 100 % wet by default)
        cfg.knobLowLabel = "DRY";
        cfg.knobHighLabel = "WET";
        // the engine does the dry / wet itself (MIX is that knob); the generic
        // crossfade only keeps 0 % bit-exact (the dry path)
        cfg.transparencyZone = 0.001f;
        // PHASE: the phase analysis (off: the ducking alone - a pad, a synth;
        // no CPU spent on it); LOCK: the sub turned in phase with the kick
        // PRECISE (the default, Alan: "le resultat est vraiment satisfaisant"): no note
        // detection, the collision itself seen ahead, the rest predicted (~50 ms of latency); LIVE: 32 ms, to play
        cfg.switches = { { "lock", "Lock", "LOCK", false }, { "phase", "Phase analysis", "PHASE", true }, { "precise", "Precise", "PRECISE", true },
                         // FOLLOW (Alan): the ducking's release is the kick's own length, measured on each kick heard
                         { "follow", "Follow kick length", "FOLLOW", false } };
        cfg.knobs = { { "targetPhase", "Target phase", "TARGET", 0.0f, 0.0f, 360.0f, 1.0f, juce::String::fromUTF8 ("\xc2\xb0") },
                      { "offsetMs", "Offset", "OFFSET", 0.0f, -20.0f, 20.0f, 1.0f, "ms" },
                      { "subCutoff", "Sub cutoff", "SUB CUT", 120.0f, 80.0f, 150.0f, 1.0f, "Hz" },
                      { "depth", "Depth", "DEPTH", 1.0f },
                      { "waveStart", "Wave start", "WAVE START", 0.0f, 0.0f, 360.0f, 1.0f, juce::String::fromUTF8 ("\xc2\xb0") },
                      { "kickThreshold", "Kick threshold", "THRESHOLD", -18.0f, -40.0f, 0.0f, 1.0f, "dBFS" } };
        cfg.choices = { { "shape", "Shape", "SHAPE", { "Exponential", "Linear", "S-curve", "Bounce", "Custom" }, 2 }, // S-curve by default (Alan)
                        { "release", "Release", "RELEASE", { "1/16", "1/8 dotted", "1/8", "1/4", "1/2" }, 2 },
                        // Hold: the correction held from kick to kick; Transition: only
                        // around each kick, then back to the original bass
                        { "lockMode", "Lock mode", "MODE", { "Hold", "Transition" }, 0 },
                        // what triggers the ducking and the lock: Auto = Kick Lock Send's kicks
                        // (the link), else the host's beats; the host's sidechain last, only when chosen
                        { "trigger", "Trigger", "TRIGGER", { "Auto", "Link", "Beat", "Sidechain" }, 0 },
                        // the Kick Lock Send it listens to (the same LINK number on the kick's track)
                        { "linkChannel", "Link channel", "LINK", { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" }, 1 },
                        // the bass's low end made mono under this (linear phase, like the sub)
                        { "monoBelow", "Mono below", "MONO BELOW", { "Off", "60 Hz", "80 Hz", "100 Hz", "120 Hz", "150 Hz", "200 Hz" }, 0 },
                        // PRECISE's latency (Alan: "un parametrage de precision, pour avoir le choix"):
                        // how much of the collision it sees ahead, the rest predicted; 340 ms sees all of it
                        { "precision", "Precision", "PRECISION", { "35 ms", "50 ms", "65 ms", "340 ms" }, KickLockDsp::defaultPrecision },
                        // DUCK BELOW (Alan): only the bass's low end ducked, its mids and highs left (Full: the whole track)
                        { "duckBelow", "Duck below", "DUCK BELOW", { "Full", "60 Hz", "80 Hz", "100 Hz", "120 Hz", "150 Hz", "200 Hz" }, 0 } };
        cfg.editorBuildsControls = false; // KickLockEditor: its own 760 x 480 layout
        cfg.editorWidth = 760;
        cfg.editorHeight = 480;
        cfg.wetValidAtOnce = true;      // no warm-up after a host's reset (the first beat at play)
        cfg.engineAlwaysRuns = true; // the kick detector and the phase tracker never stop
        cfg.tailSeconds = 0.1;
        return cfg;
    }
} // namespace

KickLockProcessor::KickLockProcessor() : OneKnobProcessor (makeConfig(), std::make_unique<KickLockDsp>())
{
    customCurve = KickLockDsp::presetCurve (KickLockDsp::sCurve);
    getDsp().setCustomCurve (customCurve);
}

std::vector<KickLockDsp::CurveNode> KickLockProcessor::curveFor (int shape) const
{
    return shape == KickLockDsp::custom ? customCurve : KickLockDsp::presetCurve (shape);
}

void KickLockProcessor::setCustomCurve (std::vector<KickLockDsp::CurveNode> nodes)
{
    // sane: 2..32 points, x from 0 to 1 in order, gains 0..1, tensions +/-12;
    // a point with a NaN or an infinity (a corrupt session or file) is dropped
    // (jlimit lets a NaN through, and std::sort with it is undefined)
    nodes.erase (std::remove_if (nodes.begin(), nodes.end(),
                                 [] (const auto& n) { return ! std::isfinite (n.x) || ! std::isfinite (n.y) || ! std::isfinite (n.tension); }),
                 nodes.end());
    if (nodes.size() < 2)
        nodes = KickLockDsp::presetCurve (KickLockDsp::sCurve);
    if (nodes.size() > (size_t) KickLockDsp::maxCurveNodes)
        nodes.resize ((size_t) KickLockDsp::maxCurveNodes);
    std::sort (nodes.begin(), nodes.end(), [] (const auto& a, const auto& b) { return a.x < b.x; });
    for (auto& n : nodes)
    {
        n.x = juce::jlimit (0.0f, 1.0f, n.x);
        n.y = juce::jlimit (0.0f, 1.0f, n.y);
        n.tension = juce::jlimit (-12.0f, 12.0f, n.tension);
    }
    nodes.front().x = 0.0f;
    nodes.back().x = 1.0f;
    customCurve = std::move (nodes);
    getDsp().setCustomCurve (customCurve);
    ++curveVersion;
}

void KickLockProcessor::saveExtraState (juce::ValueTree& state)
{
    juce::StringArray pts;
    for (const auto& n : customCurve)
        pts.add (juce::String (n.x, 4) + "," + juce::String (n.y, 4) + "," + juce::String (n.tension, 3));
    state.setProperty ("curve", pts.joinIntoString (";"), nullptr);
}

void KickLockProcessor::loadExtraState (const juce::ValueTree& state)
{
    std::vector<KickLockDsp::CurveNode> nodes;
    for (const auto& p : juce::StringArray::fromTokens (state.getProperty ("curve").toString(), ";", {}))
    {
        const auto v = juce::StringArray::fromTokens (p, ",", {});
        if (v.size() == 3)
            nodes.push_back ({ v[0].getFloatValue(), v[1].getFloatValue(), v[2].getFloatValue() });
    }
    setCustomCurve (nodes.size() >= 2 ? nodes : KickLockDsp::presetCurve (KickLockDsp::sCurve));
    resetSnapshot.reset(); // (another session: nothing to undo)
}

juce::AudioProcessorEditor* KickLockProcessor::createEditor()
{
    return new KickLockEditor (*this);
}

bool KickLockProcessor::isRouting (const juce::RangedAudioParameter& p) noexcept
{
    return &p == &getTriggerParameter() || &p == &getLinkChannelParameter();
}

void KickLockProcessor::resetAllToDefaults()
{
    // what Reset will change, for "Undo reset"
    ResetSnapshot snap;
    snap.curve = customCurve;
    // the routing (TRIGGER, LINK) is how the session is wired, not a sound
    // setting: Reset leaves it (it cut Kick Lock from its Send)
    for (auto* p : getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p); r != nullptr && r != &getBypassParameterObject() && ! isRouting (*r))
        {
            snap.values.push_back ({ r, r->getValue() });
            r->beginChangeGesture();
            r->setValueNotifyingHost (r->getDefaultValue());
            r->endChangeGesture();
        }
    setCustomCurve (KickLockDsp::presetCurve (KickLockDsp::sCurve));
    resetSnapshot = std::move (snap);
}

void KickLockProcessor::undoReset()
{
    if (! resetSnapshot.has_value())
        return;
    auto snap = std::move (*resetSnapshot);
    resetSnapshot.reset();
    setCustomCurve (snap.curve);
    for (const auto& [param, value] : snap.values)
    {
        param->beginChangeGesture();
        param->setValueNotifyingHost (value);
        param->endChangeGesture();
    }
}

//==============================================================================
juce::String KickLockProcessor::curveToJson (const std::vector<KickLockDsp::CurveNode>& nodes)
{
    juce::Array<juce::var> points;
    for (const auto& n : nodes)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("x", n.x);
        o->setProperty ("gain", n.y);
        o->setProperty ("tension", n.tension);
        points.add (juce::var (o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("kickLockCurve", 1);
    root->setProperty ("points", points);
    return juce::JSON::toString (juce::var (root));
}

bool KickLockProcessor::curveFromJson (const juce::String& json, std::vector<KickLockDsp::CurveNode>& nodes)
{
    const auto v = juce::JSON::parse (json);
    const auto* points = v.getProperty ("points", {}).getArray();
    if (! v.hasProperty ("kickLockCurve") || points == nullptr)
        return false;
    std::vector<KickLockDsp::CurveNode> read;
    for (const auto& p : *points)
    {
        if (! p.hasProperty ("x") || ! p.hasProperty ("gain"))
            return false;
        read.push_back ({ (float) (double) p["x"], (float) (double) p["gain"], (float) (double) p.getProperty ("tension", 0.0) });
        if (! std::isfinite (read.back().x) || ! std::isfinite (read.back().y) || ! std::isfinite (read.back().tension))
            return false;
    }
    if (read.size() < 2)
        return false;
    nodes = std::move (read);
    return true;
}

bool KickLockProcessor::loadCurve (const juce::String& json)
{
    std::vector<KickLockDsp::CurveNode> nodes;
    if (! curveFromJson (json, nodes))
        return false;
    setCustomCurve (std::move (nodes));
    auto& shapeParam = getShapeParameter();
    shapeParam.beginChangeGesture();
    shapeParam.setValueNotifyingHost (shapeParam.convertTo0to1 ((float) KickLockDsp::custom));
    shapeParam.endChangeGesture();
    return true;
}

juce::File KickLockProcessor::curvesFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Kick Lock").getChildFile ("Curves");
}
} // namespace kl
