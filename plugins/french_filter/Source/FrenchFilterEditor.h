#pragma once

#include "FrenchFilterProcessor.h"

namespace ff
{
/** French Filter UI: the generic Groove Knobs editor with the French palette
    (charcoal, tricolour knob) and the beret mascot. While the knob is
    hovered or dragged, the filter's cutoff in Hz shows under its value. */
class FrenchFilterEditor final : public gk::OneKnobEditor
{
public:
    explicit FrenchFilterEditor (FrenchFilterProcessor& p);
    ~FrenchFilterEditor() override;

    static gk::Palette makePalette();

    /** "LP 1.2 kHz", "HP 350 Hz", "ROOM LP 650 Hz" (Space-style sides); empty
        at the centre. */
    static juce::String cutoffText (const FrenchFilterPreset& preset, float macro);

protected:
    void editorTick (double dt) override;

    /** "DROP", or "DROP 3" (beats left) while armed. */
    static juce::String dropLabel (bool armed, float beatsLeft);

private:
    class CutoffBadge;
    class DropButton;
    class LandingMarker;
    FrenchFilterProcessor& ffProc;
    std::vector<FrenchFilterPreset> presets;
    std::unique_ptr<CutoffBadge> cutoff;
    std::unique_ptr<DropButton> dropButton;
    std::unique_ptr<gk::ChoiceSelector> dropAt;
    std::unique_ptr<LandingMarker> landing;
    int seenDropCount = 0, shownArmed = -1;
    gk::FrameLimiter dropLimiter;
};
} // namespace ff
