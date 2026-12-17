#pragma once

#include "SpotlightProcessor.h"

namespace sp
{
class LevelMeter;
class StageLights;
class ABCompareBar;

/** The Groove Knobs one-knob layout on a stage palette, with Lumi; five
    small knobs on the front, the fine settings in a "..." panel. */
class SpotlightEditor final : public gk::OneKnobEditor
{
public:
    explicit SpotlightEditor (SpotlightProcessor& p);
    ~SpotlightEditor() override;
    static gk::Palette makePalette();

    /** Screenshots: opens the "..." panel. */
    void showSettings (bool open);

    LevelMeter& getMeter (bool output) noexcept { return *meters[output ? 1 : 0]; }
    StageLights& getLights (bool rightSide) noexcept { return *lights[rightSide ? 1 : 0]; }

protected:
    void editorTick (double dt) override;

private:
    class MoreButton;
    class SettingsPanel;
    std::unique_ptr<SettingsPanel> panel;
    std::unique_ptr<MoreButton> more;
    std::unique_ptr<LevelMeter> meters[2];      // IN (left), OUT (right)
    std::unique_ptr<StageLights> lights[2];     // LEVEL / DE-ESS / COMP (left), AUTO / LIMIT (right)
    std::unique_ptr<ABCompareBar> abBar;
    gk::FrameLimiter stageLimiter;
    double stageElapsed = 0.0;
    float stageBypass = 0.0f; // smoothed, the lights fade out
};
} // namespace sp
