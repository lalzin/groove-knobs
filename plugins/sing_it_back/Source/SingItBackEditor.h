#pragma once

#include "SingItBackProcessor.h"

namespace sib
{
/** Sing It Back UI, "Stage" theme: orange / teal / plum on the suite's
    charcoal. Sugar and her crowd on top, the CROWD knob (SOLO → CROWD), the
    crowd's style and RESPONSE on the left, harmony and voices on the right, the
    scale bar at the bottom (key, scale, snap, LISTEN, the note being sung)
    instead of a preset bar, and the advanced panel behind "⋯" (spread,
    humanize, dropouts, room, room size, harmony from MIDI). */
class SingItBackEditor final : public gk::OneKnobEditor
{
public:
    explicit SingItBackEditor (SingItBackProcessor& p);
    ~SingItBackEditor() override;
    static gk::Palette makePalette();

    /** Screenshots: Sugar singing (or not), the advanced panel or the voice panel open. */
    void setPreview (bool singing, int syllable, bool advancedOpen, bool voicesOpen = false);

protected:
    void editorTick (double dt) override;

private:
    class ScaleBar;
    class AdvancedPanel;
    class MoreButton;
    class VoicePanel;
    class PanelButton;

    SingItBackProcessor& proc;
    std::unique_ptr<gk::ChoiceSelector> style, response, harmony, voices;
    std::unique_ptr<ScaleBar> scaleBar;
    std::unique_ptr<AdvancedPanel> advanced;
    std::unique_ptr<MoreButton> more;
    std::unique_ptr<gk::SmallKnob> volume;
    std::unique_ptr<VoicePanel> voicePanel;
    std::unique_ptr<PanelButton> voicesButton;
    float pulse = 0.0f;
    int previewDegree = -3; // screenshots: the note shown (-3 = live)
    bool responseClampShown = false;
    /** The tooltips shown (the frame has no TooltipWindow: without one, no
        tooltip ever appears); none made when one already exists. */
    std::unique_ptr<juce::TooltipWindow> tooltips;
};
} // namespace sib
