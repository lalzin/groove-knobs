#pragma once

#include "SpotlightProcessor.h"

namespace sp
{
/** Provisional editor (step 1): the Groove Knobs one-knob layout with a
    "stage" palette and a placeholder for Lumi. The stage, the beam, the
    stage lights and the real Lumi come with step 6. */
class SpotlightEditor final : public gk::OneKnobEditor
{
public:
    explicit SpotlightEditor (SpotlightProcessor& p);
    static gk::Palette makePalette();
};
} // namespace sp
