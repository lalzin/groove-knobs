#include "SpotlightEditor.h"

namespace sp
{
namespace
{
    /** Lumi stand-in: a round lens that lights up with the knob. */
    class LumiPlaceholder final : public gk::MascotComponent
    {
    public:
        using MascotComponent::MascotComponent;

        void paint (juce::Graphics& g) override
        {
            const auto& st = getState();
            auto r = getLocalBounds().toFloat().withSizeKeepingCentre (90.0f, 90.0f);
            const float light = (1.0f - st.bypass) * st.amount;
            g.setColour (juce::Colour (0xffd4a24c));
            g.fillEllipse (r);
            g.setColour (juce::Colour (0xff2a1f3d).interpolatedWith (juce::Colour (0xfffff3c4), light));
            g.fillEllipse (r.reduced (10.0f));
            g.setColour (juce::Colours::white.withAlpha (0.6f));
            g.setFont (juce::FontOptions (13.0f));
            g.drawText ("LUMI", r.translated (0.0f, 58.0f), juce::Justification::centredTop);
        }
    };
} // namespace

gk::Palette SpotlightEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff1a1238);     // stage night blue / violet
    p.backgroundEdge = juce::Colour (0xff0b0820);
    p.surface = juce::Colour (0xff2a1f52);
    return p;
}

SpotlightEditor::SpotlightEditor (SpotlightProcessor& p)
    : OneKnobEditor (p, makePalette(), "SPOTLIGHT",
                     [] (gk::AudioFeatures& f, const gk::Palette& pal) { return std::make_unique<LumiPlaceholder> (f, pal); })
{
}
} // namespace sp
