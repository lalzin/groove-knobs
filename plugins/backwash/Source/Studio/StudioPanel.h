#pragma once
// The STUDIO panel (right half of Backwash 2's window):
//
//   STUDIO        [GRAB 2 BARS] (GRAB)                  source / status
//   ┌ waveform: bar lines, the words, the selection, PLAY's position ───┐
//   └ click a word / drag a passage / drop an audio file ───────────────┘
//   (RISER) (STUTTER)
//   selectors + switches of the mode
//   knobs of the mode
//   (PLAY)  [ DRAG THE WAV ]                                 file name

#include "../BackwashProcessor.h"

namespace bw::studio
{
class WaveView;
class PillButton;
class ResultView;

class StudioPanel final : public juce::Component, private juce::Timer
{
public:
    StudioPanel (BackwashProcessor& processor, const gk::Palette& palette);
    ~StudioPanel() override;

    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    void resized() override;

    /** Shows a message under the waveform for a few seconds. */
    void setStatus (const juce::String& text, bool warning = false);
    /** Screenshots: a frame without the timer. */
    void refresh();

    static constexpr int width = 424, height = 456;
    const Render* getShownRender() const noexcept { return shown.get(); }
    /** Tests / screenshots: waits for the background render. */
    void waitForRender();

    // (tests / screenshots)
    void grab();
    void play();
    juce::File exportWav();
    WaveView& getWave() noexcept { return *wave; }
    void showFxForSnapshot() { fxView = true; showMode(); }

private:
    void timerCallback() override;
    void showMode();
    juce::Rectangle<int> dragArea() const { return { 104, 408, 200, 44 }; }
    /** The render of the current settings: the one shown if up to date, else rendered now. */
    std::shared_ptr<const Render> currentRender();
    void startRender();

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { overDrag = false; repaint(); }

    BackwashProcessor& proc;
    const gk::Palette& palette;
    std::unique_ptr<WaveView> wave;
    std::unique_ptr<ResultView> result;
    // the result, rendered in the background after each change
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1).withThreadName ("Backwash studio") };
    std::shared_ptr<const Render> shown;
    int shownRenderVersion = -1, pendingVersion = -1;
    std::unique_ptr<gk::ChoiceSelector> grabBars;
    std::unique_ptr<PillButton> grabButton, riserTab, stutterTab, fxTab, playButton;
    bool fxView = false; // the FX page instead of the mode's controls
    // FX (after either mode)
    std::unique_ptr<gk::ChoiceSelector> fxEchoGrid;
    std::unique_ptr<PillButton> fxOnDrop, fxReset;
    std::vector<std::unique_ptr<gk::SmallKnob>> fxKnobs;
    // RISER
    std::unique_ptr<gk::ChoiceSelector> riserLength;
    std::unique_ptr<PillButton> riserLand;
    std::vector<std::unique_ptr<gk::SmallKnob>> riserKnobs;
    // STUTTER
    std::unique_ptr<gk::ChoiceSelector> stutterRepeats, stutterDivision;
    std::unique_ptr<PillButton> stutterReverse, stutterLand;
    std::vector<std::unique_ptr<gk::SmallKnob>> stutterKnobs;

    juce::String status, lastFileName;
    bool statusWarning = false, overDrag = false, dragging = false;
    int statusTicks = 0, shownVersion = -1;
    juce::File folder;
};
} // namespace bw::studio
