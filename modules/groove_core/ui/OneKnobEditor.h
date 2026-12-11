#pragma once

namespace gk
{
/** Generic Groove Knobs editor: header, mascot, big knob, preset bar and
    an on/off button, laid out on a 420 × 520 base canvas that scales from
    75 % to 200 % with a fixed ratio (corner resizer). A plugin provides its
    palette, title and mascot (frames + optional decorations). */
class OneKnobEditor : public juce::AudioProcessorEditor
{
public:
    static constexpr int baseWidth = 420, baseHeight = 520; // the default canvas (OneKnobConfig::editorWidth / Height)
    static constexpr float minScale = 0.75f, maxScale = 2.0f;

    using MascotFactory = std::function<std::unique_ptr<MascotComponent> (AudioFeatures&, const Palette&)>;

    OneKnobEditor (OneKnobProcessor& processor, Palette palette, juce::String title, const MascotFactory& makeMascot);
    ~OneKnobEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

    /** Brings every animation to the state implied by the parameters, with no
        motion (deterministic screenshots). */
    void snapForSnapshot();

    BigKnob& getKnob() noexcept { return *knob; }
    /** The window's tooltips (one per editor: plugin editors must not create
        another one, or tips would show twice). */
    juce::TooltipWindow& getTooltipWindow() noexcept { return tooltipWindow; }
    ToggleChips* getToggleChips() noexcept { return toggleChips.get(); }
    ToggleChips* getSwitchChips() noexcept { return switchChips.get(); }
    /** Adds a plugin-specific component to the base canvas (420 x 520
        coordinates), e.g. a bottom bar replacing the preset bar. */
    void addToCanvas (juce::Component& c, juce::Rectangle<int> bounds);
    /** Renders the static background once (at the screen's resolution) and
        reuses it: much cheaper repaints of an animated mascot / knob. */
    void setBackgroundCached (bool cached);
    SmallKnob* getSmallKnob (int index) noexcept { return juce::isPositiveAndBelow (index, (int) smallKnobs.size()) ? smallKnobs[(size_t) index].get() : nullptr; }
    PresetBar& getPresetBar() noexcept { return *presetBar; }
    MascotComponent& getMascot() noexcept { return *mascot; }
    /** The "?" guide over the whole editor (OneKnobConfig::guideFr / guideEn). */
    void showGuide (bool show);
    bool hasGuide() const noexcept { return guideButton != nullptr; }
    Palette& getPalette() noexcept { return palette; }

protected:
    /** Wide layouts: moves the mascot and the big knob (base coordinates) and
        hides the preset tags under the knob. */
    void placeMascotAndKnob (juce::Rectangle<int> mascotBounds, juce::Rectangle<int> knobBounds);
    int getBaseWidth() const noexcept { return canvasWidth; }
    /** Another width for the base canvas (e.g. a page of the plugin wider than
        another): keeps the scale, recentres the title, moves the power button,
        and resizes the window (the host follows). The plugin lays out its own
        components. */
    void setBaseWidth (int newWidth) { setBaseSize (newWidth, canvasHeight); }
    /** The base canvas size (the host resizes the window, same scale). */
    void setBaseSize (int newWidth, int newHeight);
    /** The shared controls (mascot, big knob, presets, chips, small knobs), to
        show or hide them with a page. */
    std::vector<juce::Component*> getOneKnobControls();
    int getBaseHeight() const noexcept { return canvasHeight; }

    /** Called every frame (and on snapshots) after the generic animation, for
        plugin-specific UI updates. Frames come at the screen's refresh rate
        (60 to 240 Hz): animate by `dt` (seconds), and space the repaints of
        anything that moves continuously with a FrameLimiter (30 fps, 15
        with "Reduce animations"). */
    virtual void editorTick (double dt) { juce::ignoreUnused (dt); }

private:
    class Canvas;
    class PowerButton;

    void tick (double timestampSeconds);
    void updateFromParameters (double dt, bool snap);

    OneKnobProcessor& proc;
    int canvasWidth;
    int canvasHeight;
    Palette palette;
    GrooveLookAndFeel lookAndFeel;
    juce::String title;

    std::unique_ptr<Canvas> canvas;
    std::unique_ptr<MascotComponent> mascot;
    std::unique_ptr<BigKnob> knob;
    std::unique_ptr<PresetBar> presetBar;
    std::unique_ptr<PresetTags> presetTags;
    std::unique_ptr<ToggleChips> toggleChips, switchChips;
    std::unique_ptr<ChoiceChips> choiceChips;
    std::vector<std::unique_ptr<SmallKnob>> smallKnobs;
    class CreditLink;
    std::unique_ptr<CreditLink> creditLink;
    class UpdateBadge;
    std::unique_ptr<UpdateBadge> updateBadge;
    std::unique_ptr<UpdateCheck> updateCheck;
    class GuideButton;
    std::unique_ptr<GuideButton> guideButton;
    std::unique_ptr<GuideOverlay> guide;
    int shownPreset = -1, shownSide = -2;
    std::unique_ptr<PowerButton> power;
    std::unique_ptr<juce::ButtonParameterAttachment> powerAttachment;

    void showCreditMenu();
    void useSoftwareRendererOnWindows();

    TimeSmoother uiAmount, uiBypass;
    FrameLimiter knobLimiter; // the big knob's beat animation
    double lastTimestamp = -1.0;
    float lastSaturation = 1.0f;
   #if JUCE_WINDOWS
    juce::ComponentPeer* rendererPeer = nullptr; // the window whose renderers were listed
    int softwareRenderer = -1;
   #endif
    juce::TooltipWindow tooltipWindow { this, 700 };
    juce::VBlankAttachment vblank;
};
} // namespace gk
