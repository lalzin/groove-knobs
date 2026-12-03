#pragma once

#include "HandsUpProcessor.h"

namespace hu
{
/** HANDS UP, 640 x 460. Left: Hype (the mascot), the rise shape and the
    downlifter's length. Centre: HYPE with a ring that shows the build in
    real time and the bars left before the drop; under it AUTO RISE, ROLL,
    GAP, IMPACT and the ON BAR / SEQ / TAILS chips. Right: the 4 pads (their
    light flashes on every hit; drop an audio file on one). Bottom: the
    presets, RENDER (render, then drag the WAV into the DAW), FX (the
    advanced panel: effects, roll, sequencer, pads, render settings).
    Flashy yellow, dark purple, white. */
class HandsUpEditor final : public gk::OneKnobEditor
{
public:
    explicit HandsUpEditor (HandsUpProcessor& p);
    ~HandsUpEditor() override;
    static gk::Palette makePalette();

    /** Screenshots: the FX panel open on page `page` (-1: closed). */
    void showPanelPage (int page);

private:
    void editorTick (double dt) override;

    class Backdrop;
    class Ring;
    class Pad;
    class Chip;
    class RenderHandle;
    class FxButton;
    class FxPanel;
    class StepGrid;

    std::unique_ptr<Backdrop> backdrop;
    std::unique_ptr<Ring> ring;
    std::vector<std::unique_ptr<Pad>> pads;
    std::vector<std::unique_ptr<gk::ChoiceSelector>> selectors;
    std::vector<std::unique_ptr<Chip>> chips;
    std::unique_ptr<RenderHandle> render;
    std::unique_ptr<FxButton> fx;
    std::unique_ptr<FxPanel> panel;
    gk::FrameLimiter limiter { 60.0 };
};
} // namespace hu
