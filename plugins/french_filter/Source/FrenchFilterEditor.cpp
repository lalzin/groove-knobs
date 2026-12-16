#include "FrenchFilterEditor.h"
#include "FrenchFilterMascot.h"

namespace ff
{
gk::Palette FrenchFilterEditor::makePalette()
{
    gk::Palette p;
    const juce::Colour blue (0xff2f5bd8), cream (0xfff3e9d2), red (0xffe63946);
    p.background = juce::Colour (0xff36363c);
    p.backgroundEdge = juce::Colour (0xff1b1b1f);
    p.surface = juce::Colour (0xff45454d);
    p.outline = juce::Colour (0xff141414);
    p.text = cream;
    p.accent = blue;
    p.beret = red;
    p.track = juce::Colours::white.withAlpha (0.12f);
    p.pointer = juce::Colour (0xff1a1a1d);
    p.plaque = juce::Colour (0xffefe6d0);
    p.arcStops = { blue, cream, red };
    p.knobBands = { blue, cream, red };
    p.arrowLeft = blue;
    p.arrowRight = red;
    return p;
}

/** The cutoff under the knob's value badge (not clickable: the knob keeps
    the mouse). */
class FrenchFilterEditor::CutoffBadge final : public juce::Component
{
public:
    explicit CutoffBadge (const gk::Palette& p) : palette (p)
    {
        setInterceptsMouseClicks (false, false);
        setAccessible (false);
    }
    void setText (const juce::String& t)
    {
        if (t != text)
        {
            text = t;
            repaint();
        }
    }
    void paint (juce::Graphics& g) override
    {
        if (text.isEmpty())
            return;
        const auto font = gk::GrooveFonts::font (12.0f).withExtraKerningFactor (0.06f);
        const float w = juce::GlyphArrangement::getStringWidth (font, text) + 16.0f;
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (juce::jmin ((float) getWidth() - 2.0f, w), 18.0f);
        g.setColour (palette (palette.outline).withAlpha (0.85f));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (palette (palette.text));
        g.setFont (font);
        g.drawText (text, r, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
    juce::String text;
};

FrenchFilterEditor::FrenchFilterEditor (FrenchFilterProcessor& p)
    : OneKnobEditor (p, makePalette(), FF_PRODUCT_NAME,
                     [] (gk::AudioFeatures& features, const gk::Palette& palette) { return std::make_unique<FrenchFilterMascot> (features, palette); }),
      ffProc (p)
{
    for (int i = 0; i < p.getPresets().size(); ++i)
        presets.push_back (FrenchFilterPreset::fromJson (p.getPresets()[i].json));
    cutoff = std::make_unique<CutoffBadge> (getPalette());
    addToCanvas (*cutoff, { 0, 0, 10, 10 });
    cutoff->setVisible (false);
    if (auto* chips = getSwitchChips())
        chips->setChipTooltip (FrenchFilterDsp::freeTailSwitch,
                               gk::tr ("Free tail : la room / reverb continue de r\xc3\xa9sonner quand le potard revient au centre "
                                       "(coup\xc3\xa9 : elle s'arr\xc3\xaate l\xc3\xa0, comme sur une table de mixage DJ)",
                                       "Free tail: the room / reverb rings out when the knob returns to the centre (off: it stops there, as on a DJ mixer)"));
}

FrenchFilterEditor::~FrenchFilterEditor() = default;

juce::String FrenchFilterEditor::cutoffText (const FrenchFilterPreset& preset, float macro)
{
    if (juce::exactlyEqual (macro, 0.0f))
        return {};
    const auto& side = preset.sideFor (macro);
    const auto t = FrenchFilterDsp::computeTargets (preset, macro);
    const bool lp = side.mode == FrenchFilterSide::Mode::lowpass;
    float hz = lp ? t.lowpassHz : t.highpassHz;
    if (side.filterOnRoom)
        hz = lp ? t.roomLowpassHz : t.roomHighpassHz;
    const auto value = hz >= 1000.0f ? juce::String (hz / 1000.0f, hz < 9950.0f ? 1 : 0) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
    return (side.filterOnRoom ? juce::String ("ROOM ") : juce::String()) + (lp ? "LP " : "HP ") + value;
}

void FrenchFilterEditor::editorTick (double)
{
    auto& knob = getKnob();
    const bool show = knob.isMouseOverOrDragging() && ! presets.empty();
    if (show)
    {
        const int preset = juce::jlimit (0, (int) presets.size() - 1, ffProc.getPresetParameter().getIndex());
        const float macro = ffProc.macroFor (ffProc.getAmountParameter().getValue());
        cutoff->setText (cutoffText (presets[(size_t) preset], macro));
        // just under the value badge (34 px tall, at the knob's centre)
        const auto k = knob.getBounds();
        cutoff->setBounds (juce::Rectangle<int> (150, 20).withCentre (k.getCentre().translated (0, 30)));
    }
    if (cutoff->isVisible() != show)
        cutoff->setVisible (show);
}
} // namespace ff
