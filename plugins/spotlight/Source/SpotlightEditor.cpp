#include "SpotlightEditor.h"
#include "ui/LumiMascot.h"

namespace sp
{
namespace
{
    const juce::Colour gold (0xffffc93c), copper (0xffc8742a), pink (0xffff4fa3), violet (0xff8a4dff), cream (0xfffff1c9),
        night (0xff120c2a);
} // namespace

/** "...": opens / closes the fine settings. */
class SpotlightEditor::MoreButton final : public juce::Button
{
public:
    explicit MoreButton (const gk::Palette& p) : juce::Button ("Settings"), palette (p)
    {
        setClickingTogglesState (true);
        setTooltip (gk::tr ("R\xc3\xa9glages fins : dynamique, EQ, saturation", "Fine settings: dynamics, EQ, saturation"));
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = getToggleState();
        g.setColour (palette (on ? gold : palette.surface).withMultipliedBrightness (over ? 1.2f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (on ? copper : violet));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        g.setColour (palette (on ? night : cream));
        for (int i = -1; i <= 1; ++i)
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (b.getCentre().translated (7.0f * (float) i, 0.0f)));
    }

private:
    const gk::Palette& palette;
};

/** The fine settings, by stage of the chain: DYNAMICS, EQ, SATURATION (with
    HQ). Each acts on top of the big knob's curve; double-click a knob for
    its default (the curve as is). */
class SpotlightEditor::SettingsPanel final : public juce::Component
{
public:
    SettingsPanel (SpotlightProcessor& p, const gk::Palette& pal) : palette (pal)
    {
        setTitle ("Fine settings");
        groups = { { "DYNAMICS", { params::levelTrim, params::compTrim }, 0, 0 },
                   { "SATURATION", { params::driveTrim }, 0, 2 },
                   { "EQ", { params::lowCut, params::bodyDb, params::presenceDb, params::airDb }, 1, 0 } };
        for (auto& gr : groups)
            for (int k : gr.knobs)
            {
                knobs.push_back (std::make_unique<gk::SmallKnob> (p.getKnobParameter (k), palette, p.getConfig().knobs[(size_t) k].caption,
                                                                  palette.arcColour (gr.row == 0 ? 0.35f : 0.85f)));
                addAndMakeVisible (*knobs.back());
            }
        hq = std::make_unique<juce::TextButton> ("HQ");
        hq->setClickingTogglesState (true);
        hq->setTooltip (gk::tr ("HQ : sur\xc3\xa9" "chantillonnage 4x de la saturation (2 \xc3\xa9" "chantillons de latence en plus)",
                                "HQ: 4x oversampling of the saturation (2 more samples of latency)"));
        hq->setColour (juce::TextButton::buttonColourId, palette (night));
        hq->setColour (juce::TextButton::buttonOnColourId, palette (gold));
        hq->setColour (juce::TextButton::textColourOffId, palette (cream));
        hq->setColour (juce::TextButton::textColourOnId, palette (night));
        addAndMakeVisible (*hq);
        hqLink = std::make_unique<juce::ButtonParameterAttachment> (p.getSwitchParameter (params::hq), *hq);
    }

    void resized() override
    {
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (30);
        const int slotW = area.getWidth() / 4, rowH = 96;
        size_t ki = 0;
        for (auto& gr : groups)
            for (size_t j = 0; j < gr.knobs.size(); ++j, ++ki)
            {
                const auto slot = juce::Rectangle<int> (area.getX() + (gr.column + (int) j) * slotW, area.getY() + gr.row * rowH + 14, slotW, rowH - 14);
                knobs[ki]->setBounds (slot.withSizeKeepingCentre (64, 68));
            }
        // HQ beside DRIVE
        hq->setBounds (area.getX() + 3 * slotW + (slotW - 52) / 2, area.getY() + 14 + 22, 52, 24);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (2.0f, 4.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (palette (juce::Colour (0xff2c2160)), b.getCentreX(), b.getY(), palette (night), b.getCentreX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (palette (pink).withAlpha (0.8f));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, 2.0f);
        g.setColour (palette (cream).withAlpha (0.9f));
        g.setFont (gk::GrooveFonts::font (12.0f).withExtraKerningFactor (0.2f));
        g.drawText ("FINE SETTINGS", b.withHeight (28.0f), juce::Justification::centred);
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (30);
        const int slotW = area.getWidth() / 4, rowH = 96;
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.14f));
        for (auto& gr : groups)
        {
            const int span = gr.column == 2 ? 2 : (int) gr.knobs.size(); // SATURATION covers DRIVE and HQ
            const auto r = juce::Rectangle<int> (area.getX() + gr.column * slotW + 6, area.getY() + gr.row * rowH, span * slotW - 12, 12).toFloat();
            g.setColour (palette (gold).withAlpha (0.95f));
            g.drawText (gr.caption, r, juce::Justification::centredLeft);
            g.setColour (palette (violet).withAlpha (0.5f));
            g.fillRect (r.getX(), r.getBottom() + 1.0f, r.getWidth(), 1.0f);
        }
        g.setColour (palette (cream).withAlpha (0.55f));
        g.setFont (gk::GrooveFonts::font (8.5f));
        g.drawText (gk::tr ("Double-clic : la courbe du knob telle quelle", "Double-click: the knob's own curve"),
                    b.withTop (b.getBottom() - 24.0f), juce::Justification::centred);
    }

private:
    struct Group
    {
        juce::String caption;
        std::vector<int> knobs;
        int row = 0, column = 0;
    };
    const gk::Palette& palette;
    std::vector<Group> groups;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    std::unique_ptr<juce::TextButton> hq;
    std::unique_ptr<juce::ButtonParameterAttachment> hqLink;
};

gk::Palette SpotlightEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff1a1238);     // stage night blue / violet
    p.backgroundEdge = juce::Colour (0xff0b0820);
    p.surface = juce::Colour (0xff2a1f52);

    // the stage colours, taken from Lumi: copper body, gold light, violet
    // shoes, pink stage lights (Alan: the big knob must be more colourful)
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
    for (int k = 0; k < params::firstPanelKnob; ++k)
        if (auto* knob = getSmallKnob (k))
            knob->setBounds (spots[k]);

    panel = std::make_unique<SettingsPanel> (p, getPalette());
    addToCanvas (*panel, { 14, 56, 392, 240 });
    panel->setVisible (false);
    more = std::make_unique<MoreButton> (getPalette());
    addToCanvas (*more, { 344, 410, 46, 26 }); // under CHARACTER
    more->onClick = [this] { panel->setVisible (more->getToggleState()); };
}

SpotlightEditor::~SpotlightEditor() = default;

void SpotlightEditor::showSettings (bool open)
{
    more->setToggleState (open, juce::dontSendNotification);
    panel->setVisible (open);
}
} // namespace sp
