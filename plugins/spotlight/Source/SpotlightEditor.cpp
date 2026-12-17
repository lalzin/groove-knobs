#include "SpotlightEditor.h"
#include "ui/LumiMascot.h"

namespace sp
{

gk::Palette SpotlightEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff1a1238);     // stage night blue / violet
    p.backgroundEdge = juce::Colour (0xff0b0820);
    p.surface = juce::Colour (0xff2a1f52);

    // the stage colours, taken from Lumi: copper body, gold light, violet
    // shoes, pink stage lights (Alan: the big knob must be more colourful)
    const juce::Colour gold (0xffffc93c), copper (0xffc8742a), pink (0xffff4fa3), violet (0xff8a4dff), cream (0xfffff1c9);
    p.accent = gold;
    p.beret = pink; // power button, "LALZIN"
    p.arcStops = { violet, pink, gold };
    p.knobRim = copper;
    p.knobRings = { gold, pink, violet, pink, gold }; // a stage-light lens, outside -> centre
    p.pulse = gold;
    p.arrowLeft = violet;
    p.arrowRight = gold;
    p.frameLeft = violet;
    p.frameRight = pink;
    p.lowLabel = cream;
    p.highLabel = gold;
    return p;
}

SpotlightEditor::SpotlightEditor (SpotlightProcessor& p)
    : OneKnobEditor (p, makePalette(), "SPOTLIGHT",
                     [&p] (gk::AudioFeatures&, const gk::Palette& pal) { return std::make_unique<LumiMascot> (p, pal); })
{
    // five small knobs (the frame places three): TONE, SIBILANCE, OUTPUT on
    // the left of the big knob, DOUBLE and SPACE on its right, CHARACTER under them
    const juce::Rectangle<int> spots[] { { 10, 226, 64, 68 }, { 10, 296, 64, 68 }, { 346, 226, 64, 68 }, { 346, 296, 64, 68 }, { 10, 366, 64, 68 } };
    for (int k = 0; k < params::numKnobs; ++k)
        if (auto* knob = getSmallKnob (k))
            knob->setBounds (spots[k]);
}
} // namespace sp
