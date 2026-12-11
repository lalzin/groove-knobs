#pragma once

#include "BackwashProcessor.h"

namespace bw
{
class SwellMascot;
namespace studio { class StudioPanel; }
class FxStrip;

/** Backwash UI: the Groove Knobs editor, "retro surf" theme, LONG / SHIMMER
    chips, a knob whose arc breathes with each swell, and Swell. The WAV chip
    drags the swells of the bar heard into the DAW. */
class BackwashEditor final : public gk::OneKnobEditor
{
public:
    explicit BackwashEditor (BackwashProcessor& p);
    ~BackwashEditor() override;

    studio::StudioPanel& getStudio() noexcept { return *studioPanel; }
    /** 0: LIVE (the effect, 420 x 676), 1: STUDIO (860 x 616). Kept by the processor. */
    static constexpr int effectHeight = 676, studioHeight = 616;
    void showPage (int page);

    static gk::Palette makePalette();

    /** Screenshots: fixes the breath (0..1), -1 = live. */
    void setInhaleOverride (float inhale);

protected:
    void editorTick (double dt) override;

private:
    BackwashProcessor& proc;
    std::unique_ptr<studio::StudioPanel> studioPanel;
    std::unique_ptr<FxStrip> liveFxStrip; // the EFFECT page's FX, under the preset bar
    int liveFxVersion = -1;
    class PageSwitch;
    std::unique_ptr<PageSwitch> pageSwitch;
    float inhaleOverride = -1.0f;
};
} // namespace bw
