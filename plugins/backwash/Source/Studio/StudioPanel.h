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
#include "../PillButton.h"

namespace bw::studio
{
class WaveView;
using bw::PillButton;
class ResultView;
class GuideOverlay;
}
namespace bw { class FxStrip; }
namespace bw::studio
{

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

    // the whole window under the header (the LIVE | STUDIO switch sits top left):
    // the waveform across, the mode's settings on the left, the result on the right
    static constexpr int width = 832, height = 548, columnWidth = 424, pageTop = 40, fxTop = 406;
    const Render* getShownRender() const noexcept { return shown.get(); }
    /** While PLAY plays: Swell's breath, rising to the drop (1), then letting go. -1: not playing. */
    float previewInhale() const;
    /** Tests / screenshots: waits for the background render. */
    void waitForRender();

    // (tests / screenshots)
    void grab();
    /** REC: records from the next bar line; again (STOP): what was recorded becomes the take. */
    void toggleRecord();

    void play();
    juce::File exportWav();
    WaveView& getWave() noexcept { return *wave; }
    void showPageForSnapshot (int p) { page = p; showMode(); }
    /** The guide ("?"): every function explained. */
    void showGuide (bool show);
    void setHoverHelpForSnapshot (const juce::String& t) { hoverHelp = t; }

private:
    void timerCallback() override;
    void showMode();
    juce::Rectangle<int> dragArea() const { return { 444, 494, 388, 52 }; }
    /** The render of the current settings: the one shown if up to date, else rendered now. */
    std::shared_ptr<const Render> currentRender();
    void startRender();

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void setHelp (juce::Component& c, const char* utf8);
    void updateHover (const juce::MouseEvent& e);
    std::map<juce::Component*, juce::String> helpTexts;
    juce::String hoverHelp;
    std::unique_ptr<PillButton> helpButton;
    std::unique_ptr<GuideOverlay> guide;

    BackwashProcessor& proc;
    const gk::Palette& palette;
    std::unique_ptr<WaveView> wave;
    std::unique_ptr<ResultView> result;
    std::unique_ptr<FxStrip> fxStrip;
    // the result, rendered in the background after each change
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1).withThreadName ("Backwash studio") };
    std::shared_ptr<const Render> shown;
    int shownRenderVersion = -1, pendingVersion = -1;
    std::unique_ptr<gk::ChoiceSelector> grabBars, exportChoice;
    std::unique_ptr<PillButton> grabButton, recButton, playButton, presetsButton;
    int recTicks = 0;
    void updateRecord();
    void updateRecordButton();
    void showRecord (const BackwashProcessor::RecordStatus&);
    // the pages: the four modes (the FX strip under all of them)
    enum { riserPage, stutterPage, throwPage, swellPage, numPages };
    std::array<std::unique_ptr<PillButton>, numPages> tabs;
    std::array<std::vector<juce::Component*>, numPages> pages;
    std::vector<std::unique_ptr<juce::Component>> owned;
    int page = riserPage;
    void showPresets();

    juce::String status, lastFileName;
    bool statusWarning = false, overDrag = false, dragging = false;
    int statusTicks = 0, shownVersion = -1, playAskedTicks = 0;
    bool playWhenReady = false;
    float liveSignature = -1.0f; // (SWELL: the live settings it was rendered with)
    float liveSettingsSignature();
    juce::File folder;
};
} // namespace bw::studio
