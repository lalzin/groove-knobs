#pragma once

#include "HandsUpProcessor.h"

namespace hu
{
/** HANDS UP, 860 x 620. Left: Hype (the mascot), the rise shape and the
    downlifter's length. Centre: HYPE, big, on a sunburst, with a ring of
    LEDs that shows the build in real time and the bars left before the
    drop; around it AUTO RISE, ROLL, ON BAR, GAP, IMPACT, TAILS. Right: the 4
    pads (their light flashes on every hit; drop an audio file on one).
    Below: the step sequencer, always in view (patterns A-D, the step
    generator and its styles, CLEAR, FILL, the 16 steps). Bottom: the
    presets, RENDER (render, then drag the WAV into the DAW), FX (the
    advanced panel: effects, roll, pads, render settings).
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
    juce::String styleName() const;
    void stepStyle (int delta);

    class Backdrop;
    class Ring;
    class Pad;
    class Chip;
    class RenderHandle;
    class FxButton;
    class FxPanel;
    class StepGrid;
    class FlatButton;

    HandsUpProcessor& proc;

    std::unique_ptr<Backdrop> backdrop;
    std::unique_ptr<Ring> ring;
    std::vector<std::unique_ptr<Pad>> pads;
    std::vector<std::unique_ptr<gk::ChoiceSelector>> selectors;
    std::vector<std::unique_ptr<Chip>> chips;
    std::unique_ptr<RenderHandle> render;
    std::unique_ptr<FxButton> fx;
    std::unique_ptr<FxPanel> panel;
    std::unique_ptr<StepGrid> steps;
    std::vector<std::unique_ptr<FlatButton>> buttons;
    FlatButton* styleButton = nullptr;
    std::unique_ptr<juce::ParameterAttachment> patternAttach;
    juce::Random rng;
    float faceShown = 0.0f;
    gk::FrameLimiter limiter { 60.0 };
};
} // namespace hu
