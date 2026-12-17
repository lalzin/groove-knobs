#include "SpotlightEditor.h"
#include "ui/LumiMascot.h"
#include "ui/EqCurve.h"
#include "ui/StageUI.h"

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
        setTooltip (gk::tr ("R\xc3\xa9glages fins : EQ, de-esser, dynamique, saturation, espace", "Fine settings: EQ, de-esser, dynamics, saturation, space"));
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

/** A pill bound to a switch parameter (HQ, LISTEN). */
class SwitchPill final : public juce::Button
{
public:
    SwitchPill (juce::AudioParameterBool& p, const gk::Palette& pal, const juce::String& label, const juce::String& tip, juce::Colour lit)
        : juce::Button (label), palette (pal), litColour (lit), link (p, *this)
    {
        setClickingTogglesState (true);
        setTooltip (tip);
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        link.sendInitialUpdate();
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = getToggleState() || down;
        g.setColour (palette (on ? litColour : night).withMultipliedBrightness (over ? 1.2f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (litColour).withAlpha (0.85f));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
        g.setColour (palette (on ? night : cream));
        g.setFont (gk::GrooveFonts::font (9.0f).withExtraKerningFactor (0.1f));
        g.drawText (getName(), b, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
    juce::Colour litColour;
    juce::ButtonParameterAttachment link;
};

/** The fine settings: the micro EQ (its curve, points to drag), then the
    DE-ESSER, the DYNAMICS, the SATURATION and the SPACE (echo division and
    amount, plate decay, ducking). Each acts on top of the big knob's curve;
    double-click a knob or a point for its default. */
class SpotlightEditor::SettingsPanel final : public juce::Component
{
public:
    SettingsPanel (SpotlightProcessor& p, const gk::Palette& pal) : palette (pal), curve (p, pal)
    {
        setTitle ("Fine settings");
        addAndMakeVisible (curve);
        groups = { { "DE-ESSER", { params::deessTrim, params::deessFreq }, 0, 0, 3 },
                   { "RESONANCE", { params::reso }, 0, 3, 1 },
                   { "DYNAMICS", { params::levelTrim, params::compTrim }, 1, 0, 2 },
                   { "SATURATION", { params::driveTrim }, 1, 2, 2 },
                   { "SPACE", { params::delayDiv, params::echoTrim, params::decay, params::duck }, 2, 0, 4 } };
        for (auto& gr : groups)
            for (int k : gr.knobs)
            {
                knobs.push_back (std::make_unique<gk::SmallKnob> (p.getKnobParameter (k), palette, p.getConfig().knobs[(size_t) k].caption,
                                                                  palette.arcColour (gr.row == 0 ? 0.5f : (gr.row == 1 ? 0.9f : 0.2f))));
                addAndMakeVisible (*knobs.back());
            }
        listen = std::make_unique<SwitchPill> (p.getSwitchParameter (params::listen), palette, "LISTEN",
                                               gk::tr ("LISTEN : n'\xc3\xa9" "coute que ce que le de-esser retire (pour r\xc3\xa9gler S FREQ et DE-ESS)",
                                                       "LISTEN: hear only what the de-esser takes away (to set S FREQ and DE-ESS)"),
                                               pink);
        addAndMakeVisible (*listen);
        hq = std::make_unique<SwitchPill> (p.getSwitchParameter (params::hq), palette, "HQ",
                                           gk::tr ("HQ : sur\xc3\xa9" "chantillonnage 4x de la saturation (2 \xc3\xa9" "chantillons de latence en plus)",
                                                   "HQ: 4x oversampling of the saturation (2 more samples of latency)"),
                                           gold);
        addAndMakeVisible (*hq);
    }

    void resized() override
    {
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (titleH);
        curve.setBounds (area.withHeight (curveH));
        const auto rows = area.withTrimmedTop (curveH + gapH);
        const int slotW = rows.getWidth() / 4;
        auto slot = [&] (int row, int column) { return juce::Rectangle<int> (rows.getX() + column * slotW, rows.getY() + row * rowH + 14, slotW, rowH - 14); };
        size_t ki = 0;
        for (auto& gr : groups)
            for (size_t j = 0; j < gr.knobs.size(); ++j, ++ki)
                knobs[ki]->setBounds (slot (gr.row, gr.column + (int) j).withSizeKeepingCentre (62, 64));
        listen->setBounds (slot (0, 2).withSizeKeepingCentre (70, 24));
        hq->setBounds (slot (1, 3).withSizeKeepingCentre (52, 24));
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
        g.setFont (gk::GrooveFonts::font (11.0f).withExtraKerningFactor (0.2f));
        g.drawText ("FINE SETTINGS", b.withHeight (26.0f), juce::Justification::centred);
        const auto rows = getLocalBounds().reduced (12, 0).withTrimmedTop (titleH + curveH + gapH);
        const int slotW = rows.getWidth() / 4;
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.14f));
        for (auto& gr : groups)
        {
            const auto r = juce::Rectangle<int> (rows.getX() + gr.column * slotW + 6, rows.getY() + gr.row * rowH, gr.span * slotW - 12, 12).toFloat();
            g.setColour (palette (gold).withAlpha (0.95f));
            g.drawText (gr.caption, r, juce::Justification::centredLeft);
            g.setColour (palette (violet).withAlpha (0.5f));
            g.fillRect (r.getX(), r.getBottom() + 1.0f, r.getWidth(), 1.0f);
        }
    }

private:
    struct Group
    {
        juce::String caption;
        std::vector<int> knobs;
        int row = 0, column = 0, span = 1;
    };
    static constexpr int titleH = 26, curveH = 92, gapH = 4, rowH = 76; // 26 + 96 + 3 x 76 = 350 (the panel: 354)
    const gk::Palette& palette;
    EqCurve curve;
    std::vector<Group> groups;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    std::unique_ptr<SwitchPill> listen, hq;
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
    addToCanvas (*panel, { 14, 52, 392, 354 });
    panel->setVisible (false);
    more = std::make_unique<MoreButton> (getPalette());
    addToCanvas (*more, { 344, 410, 46, 26 }); // under CHARACTER
    more->onClick = [this] { panel->setVisible (more->getToggleState()); };

    // the stage: IN / OUT meters on the edges, the stage lights on trusses on
    // either side of Lumi (chain order: LEVEL, DE-ESS, COMP | AUTO, LIMIT)
    meters[0] = std::make_unique<LevelMeter> (p, getPalette(), false);
    meters[1] = std::make_unique<LevelMeter> (p, getPalette(), true);
    addToCanvas (*meters[0], { 8, 64, 22, 156 });
    addToCanvas (*meters[1], { 390, 64, 22, 156 });
    using S = StageLights::Source;
    lights[0] = std::make_unique<StageLights> (p, getPalette(), true, std::vector<S> { S::leveler, S::deesser, S::comp });
    lights[1] = std::make_unique<StageLights> (p, getPalette(), false, std::vector<S> { S::autoGain, S::limiter });
    addToCanvas (*lights[0], { 32, 62, 116, 158 }); // wide enough for the longest beam
    addToCanvas (*lights[1], { 272, 62, 116, 158 });
    // A / B under OUTPUT, left of the ring's "OFF"
    abBar = std::make_unique<ABCompareBar> (p, getPalette());
    addToCanvas (*abBar, { 10, 442, 98, 20 });
    panel->toFront (false); // the "..." panel covers the stage

    stageBypass = p.getBypassParameterObject().get() ? 1.0f : 0.0f;
    for (auto& m : meters)
        m->snap (stageBypass);
    for (auto& l : lights)
        l->snap (stageBypass);
}

void SpotlightEditor::editorTick (double dt)
{
    auto& proc = static_cast<SpotlightProcessor&> (processor);
    const float target = proc.getBypassParameterObject().get() ? 1.0f : 0.0f;
    stageBypass += (target - stageBypass) * (float) juce::jmin (1.0, dt / 0.15);
    abBar->refresh();
    stageElapsed += dt;
    if (! stageLimiter.due (dt))
        return;
    for (auto& m : meters)
    {
        m->advance (stageElapsed, stageBypass);
        m->repaint();
    }
    for (auto& l : lights)
    {
        l->advance (stageElapsed, stageBypass);
        l->repaint();
    }
    stageElapsed = 0.0;
}

SpotlightEditor::~SpotlightEditor() = default;

void SpotlightEditor::showSettings (bool open)
{
    more->setToggleState (open, juce::dontSendNotification);
    panel->setVisible (open);
}
} // namespace sp
