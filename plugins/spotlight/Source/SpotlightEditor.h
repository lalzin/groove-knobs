#pragma once

#include "SpotlightProcessor.h"

namespace sp
{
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

private:
    class MoreButton;
    class SettingsPanel;
    std::unique_ptr<SettingsPanel> panel;
    std::unique_ptr<MoreButton> more;
};
} // namespace sp
