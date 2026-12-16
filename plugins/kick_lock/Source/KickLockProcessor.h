#pragma once

#include "KickLockDsp.h"
#include <optional>

namespace kl
{
/** Kick Lock: the generic one-knob frame (MIX = dry / wet of the sidechain
    processing, no presets) with a sidechain input bus, and the engine. */
class KickLockProcessor final : public gk::OneKnobProcessor
{
public:
    KickLockProcessor();

    juce::AudioProcessorEditor* createEditor() override;

    KickLockDsp& getDsp() noexcept { return static_cast<KickLockDsp&> (getEngine()); }
    juce::RangedAudioParameter& getMixParameter() noexcept { return getAmountParameter(); }
    juce::AudioParameterBool& getLockParameter() noexcept { return getSwitchParameter (KickLockDsp::lockSwitch); }
    juce::AudioParameterBool& getPhaseParameter() noexcept { return getSwitchParameter (KickLockDsp::phaseSwitch); }
    juce::AudioParameterBool& getPreciseParameter() noexcept { return getSwitchParameter (KickLockDsp::preciseSwitch); }
    juce::AudioParameterBool& getFollowParameter() noexcept { return getSwitchParameter (KickLockDsp::followSwitch); }
    juce::RangedAudioParameter& getTargetPhaseParameter() noexcept { return getKnobParameter (KickLockDsp::targetKnob); }
    juce::RangedAudioParameter& getOffsetParameter() noexcept { return getKnobParameter (KickLockDsp::offsetKnob); }
    juce::RangedAudioParameter& getSubCutoffParameter() noexcept { return getKnobParameter (KickLockDsp::subCutKnob); }
    juce::RangedAudioParameter& getDepthParameter() noexcept { return getKnobParameter (KickLockDsp::depthKnob); }
    juce::RangedAudioParameter& getWaveStartParameter() noexcept { return getKnobParameter (KickLockDsp::waveStartKnob); }
    juce::RangedAudioParameter& getThresholdParameter() noexcept { return getKnobParameter (KickLockDsp::thresholdKnob); }
    juce::AudioParameterChoice& getShapeParameter() noexcept { return getChoiceParameter (KickLockDsp::shapeChoice); }
    juce::AudioParameterChoice& getReleaseParameter() noexcept { return getChoiceParameter (KickLockDsp::releaseChoice); }
    juce::AudioParameterChoice& getLockModeParameter() noexcept { return getChoiceParameter (KickLockDsp::modeChoice); }
    juce::AudioParameterChoice& getTriggerParameter() noexcept { return getChoiceParameter (KickLockDsp::triggerChoice); }
    juce::AudioParameterChoice& getLinkChannelParameter() noexcept { return getChoiceParameter (KickLockDsp::linkChoice); }
    juce::AudioParameterChoice& getMonoBelowParameter() noexcept { return getChoiceParameter (KickLockDsp::monoChoice); }
    juce::AudioParameterChoice& getPrecisionParameter() noexcept { return getChoiceParameter (KickLockDsp::precisionChoice); }
    juce::AudioParameterChoice& getDuckBelowParameter() noexcept { return getChoiceParameter (KickLockDsp::duckChoice); }

    /** Every parameter back to its default, and the custom curve (the Reset
        button) — but the routing (TRIGGER, LINK): how the session is wired. */
    void resetAllToDefaults();
    /** TRIGGER and LINK: left alone by Reset. */
    bool isRouting (const juce::RangedAudioParameter& p) noexcept;
    /** "Undo reset": everything Reset changed back as it was (once). */
    bool canUndoReset() const noexcept { return resetSnapshot.has_value(); }
    void undoReset();
    /** The undo is offered for a moment only (the editor forgets it). */
    void forgetReset() noexcept { resetSnapshot.reset(); }

    /** A ducking curve as a file (Save curve... / Load curve...): JSON
        { "kickLockCurve": 1, "points": [ { "x", "gain", "tension" } ] }. */
    static juce::String curveToJson (const std::vector<KickLockDsp::CurveNode>& nodes);
    /** False (nodes untouched) when it is not a curve, or a broken one. */
    static bool curveFromJson (const juce::String& json, std::vector<KickLockDsp::CurveNode>& nodes);
    /** A curve file's content as the custom curve, SHAPE on Custom; false if not a curve. */
    bool loadCurve (const juce::String& json);
    /** ~/Music/Kick Lock/Curves (where the chooser opens). */
    static juce::File curvesFolder();

    /** The ducking curve of a SHAPE (a preset's, or the custom one). */
    std::vector<KickLockDsp::CurveNode> curveFor (int shape) const;
    const std::vector<KickLockDsp::CurveNode>& getCustomCurve() const noexcept { return customCurve; }
    /** The custom curve (message thread), saved with the session. */
    void setCustomCurve (std::vector<KickLockDsp::CurveNode> nodes);
    /** Bumped on every change of the custom curve (the editor redraws). */
    int getCurveVersion() const noexcept { return curveVersion; }

protected:
    void saveExtraState (juce::ValueTree& state) override;
    void loadExtraState (const juce::ValueTree& state) override;

private:
    std::vector<KickLockDsp::CurveNode> customCurve;
    int curveVersion = 0;
    struct ResetSnapshot
    {
        std::vector<std::pair<juce::RangedAudioParameter*, float>> values; // (normalised)
        std::vector<KickLockDsp::CurveNode> curve;
    };
    std::optional<ResetSnapshot> resetSnapshot;
};
} // namespace kl
