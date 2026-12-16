#include "BoogieTrioEditor.h"
#include "VelvetMascot.h"

namespace bt
{
namespace
{
const juce::Colour violet (0xff7a4fd0), orange (0xfff29a38), pink (0xffe8508a), cream (0xfff3e9d2);
}

gk::Palette BoogieTrioEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff36363c); // same charcoal as French Filter
    p.backgroundEdge = juce::Colour (0xff1b1b1f);
    p.surface = juce::Colour (0xff45454d);
    p.outline = juce::Colour (0xff141414);
    p.text = cream;
    p.accent = orange;
    p.beret = pink; // power button
    p.track = juce::Colours::white.withAlpha (0.12f);
    p.pointer = juce::Colour (0xff1a1a1d);
    p.plaque = juce::Colour (0xffefe6d0);
    p.arcStops = { cream, orange, pink };
    p.knobBands = { violet, orange, pink }; // the three voices
    p.arrowLeft = violet;
    p.arrowRight = orange;
    p.frameLeft = violet;
    p.frameRight = pink;
    p.lowLabel = violet;  // SOLO
    p.highLabel = pink;   // TRIO
    return p;
}

/** "⋯": opens / closes the settings panel. */
class BoogieTrioEditor::MoreButton final : public juce::Button
{
public:
    explicit MoreButton (const gk::Palette& p) : juce::Button ("Settings"), palette (p)
    {
        setClickingTogglesState (true);
        setTooltip (gk::tr ("Plus de r\xc3\xa9glages : vitesse et profondeur du chorus, vibrato, d\xc3\xa9rive de bande, tonalit\xc3\xa9, "
                            "coupe-bas, feedback, room, tr\xc3\xa9molo, phaser, mix, largeur",
                            "More: chorus rate, depth, vibrato, tape drift, tone, low cut, feedback, room, tremolo, phaser, mix, width"));
        setWantsKeyboardFocus (true);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (palette (getToggleState() ? orange : palette.surface).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        g.setColour (palette (getToggleState() ? palette.outline : palette.text));
        for (int i = -1; i <= 1; ++i)
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (b.getCentre().translated (7.0f * (float) i, 0.0f)));
    }

private:
    const gk::Palette& palette;
};

/** A small pill button of the panel's header (RESET, the close cross). */
class BoogieTrioEditor::PanelButton final : public juce::Button
{
public:
    PanelButton (const gk::Palette& p, juce::String label, juce::String tip, bool cross)
        : juce::Button (label), palette (p), isCross (cross)
    {
        setTooltip (tip);
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.5f);
        const float alpha = over || down ? 1.0f : 0.8f;
        if (isCross)
        {
            g.setColour (palette (cream).withAlpha (alpha));
            const auto c = b.withSizeKeepingCentre (9.0f, 9.0f);
            g.drawLine ({ c.getTopLeft(), c.getBottomRight() }, 2.0f);
            g.drawLine ({ c.getBottomLeft(), c.getTopRight() }, 2.0f);
            return;
        }
        g.setColour (palette (palette.outline).withAlpha (0.6f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (orange).withAlpha (alpha));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
        g.setColour (palette (cream).withAlpha (alpha));
        g.setFont (gk::GrooveFonts::font (8.5f).withExtraKerningFactor (0.12f));
        g.drawText (getName(), b, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
    const bool isCross;
};

/** RATE's tempo sync (FREE, 1/4 BAR ... 4 BARS): a pill in the VOICES line;
    click for the list, wheel / arrows to step. */
class BoogieTrioEditor::SyncChip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SyncChip (juce::AudioParameterChoice& p, const gk::Palette& pal)
        : param (p), palette (pal), attachment (p, [this] (float) { repaint(); }, nullptr)
    {
        setTitle ("Rate sync");
        setTooltip (gk::tr ("Vitesse du chorus : FREE (le potard RATE) ou un balayage cal\xc3\xa9 sur le tempo, de 1/4 de mesure \xc3\xa0 4 mesures",
                            "Chorus rate: FREE (the RATE knob) or one sweep every 1/4 bar to 4 bars, locked to the tempo"));
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool synced = param.getIndex() != BoogieTrioDsp::rateFree;
        g.setColour (palette (synced ? juce::Colour (0xff9a78e6) : palette.outline).withAlpha (synced ? 1.0f : 0.7f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (synced ? palette.outline : cream).withAlpha (synced ? 1.0f : 0.75f));
        g.setFont (gk::GrooveFonts::font (8.0f).withExtraKerningFactor (0.08f));
        g.drawText ("RATE: " + param.getCurrentChoiceName().toUpperCase(), b, juce::Justification::centred);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! contains (e.getPosition()))
            return;
        juce::PopupMenu menu;
        const auto& names = param.choices;
        for (int i = 0; i < names.size(); ++i)
            menu.addItem (i + 1, (i == 0 ? gk::tr ("Free (potard RATE)", "Free (RATE knob)") : names[i]), true, i == param.getIndex());
        juce::Component::SafePointer<SyncChip> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int result)
                            {
                                if (safe != nullptr && result > 0)
                                    safe->set (result - 1);
                            });
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (! juce::exactlyEqual (w.deltaY, 0.0f))
            set (param.getIndex() + (w.deltaY > 0.0f ? 1 : -1));
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::rightKey || k == juce::KeyPress::upKey)
            set (param.getIndex() + 1);
        else if (k == juce::KeyPress::leftKey || k == juce::KeyPress::downKey)
            set (param.getIndex() - 1);
        else
            return false;
        return true;
    }

