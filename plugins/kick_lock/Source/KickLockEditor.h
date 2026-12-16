#pragma once

#include "KickLockProcessor.h"

namespace kl
{
/** Kick Lock UI, 760 x 480 (75..200 %, fixed ratio):

        made by LALZIN            KICK LOCK                  [● status]  (power)
        ┌───────────┬──────────────────────────────────────┬─────────────────┐
        │ phase     │ OSCILLOSCOPE: the last kicks overlaid │ SHAPE  RELEASE  │
        │ gauge     │ (sub cyan, kick orange, target line)  │ TARGET  OFFSET  │
        │  Phaze    │ + the last 2 s underneath             │ SUB CUT WAVE ST │
        │           ├──────────────────────────────────────┤      DEPTH      │
        │ sub wave  │ THRESHOLD  ( DRY ◄ MIX ► WET )  LOCK  │                 │
        │           │                                  MODE │                 │
        └───────────┴──────────────────────────────────────┴─────────────────┘
        erreur · confiance · somme mono · f0 · latence            [Réinitialiser]

    Everything reads the engine's lock-free telemetry; no allocation per frame. */
class KickLockEditor final : public gk::OneKnobEditor
{
public:
    explicit KickLockEditor (KickLockProcessor& p);
    ~KickLockEditor() override;
    static gk::Palette makePalette();

    /** Screenshots: the mascot and the status show this status (-1 = live). */
    void setPreviewStatus (int status, int kicks);
    /** Screenshots: the scope explains TARGET (0), OFFSET (1), SUB CUT (2) or WAVE START (3). */
    void setPreviewExplanation (int which);

protected:
    void editorTick (double dt) override;

private:
    class StatusPill;
    class PhaseGauge;
    class Scope;
    class MetricsBar;
    class LockButton;
    class FollowButton;

    KickLockProcessor& proc;
    std::unique_ptr<StatusPill> status;
    std::unique_ptr<PhaseGauge> gauge;
    std::unique_ptr<Scope> scope;
    std::unique_ptr<MetricsBar> metrics;
    class EnginePill;
    std::unique_ptr<EnginePill> engine;
    std::unique_ptr<juce::ButtonParameterAttachment> engineAttachment;
    std::unique_ptr<LockButton> lockButton, phaseButton;
    std::unique_ptr<juce::ButtonParameterAttachment> lockAttachment, phaseAttachment;
    std::unique_ptr<FollowButton> followButton;
    std::unique_ptr<juce::ButtonParameterAttachment> followAttachment;
    std::unique_ptr<gk::ChoiceSelector> shape, release, trigger, linkSel, monoSel, precisionSel, duckSel;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    std::unique_ptr<juce::Component> panelsHolder;
    int previewStatus = -1, frameCount = 0;
    bool tooltipsSet = false, shownPrecise = false;
    juce::String shownLinkName, linkText;
    int shownLinkChannel = -1;

public:
    /** Tests: how many times the scope asked to be redrawn (only on a change, ~30 a second at most). */
    int scopePaintCount() const noexcept;
    /** Tests: one frame of the window (the vertical blank calls it). */
    void tickForTests (double dt) { editorTick (dt); }
    /** Tests: the scope redraws at the next tick (screenshots). */
    void invalidateScope();
    /** Tests: the LINK selector's text (the followed Send's name in it). */
    juce::String linkSelectorText() const;
    /** Tests: the PRECISE pill's tooltip and its latency. */
    juce::String engineTooltip() const;
    juce::String precisionTooltip() const;
    /** Tests: is the kick light on? */
    bool kickLightOn() const;

private:
    std::array<float, 4> lastKnobValues { -1.0f, -1.0f, -1.0f, -1.0f };
};
} // namespace kl
