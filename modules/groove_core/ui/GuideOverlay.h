#pragma once

namespace gk
{
/** The "?" guide: a scrolling panel over the whole editor that explains
    what every control does. The text comes from OneKnobConfig::guideFr /
    guideEn (chosen by the system language): sections separated by lines
    starting with "# " (the title), the body's line breaks kept.
    At the bottom, a button to Groove Knobs Connect (updates, other
    plug-ins). Esc or OK closes it. */
class GuideOverlay final : public juce::Component
{
public:
    GuideOverlay (const Palette& palette, juce::String pluginName, juce::String text, juce::String updateSlug);
    ~GuideOverlay() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override {} // (clicks never reach the controls under it)

    struct Section
    {
        juce::String title, body;
    };
    /** "# TITLE\nbody\n# TITLE\nbody" -> sections (text before the first title: a section without title). */
    static std::vector<Section> parse (const juce::String& text);
    /** True for a French system language. */
    static bool useFrench();

private:
    class Content;
    class Pill;
    const Palette& palette;
    juce::String name;
    juce::Viewport viewport;
    std::unique_ptr<Content> content;
    std::unique_ptr<Pill> okButton, connectButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuideOverlay)
};
} // namespace gk