private:
    void set (int index) { attachment.setValueAsCompleteGesture ((float) juce::jlimit (0, param.choices.size() - 1, index)); }
    juce::AudioParameterChoice& param;
    const gk::Palette& palette;
    juce::ParameterAttachment attachment;
};

/** Behind the open panel, over the rest of the window: a click there closes it. */
class BoogieTrioEditor::Backdrop final : public juce::Component
{
public:
    Backdrop() { setAccessible (false); }
    std::function<void()> onClick;
    void mouseDown (const juce::MouseEvent&) override
    {
        if (onClick)
            onClick();
    }
};

/** The settings the front panel leaves out, sorted: VOICES, COLOUR, MOTION.
    RESET (top left) puts them all back to neutral, the cross (top right)
    closes the panel. They only act on the chorus: dimmed while the big knob
    is at 0 (with a hint). */
class BoogieTrioEditor::SettingsPanel final : public juce::Component
{
public:
    SettingsPanel (BoogieTrioProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        setTitle ("More settings");
        for (int id = 0; id < BoogieTrioDsp::numKnobs; ++id)
        {
            const int row = id / 4;
            knobs.push_back (std::make_unique<gk::SmallKnob> (p.getKnobParameter (id), palette, p.getConfig().knobs[(size_t) id].caption,
                                                              juce::Colour (rowColours[row])));
            addAndMakeVisible (*knobs.back());
        }
        reset = std::make_unique<PanelButton> (palette, "RESET", gk::tr ("Remet tous les potards de ce panneau au neutre", "Every knob of this panel back to neutral"), false);
        reset->onClick = [this] { resetKnobs(); };
        addAndMakeVisible (*reset);
        close = std::make_unique<PanelButton> (palette, "Close", gk::tr ("Fermer", "Close"), true);
        close->onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (*close);
        sync = std::make_unique<SyncChip> (p.getRateSyncParameter(), palette);
        addAndMakeVisible (*sync);
    }

    std::function<void()> onClose;

    /** Every MORE knob to its default (neutral), as complete gestures. */
    void resetKnobs()
    {
        for (int id = 0; id < BoogieTrioDsp::numKnobs; ++id)
        {
            auto& param = proc.getKnobParameter (id);
            param.beginChangeGesture();
            param.setValueNotifyingHost (param.getDefaultValue());
            param.endChangeGesture();
        }
    }

    void setDimmed (bool shouldDim)
    {
        if (shouldDim == dimmed)
            return;
        dimmed = shouldDim;
        for (auto& k : knobs)
            k->setAlpha (dimmed ? 0.4f : 1.0f);
        repaint();
    }
    bool isDimmed() const noexcept { return dimmed; }

