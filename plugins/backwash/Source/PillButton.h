#pragma once
// A rounded button in the suite's font (Backwash 2: the studio and the FX strip).

#include <groove_core/groove_core.h>

namespace bw
{
//==============================================================================
/** A rounded button in the suite's font: a toggle (bool parameter), a tab
    (one choice of a parameter), or a plain button. */
class PillButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    PillButton (juce::String t, juce::Colour c) : text (std::move (t)), colour (c) {}

    std::function<void()> onClick;
    std::function<bool()> isOn;
    juce::String text;
    juce::Colour colour;
    float textHeight = 13.0f;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = isOn && isOn();
        const auto fill = on ? colour : (over ? juce::Colour (0xff55555e) : juce::Colour (0xff4a4a52));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (0.0f, 2.0f), r.getHeight() * 0.5f);
        g.setColour (fill.brighter (down ? 0.2f : 0.0f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (juce::Colour (0xff141414));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.5f);
        g.setColour (on ? juce::Colour (0xff141414) : juce::Colour (0xfff3e9d2).withAlpha (isEnabled() ? 0.95f : 0.35f));
        g.setFont (gk::GrooveFonts::font (textHeight).withExtraKerningFactor (0.06f));
        g.drawText (text, getLocalBounds(), juce::Justification::centred);
    }
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        down = false;
        repaint();
        if (getLocalBounds().contains (e.getPosition()) && onClick)
            onClick();
    }

private:
    bool over = false, down = false;
};

} // namespace bw
