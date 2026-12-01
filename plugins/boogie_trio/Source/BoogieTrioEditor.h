#pragma once

#include "BoogieTrioProcessor.h"

namespace bt
{
/** Boogie Trio UI: the Groove Knobs editor with the "70s sunset" palette,
    the VINTAGE / WIDE chips and Velvet (who becomes a trio). "⋯" (bottom
    right) opens the rest, sorted: VOICES (RATE, DEPTH, VIBRATO, DRIFT),
    COLOUR (TONE, LOW CUT, FEEDBACK, SPACE), MOTION (TREMOLO, PHASER, MIX,
    WIDTH), with RESET, the chorus RATE's tempo sync and a close cross; a
    click outside the panel closes it too. */
class BoogieTrioEditor final : public gk::OneKnobEditor
{
public:
    explicit BoogieTrioEditor (BoogieTrioProcessor& p);
    ~BoogieTrioEditor() override;

    static gk::Palette makePalette();

    /** Screenshots: the settings panel open. */
    void setPanelOpen (bool open);
    bool isPanelOpen() const noexcept;

    // Tests
    bool arePanelKnobsDimmed() const noexcept;
    void resetPanelKnobs();      // the panel's RESET
    void clickOutsidePanel();    // a click on the backdrop

protected:
    void editorTick (double dt) override;

private:
    class MoreButton;
    class PanelButton;
    class SyncChip;
    class Backdrop;
    class SettingsPanel;
    BoogieTrioProcessor& btProc;
    std::unique_ptr<Backdrop> backdrop;
    std::unique_ptr<SettingsPanel> panel;
    std::unique_ptr<MoreButton> more;
};
} // namespace bt