    void resized() override
    {
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (30);
        const int slotW = area.getWidth() / 4;
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->setBounds (juce::Rectangle<int> (area.getX() + (int) (i % 4) * slotW, area.getY() + (int) (i / 4) * rowH + 14, slotW, rowH - 14)
                                     .withSizeKeepingCentre (64, 68));
        reset->setBounds (12, 6, 54, 18);
        close->setBounds (getWidth() - 36, 3, 26, 24);
        sync->setBounds (area.getRight() - 6 - 92, area.getY() - 1, 92, 14);
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey && onClose)
        {
            onClose();
            return true;
        }
        return false;
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (2.0f, 4.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (palette (violet).darker (0.9f), b.getCentreX(), b.getY(), palette (palette.backgroundEdge), b.getCentreX(),
                                                 b.getBottom(), false));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (palette (orange).withAlpha (0.8f));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, 2.0f);
        g.setColour (palette (cream).withAlpha (0.85f));
        g.setFont (gk::GrooveFonts::font (12.0f).withExtraKerningFactor (0.2f));
        if (dimmed)
        {
            // at 0 the effect is off: these only shape the chorus
            g.drawText ("MORE", b.withHeight (19.0f).translated (0.0f, 1.0f), juce::Justification::centred);
            g.setColour (palette (orange).withAlpha (0.9f));
            g.setFont (gk::GrooveFonts::font (8.0f).withExtraKerningFactor (0.08f));
            g.drawText (gk::tr ("MONTE LE GROS POTARD POUR LES ENTENDRE", "TURN THE BIG KNOB UP TO HEAR THESE"), b.withTrimmedTop (18.0f).withHeight (10.0f), juce::Justification::centred);
        }
        else
            g.drawText ("MORE", b.withHeight (28.0f), juce::Justification::centred);
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (30);
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.14f));
        const char* captions[] { "VOICES", "COLOUR", "MOTION" };
        for (int row = 0; row < 3; ++row)
        {
            const auto r = juce::Rectangle<int> (area.getX() + 6, area.getY() + row * rowH, area.getWidth() - 12, 12).toFloat();
            g.setColour (palette (juce::Colour (rowColours[row])).withAlpha (0.95f));
            g.drawText (captions[row], r, juce::Justification::centredLeft);
            g.setColour (palette (cream).withAlpha (0.25f));
            g.fillRect (r.getX(), r.getBottom() + 1.0f, r.getWidth(), 1.0f);
        }
    }

private:
    static constexpr int rowH = 88;
    static constexpr juce::uint32 rowColours[3] { 0xff9a78e6, 0xfff29a38, 0xffe8508a }; // the three voices (violet lifted for the dark panel)
    BoogieTrioProcessor& proc;
    const gk::Palette& palette;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    std::unique_ptr<PanelButton> reset, close;
    std::unique_ptr<SyncChip> sync;
    bool dimmed = false;
};

BoogieTrioEditor::BoogieTrioEditor (BoogieTrioProcessor& p)
    : OneKnobEditor (p, makePalette(), BT_PRODUCT_NAME,
                     [&p] (gk::AudioFeatures&, const gk::Palette& palette) { return std::make_unique<VelvetMascot> (p, palette); }),
      btProc (p)
{
    // The trio needs the full width of the mascot band
    getMascot().setBounds (10, 58, 400, 172);
    // "⋯" bottom right, its panel over Velvet and the knob; a click anywhere
    // else (the backdrop) closes it
    backdrop = std::make_unique<Backdrop>();
    addToCanvas (*backdrop, { 0, 0, getBaseWidth(), getBaseHeight() });
    backdrop->setVisible (false);
    backdrop->onClick = [this] { setPanelOpen (false); };
    panel = std::make_unique<SettingsPanel> (p, getPalette());
    addToCanvas (*panel, { 14, 56, 392, 310 });
    panel->setVisible (false);
    panel->onClose = [this] { setPanelOpen (false); };
    more = std::make_unique<MoreButton> (getPalette());
    addToCanvas (*more, { 362, 418, 46, 26 });
    more->onClick = [this] { setPanelOpen (more->getToggleState()); };
    editorTick (0.0);
}

BoogieTrioEditor::~BoogieTrioEditor() = default;

void BoogieTrioEditor::setPanelOpen (bool open)
{
    more->setToggleState (open, juce::dontSendNotification);
    backdrop->setVisible (open);
    panel->setVisible (open);
    if (open)
        panel->grabKeyboardFocus();
}

bool BoogieTrioEditor::isPanelOpen() const noexcept
{
    return panel->isVisible();
}

void BoogieTrioEditor::editorTick (double)
{
    // the panel's knobs only shape the chorus: nothing to hear at 0
    panel->setDimmed (btProc.getAmountParameter().getValue() < 0.005f);
}

bool BoogieTrioEditor::arePanelKnobsDimmed() const noexcept
{
    return panel->isDimmed();
}

void BoogieTrioEditor::resetPanelKnobs()
{
    panel->resetKnobs();
}

void BoogieTrioEditor::clickOutsidePanel()
{
    if (backdrop->onClick)
        backdrop->onClick();
}
} // namespace bt
