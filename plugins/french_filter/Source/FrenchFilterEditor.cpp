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

/** DROP: a momentary pill (presses the "drop" switch: the processor arms or
    cancels and sets it back off). Blinks on the beat while armed, with the
    beats left. */
class FrenchFilterEditor::DropButton final : public juce::Button
{
public:
    DropButton (FrenchFilterProcessor& p, const gk::Palette& pal) : juce::Button ("DROP"), proc (p), palette (pal)
    {
        setTitle ("Drop");
        setWantsKeyboardFocus (true);
        setTooltip (gk::tr ("DROP : ram\xc3\xa8ne le potard au centre pile sur le prochain temps, la prochaine mesure ou les 2 prochaines mesures "
                            "(DROP AT). Rappuie avant pour annuler. Transport arr\xc3\xaat\xc3\xa9 : tout de suite.",
                            "DROP: brings the knob back to the centre right on the next beat, bar or 2 bars (DROP AT). "
                            "Press again before to cancel. Transport stopped: at once."));
    }

    void update (bool nowArmed, float beatsLeft, bool offCentre)
    {
        const float phase = (float) gk::dspmath::frac (beatsLeft);
        const bool blinkOn = ! nowArmed || beatsLeft <= 0.0f || phase > 0.5f || phase < 1.0e-3f; // lit in the first half of each beat
        const auto text = dropLabel (nowArmed, beatsLeft);
        if (nowArmed != armed || blinkOn != lit || text != label || offCentre != active)
        {
            armed = nowArmed;
            lit = blinkOn;
            label = text;
            active = offCentre;
            repaint();
        }
    }

    void clicked() override
    {
        auto& drop = proc.getDropParameter();
        drop.beginChangeGesture();
        drop.setValueNotifyingHost (1.0f);
        drop.endChangeGesture();
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.5f).translated (0.0f, down ? 1.0f : 0.0f);
        const float rad = r.getHeight() * 0.5f;
        const auto hot = palette (palette.beret);
        const bool filled = armed && lit;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (1.5f, 2.5f), rad);
        g.setColour (filled ? hot : palette (palette.outline).withAlpha (0.85f));
        g.fillRoundedRectangle (r, rad);
        const float alpha = armed ? 1.0f : (active ? (over ? 1.0f : 0.8f) : 0.4f);
        g.setColour (filled ? palette (palette.outline) : hot.withAlpha (alpha));
        g.drawRoundedRectangle (r.reduced (0.75f), rad, filled ? 2.0f : 1.5f);
        g.setFont (gk::GrooveFonts::font (12.5f).withExtraKerningFactor (0.06f));
        g.setColour (filled ? palette (palette.outline) : palette (palette.text).withAlpha (armed ? 1.0f : alpha * 0.9f));
        g.drawText (label, r, juce::Justification::centred);
        if (hasKeyboardFocus (false))
        {
            g.setColour (palette (palette.text).withAlpha (0.6f));
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), rad + 1.0f, 1.0f);
        }
    }

private:
    FrenchFilterProcessor& proc;
    const gk::Palette& palette;
    juce::String label { "DROP" };
    bool armed = false, lit = true, active = true;
};

/** While a DROP is armed: where the knob will land (the centre, at the top
    of the ring) blinks, with a faint arc from the knob's position. Drawn
    over the big knob, never takes the mouse. */
class FrenchFilterEditor::LandingMarker final : public juce::Component
{
public:
    explicit LandingMarker (const gk::Palette& p) : palette (p)
    {
        setInterceptsMouseClicks (false, false);
        setAccessible (false);
    }
    void update (bool nowArmed, float blink, float knobValue)
    {
        if (nowArmed != armed || std::abs (blink - glow) > 0.02f || std::abs (knobValue - value) > 0.001f)
        {
            armed = nowArmed;
            glow = blink;
            value = knobValue;
            repaint();
        }
    }
    void paint (juce::Graphics& g) override
    {
        if (! armed)
            return;
        // same geometry as gk::BigKnob (ring centre line: outer - 23 px)
        const auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float outer = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const float ring = outer - 23.0f;
        const float a0 = gk::BigKnob::startAngle + value * (gk::BigKnob::endAngle - gk::BigKnob::startAngle);
        const auto hot = palette (palette.beret);

        juce::Path arc;
        arc.addCentredArc (c.x, c.y, ring + 11.0f, ring + 11.0f, 0.0f, juce::jmin (a0, 0.0f), juce::jmax (a0, 0.0f), true);
        juce::Path dashed;
        const float dashes[] { 4.0f, 5.0f };
        juce::PathStrokeType (2.0f).createDashedStroke (dashed, arc, dashes, 2);
        g.setColour (hot.withAlpha (0.35f + 0.4f * glow));
        g.fillPath (dashed);

        // the landing point: a triangle pointing at the ring's top
        const float tip = c.y - ring - 9.0f;
        juce::Path tri;
        tri.addTriangle (c.x - 8.0f, tip - 11.0f, c.x + 8.0f, tip - 11.0f, c.x, tip);
        g.setColour (palette (palette.outline));
        g.strokePath (tri, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (hot.interpolatedWith (palette (palette.text), 0.5f * glow));
        g.fillPath (tri);
    }

private:
    const gk::Palette& palette;
    bool armed = false;
    float glow = 0.0f, value = 0.5f;
};

juce::String FrenchFilterEditor::dropLabel (bool armed, float beatsLeft)
{
    if (! armed || beatsLeft <= 0.0f)
        return "DROP";
    return "DROP " + juce::String (juce::jmax (1, (int) std::ceil (beatsLeft - 1.0e-3f)));
}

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

    // DROP and DROP AT, under TAIL (left of the knob)
    dropButton = std::make_unique<DropButton> (p, getPalette());
    addToCanvas (*dropButton, { 8, 329, 68, 24 });
    dropAt = std::make_unique<gk::ChoiceSelector> (p.getDropAtParameter(), "DROP AT", getPalette().beret, getPalette());
    dropAt->setDisplayNames ({ "BEAT", "BAR", "2 BARS" });
    dropAt->setTooltip (gk::tr ("OÃ¹ tombe le DROP : le prochain temps, la prochaine mesure ou les 2 prochaines mesures",
                                "Where DROP lands: the next beat, the next bar or the next 2 bars"));
    addToCanvas (*dropAt, { 6, 360, 72, 36 });
    landing = std::make_unique<LandingMarker> (getPalette());
    addToCanvas (*landing, getKnob().getBounds());
    seenDropCount = p.getDropCount();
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

void FrenchFilterEditor::editorTick (double dt)
{
    // DROP: countdown / blink, landing point, and the mascot's drop
    {
        const bool armed = ffProc.isDropArmed();
        const float left = ffProc.getDropBeatsLeft();
        const float value = ffProc.getAmountParameter().getValue();
        const bool offCentre = ! juce::exactlyEqual (ffProc.macroFor (value), 0.0f);
        if (armed != (shownArmed == 1) || shownArmed < 0 || dropLimiter.due (dt))
        {
            shownArmed = armed ? 1 : 0;
            dropButton->update (armed, left, offCentre || armed);
            const float blink = armed ? 0.5f + 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) gk::dspmath::frac (left)) : 0.0f;
            landing->update (armed, blink, getKnob().getValue());
        }
        const int count = ffProc.getDropCount();
        if (count != seenDropCount)
        {
            seenDropCount = count;
            if (! ffProc.getBypassParameterObject().get())
                getMascot().triggerDrop();
        }
    }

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
