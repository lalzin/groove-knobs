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

private:
    class CutoffBadge;
    FrenchFilterProcessor& ffProc;
    std::vector<FrenchFilterPreset> presets;
    std::unique_ptr<CutoffBadge> cutoff;
};
} // namespace ff
