#pragma once

#include "BackwashBounce.h"

namespace bw
{
/** The WAV chip (left of the knob, under LIVE / LOCK). Once Backwash has
    heard a whole bar (its LIVE memory), the chip turns into a handle: drag it
    into the DAW and you get the swells of that bar as a WAV loop, rendered
    at the moment of the drag with the current settings. Put it on a track
    from a bar line, loop it, and Backwash can go: no latency at all.

        WAV (waiting for a bar) ──a bar heard──> DRAG (drag out; click: show the last file)

    Right-click: 1, 2 or 4 bars, the swells alone or with the bar heard, listen
    again, show the last file, open the folder. The small circular arrow next
    to "WAV" listens again (a new bar is recorded, even with LOCK on). At 0 %
    the chip is dimmed (no swell to export); a failed render says so for a
    moment. */
class BounceChip final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    BounceChip (BackwashProcessor& live, const gk::Palette& palette);

    /** Where the WAVs go (tests, screenshots); created on the first export. */
    juce::File folder = bounce::defaultFolder();
    /** Is there a bar to drag out? */
    bool isReady() const noexcept { return ready; }
    /** Is the knob up (something to export)? */
    bool isEnabledForExport() const noexcept { return knobUp; }
    /** Screenshots: forces the state. */
    void setReadyForSnapshot (bool r) { ready = r; forced = true; updateTooltip(); repaint(); }
    /** Shows the failure warning (also used when a render fails). */
    void showFailure();
    bool isShowingFailure() const noexcept { return failureTicks > 0; }

    /** Renders and writes the WAV with the chip's options (what a drag does
        before the drag itself). Invalid file on failure (and the warning). */
    juce::File exportNow();
    /** Listen again: the next whole bar played becomes the memory. */
    void relisten();

    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

    static constexpr float captionHeight = 13.0f, chipHeight = 21.0f;
    /** A click moving less than this is a click (shows the last file), not a drag. */
    static constexpr int dragThreshold = 8;

private:
    void timerCallback() override;
    void updateTooltip();
    void showMenu();
    juce::Rectangle<float> relistenArea() const;

    BackwashProcessor& live;
    const gk::Palette palette;
    juce::File lastFile;
    bool ready = false, forced = false, over = false, dragging = false, busy = false, knobUp = true, onRelisten = false;
    int failureTicks = 0;
};
} // namespace bw
