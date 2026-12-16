#include "CrackleEditor.h"
#include "HissMascot.h"

namespace crackle
{
namespace
{
const juce::Colour lilac (0xffa78bfa), ink (0xff1f1b24), paper (0xfff4ede1), warmGrey (0xff8a8178);
}

gk::Palette CrackleEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff2a2630); // ink, lifted a little
    p.backgroundEdge = ink;
    p.surface = juce::Colour (0xff38333f);
    p.outline = juce::Colour (0xff141218);
    p.text = paper;
    p.accent = lilac;
    p.beret = lilac; // power button
    p.track = juce::Colours::white.withAlpha (0.12f);
    p.pointer = ink;
    p.plaque = paper;
    p.arcStops = { warmGrey, lilac };
    p.knobBands = { ink };
    p.knobRings = { ink, lilac.darker (0.3f), ink, warmGrey, ink };
    p.knobRim = lilac;
    p.pulse = lilac;
    p.arrowLeft = warmGrey;
    p.arrowRight = lilac;
    p.frameLeft = warmGrey;
    p.frameRight = lilac;
    p.lowLabel = warmGrey; // CLEAN
    p.highLabel = lilac;   // GRAIN
    return p;
}

/** The saturation TYPE: a row of segments (click one; arrows, space). */
class CrackleEditor::Segments final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Segments (juce::AudioParameterChoice& p, const gk::Palette& pal, juce::String captionText, juce::StringArray segmentLabels)
        : param (p), palette (pal), caption (std::move (captionText)), labels (std::move (segmentLabels)),
          attachment (p, [this] (float) { repaint(); }, nullptr)
    {
        setTitle (caption);
        setTooltip (gk::tr ("Type de saturation : TUBE (lampe), TRANSFORMER (XFMR, transfo), SPEAKER (haut-parleur), TAPE (bande), FOLD (repli), HARD (\xc3\xa9" "cr\xc3\xaatage dur). FOCUS : la bande de fr\xc3\xa9quences satur\xc3\xa9" "e",
                            "Saturation type: TUBE, TRANSFORMER (XFMR), SPEAKER, TAPE, FOLD, HARD (FOCUS: the band that is saturated)"));
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.12f));
        g.setColour (palette (lilac).withAlpha (0.85f));
        g.drawText (caption, b.removeFromTop (13.0f), juce::Justification::centred);
        const auto r = b.withSizeKeepingCentre (b.getWidth(), 22.0f).reduced (1.5f);
        g.setColour (palette (palette.outline));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        const int n = labels.size(), on = param.getIndex();
        const float w = (r.getWidth() - 4.0f) / (float) n;
        g.setFont (gk::GrooveFonts::font (8.5f).withExtraKerningFactor (0.02f));
        for (int i = 0; i < n; ++i)
        {
            const auto seg = juce::Rectangle<float> (r.getX() + 2.0f + w * (float) i, r.getY() + 2.0f, w, r.getHeight() - 4.0f);
            if (i == on)
            {
                g.setColour (palette (lilac));
                g.fillRoundedRectangle (seg, seg.getHeight() * 0.5f);
            }
            g.setColour (palette (i == on ? ink : paper).withAlpha (i == on ? 1.0f : 0.6f));
            g.drawText (labels[i], seg, juce::Justification::centred);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (contains (e.getPosition()))
            choose ((int) (e.position.x / (float) getWidth() * (float) labels.size()));
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const int i = param.getIndex();
        if (k == juce::KeyPress::leftKey)
            choose (i - 1);
        else if (k == juce::KeyPress::rightKey || k == juce::KeyPress::spaceKey)
            choose ((i + 1) % labels.size());
        else
            return false;
        return true;
    }

private:
    void choose (int i) { attachment.setValueAsCompleteGesture ((float) juce::jlimit (0, labels.size() - 1, i)); }
    juce::AudioParameterChoice& param;
    const gk::Palette& palette;
    juce::String caption;
    juce::StringArray labels;
    juce::ParameterAttachment attachment;
};

/** AUTO: lit while the knob follows GRAIN; click to give it back to GRAIN. */
class CrackleEditor::AutoLight final : public juce::Component, public juce::SettableTooltipClient
{
public:
    AutoLight (juce::AudioParameterBool& p, const gk::Palette& pal) : param (p), palette (pal), attachment (p, [this] (float) { repaint(); }, nullptr)
    {
        setTooltip (gk::tr ("AUTO : cet effet suit GRAIN. Tourne son potard pour le r\xc3\xa9gler toi-m\xc3\xaame ; clique ici pour le rendre \xc3\xa0 GRAIN",
                            "AUTO: this effect follows GRAIN. Move its knob to set it yourself; click here to give it back to GRAIN"));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }
    /** The pill's size inside its (larger, easier to hit) bounds. */
    static constexpr float pillWidth = 24.0f, pillHeight = 11.0f;

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (pillWidth, pillHeight).reduced (0.5f);
        const bool on = param.get();
        g.setColour (palette (on ? lilac : palette.outline));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (palette (on ? ink : warmGrey));
        g.setFont (gk::GrooveFonts::font (7.5f).withExtraKerningFactor (0.08f));
        g.drawText ("AUTO", r, juce::Justification::centred);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (contains (e.getPosition()))
            attachment.setValueAsCompleteGesture (param.get() ? 0.0f : 1.0f);
    }

private:
    juce::AudioParameterBool& param;
    const gk::Palette& palette;
    juce::ParameterAttachment attachment;
};

/** "⋯": opens / closes the settings panel. */
class CrackleEditor::MoreButton final : public juce::Button
{
public:
    explicit MoreButton (const gk::Palette& p) : juce::Button ("Settings"), palette (p)
    {
        setClickingTogglesState (true);
        setTooltip (gk::tr ("Tous les effets, rang\xc3\xa9s : bande, vinyle, radio, saturation, num\xc3\xa9rique",
                            "Every effect, sorted: tape, vinyl, radio, saturation, digital"));
        setWantsKeyboardFocus (true);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (palette (getToggleState() ? lilac : palette.surface).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        g.setColour (palette (getToggleState() ? ink : paper));
        for (int i = -1; i <= 1; ++i)
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (b.getCentre().translated (7.0f * (float) i, 0.0f)));
    }

private:
    const gk::Palette& palette;
};

/** A pill button of the panel (NOISE ONLY: a toggle, lit while on; NEW DUST). */
class CrackleEditor::PillButton final : public juce::Button
{
public:
    PillButton (const gk::Palette& p, const juce::String& label, const juce::String& tip, bool toggle) : juce::Button (label), palette (p)
    {
        setClickingTogglesState (toggle);
        setTooltip (tip);
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool lit = getToggleState() || down;
        g.setColour (palette (lit ? lilac : palette.outline).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (lilac).withAlpha (0.8f));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
        g.setColour (palette (lit ? ink : paper));
        g.setFont (gk::GrooveFonts::font (8.5f).withExtraKerningFactor (0.1f));
        g.drawText (getName(), b, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
};

/** Every setting, sorted by kind of effect, over Hiss and GRAIN. */
class CrackleEditor::SettingsPanel final : public juce::Component
{
public:
    SettingsPanel (CrackleProcessor& p, const gk::Palette& pal) : palette (pal)
    {
        setTitle ("Effect settings");
        // groups: caption, then its knobs (one row each line of the table below)
        groups = { { "TAPE", { CrackleDsp::wowKnob, CrackleDsp::flutterKnob, CrackleDsp::hissKnob, CrackleDsp::dropoutKnob }, 0, 0 },
                   { "VINYL", { CrackleDsp::vinylKnob, CrackleDsp::noiseKnob }, 1, 0 },
                   { "RADIO", { CrackleDsp::bandKnob, CrackleDsp::radioKnob }, 1, 2 },
                   { "SATURATION", { CrackleDsp::saturationKnob, CrackleDsp::focusLowKnob, CrackleDsp::focusHighKnob }, 2, 0 },
                   { "DIGITAL", { CrackleDsp::crushKnob }, 2, 3 } };
        for (auto& gr : groups)
            for (int k : gr.knobs)
            {
                knobs.push_back (std::make_unique<gk::SmallKnob> (p.getKnobParameter (k), palette, p.getConfig().knobs[(size_t) k].caption,
                                                                  palette.arcColour (0.5f + 0.25f * (float) gr.row)));
                addAndMakeVisible (*knobs.back());
                knobOf.push_back (k);
                if (CrackleProcessor::isEffectKnob (k))
                {
                    lights.push_back (std::make_unique<AutoLight> (p.getAutoParameter (k), palette));
                    addAndMakeVisible (*lights.back());
                    lightOf.push_back (k);
                }
            }
        noiseOnly = std::make_unique<PillButton> (palette, gk::tr ("\xc3\x89" "COUTE : BRUIT SEUL", "LISTEN: NOISE ONLY"),
                                                  gk::tr ("Bruit seul : \xc3\xa9" "coute uniquement le souffle, le vinyle et les parasites radio ajout\xc3\xa9s (pas sauvegard\xc3\xa9)",
                                                          "Noise only: hear just the hiss, vinyl and radio static being added (not saved)"),
                                                  true);
        noiseOnly->setToggleState (p.getCrackleDsp().isNoiseOnly(), juce::dontSendNotification);
        noiseOnly->onClick = [&p, this] { p.getCrackleDsp().setNoiseOnly (noiseOnly->getToggleState()); };
        addAndMakeVisible (*noiseOnly);
        newDust = std::make_unique<PillButton> (palette, "NEW DUST",
                                                gk::tr ("NEW DUST : un autre tirage de craquements, de souffle et de d\xc3\xa9" "crochages (sauvegard\xc3\xa9 avec la session)",
                                                        "New dust: another pattern of crackles, hiss and dropouts (saved with the session)"),
                                                false);
        newDust->onClick = [&p] { p.newDust(); };
        addAndMakeVisible (*newDust);
        type = std::make_unique<Segments> (p.getTypeParameter(), palette, "SATURATION TYPE",
                                           juce::StringArray { "TUBE", "XFMR", "SPEAKER", "TAPE", "FOLD", "HARD" });
        addAndMakeVisible (*type);
    }

    void resized() override
    {
        // three rows of four slots (each group from its column), then TYPE
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (30);
        const int slotW = area.getWidth() / 4, rowH = 84;
        size_t ki = 0, li = 0;
        for (auto& gr : groups)
            for (size_t j = 0; j < gr.knobs.size(); ++j, ++ki)
            {
                const auto slot = juce::Rectangle<int> (area.getX() + (gr.column + (int) j) * slotW, area.getY() + gr.row * rowH + 14, slotW, rowH - 14);
                knobs[ki]->setBounds (slot.withSizeKeepingCentre (64, 68));
                // (the pill is 24 x 11, its hit area 32 x 19)
                if (li < lightOf.size() && lightOf[li] == gr.knobs[j])
                    lights[li++]->setBounds (slot.getRight() - 30, slot.getY() - 6, 32, 19);
            }
        type->setBounds (area.getX(), area.getY() + 3 * rowH + 6, area.getWidth(), 38);
        const int buttonsY = area.getY() + 3 * rowH + 46;
        noiseOnly->setBounds (area.getX() + 4, buttonsY, 150, 22);
        newDust->setBounds (area.getRight() - 4 - 110, buttonsY, 110, 22);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (2.0f, 4.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (palette (juce::Colour (0xff3a3346)), b.getCentreX(), b.getY(), palette (ink), b.getCentreX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (palette (lilac).withAlpha (0.8f));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, 2.0f);
        g.setColour (palette (paper).withAlpha (0.85f));
        g.setFont (gk::GrooveFonts::font (12.0f).withExtraKerningFactor (0.2f));
        g.drawText ("EFFECTS", b.withHeight (28.0f), juce::Justification::centred);
        // each group's caption over its knobs, a thin line under it
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (30);
        const int slotW = area.getWidth() / 4, rowH = 84;
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.14f));
        for (auto& gr : groups)
        {
            const auto r = juce::Rectangle<int> (area.getX() + gr.column * slotW + 6, area.getY() + gr.row * rowH, (int) gr.knobs.size() * slotW - 12, 12).toFloat();
            g.setColour (palette (lilac).withAlpha (0.9f));
            g.drawText (gr.caption, r, juce::Justification::centredLeft);
            g.setColour (palette (warmGrey).withAlpha (0.4f));
            g.fillRect (r.getX(), r.getBottom() + 1.0f, r.getWidth(), 1.0f);
        }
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
    std::vector<int> knobOf, lightOf;
    std::vector<std::unique_ptr<AutoLight>> lights;
    std::unique_ptr<Segments> type;
public:
    std::unique_ptr<PillButton> noiseOnly, newDust;
};

/** AGE: a pill under MIX (the mirror of "⋯"); a click opens its menu. Lit
    while on: "AGE 16" (the sound gets older over 16 bars), "CLEAN 16" (cleaner). */
class CrackleEditor::AgeButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    AgeButton (juce::AudioParameterChoice& p, const gk::Palette& pal) : param (p), palette (pal), attachment (p, [this] (float) { repaint(); }, nullptr)
    {
        setTitle ("Age");
        setTooltip (gk::tr ("AGE : le son vieillit avec le morceau. Lecture en cours, GRAIN monte de 0 \xc3\xa0 ta valeur sur 8 \xc3\xa0 64 mesures depuis le d\xc3\xa9" "but du morceau "
                            "(CLEAN : de ta valeur \xc3\xa0 0). Arr\xc3\xaat\xc3\xa9 : GRAIN est ta valeur",
                            "AGE: the sound gets old with the song. While playing, GRAIN rises from 0 to your value over 8 to 64 bars from the start of the song "
                            "(CLEAN: from your value down to 0). Stopped: GRAIN is your value"));
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }

    static juce::String labelFor (int index)
    {
        if (index <= 0)
            return "AGE OFF";
        static const char* bars[] { "8", "16", "32", "64" };
        return juce::String (index <= 4 ? "AGE " : "CLEAN ") + bars[(index - 1) % 4];
    }
    juce::String getLabel() const { return labelFor (param.getIndex()); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = param.getIndex() > 0;
        g.setColour (palette (on ? lilac : palette.surface).withMultipliedBrightness (isMouseOver() ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        g.setColour (palette (on ? ink : paper).withAlpha (on ? 1.0f : 0.75f));
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.1f));
        g.drawText (getLabel(), b, juce::Justification::centred);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (contains (e.getPosition()))
            showMenu();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey)
            showMenu();
        else
            return false;
        return true;
    }

private:
    void showMenu()
    {
        juce::PopupMenu m;
        const int on = param.getIndex();
        auto item = [&] (int index, const juce::String& text)
        {
            m.addItem (juce::PopupMenu::Item (text).setTicked (index == on).setAction ([safe = juce::Component::SafePointer<AgeButton> (this), index]
                                                                                       {
                                                                                           if (safe != nullptr)
                                                                                               safe->attachment.setValueAsCompleteGesture ((float) index);
                                                                                       }));
        };
        item (0, gk::tr ("D\xc3\xa9sactiv\xc3\xa9 (GRAIN = ta valeur)", "Off (GRAIN = your value)"));
        static const char* bars[] { "8", "16", "32", "64" };
        m.addSectionHeader (gk::tr ("VIEILLIT : de propre \xc3\xa0 ta valeur", "GETS OLDER: from clean to your value"));
        for (int i = 0; i < 4; ++i)
            item (1 + i, gk::tr ("Sur ", "Over ") + bars[i] + gk::tr (" mesures", " bars"));
        m.addSectionHeader (gk::tr ("CLEAN : de ta valeur \xc3\xa0 propre", "CLEAN: from your value to clean"));
        for (int i = 0; i < 4; ++i)
            item (5 + i, gk::tr ("Sur ", "Over ") + bars[i] + gk::tr (" mesures", " bars"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()));
    }

    juce::AudioParameterChoice& param;
    const gk::Palette& palette;
    juce::ParameterAttachment attachment;
};

/** Over GRAIN while AGE plays: the GRAIN being heard, a thin paper line along
    the ring from 0 and a dot where it is (the knob's own arc stays the target). */
class CrackleEditor::AgedMark final : public juce::Component
{
public:
    explicit AgedMark (const gk::Palette& pal) : palette (pal) { setInterceptsMouseClicks (false, false); }
    void setValue (float v)
    {
        if (std::abs (v - value) < 0.002f && (v < 0.0f) == (value < 0.0f))
            return;
        value = v;
        repaint();
    }
    float getValue() const noexcept { return value; }

    void paint (juce::Graphics& g) override
    {
        if (value < 0.0f)
            return;
        // (BigKnob's geometry: the ring's centre line, -135..+135 degrees)
        const auto b = getLocalBounds().toFloat();
        const auto c = b.getCentre();
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f - 23.0f;
        const float a0 = gk::BigKnob::startAngle, a = a0 + juce::jlimit (0.0f, 1.0f, value) * (gk::BigKnob::endAngle - a0);
        if (a > a0 + 0.01f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a, true);
            g.setColour (palette (ink).withAlpha (0.5f));
            g.strokePath (arc, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (palette (paper).withAlpha (0.95f));
            g.strokePath (arc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const auto dot = c.getPointOnCircumference (r, a);
        g.setColour (palette (ink));
        g.fillEllipse (juce::Rectangle<float> (13.0f, 13.0f).withCentre (dot));
        g.setColour (palette (paper));
        g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (dot));
    }

private:
    const gk::Palette& palette;
    float value = -1.0f;
};

namespace
{
/** GRAIN's face (no stripes, no rings: those are the other plugins'): an
    ordered-dither gradient, lilac in the middle dissolving into ink at the
    rim, 40 pixels across (Alan kept the fine one: it does not coarsen with the
    knob). The knob's cap stays on top. */
juce::Image makePixelFace()
{
    constexpr int N = 40;
    // 4 x 4 Bayer matrix: the threshold each pixel needs to light up
    static constexpr int bayer[4][4] { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    juce::Image px (juce::Image::ARGB, N, N, true);
    {
        juce::Image::BitmapData d (px, juce::Image::BitmapData::writeOnly);
        const float c = 0.5f * (float) (N - 1);
        const juce::Colour light = lilac.brighter (0.15f), mid = lilac.darker (0.35f), deep = ink.brighter (0.05f);
        for (int y = 0; y < N; ++y)
            for (int x = 0; x < N; ++x)
            {
                // brightness: 1 in the middle, 0 at the rim, a little off-centre (a light from the top left)
                const float dx = ((float) x - c * 0.85f) / c, dy = ((float) y - c * 0.8f) / c;
                const float b = juce::jlimit (0.0f, 1.0f, 1.0f - 0.75f * std::sqrt (dx * dx + dy * dy));
                // three tones, each band dithered into the next
                const float t = (float) bayer[y & 3][x & 3] / 16.0f;
                const float level = b * 2.0f; // 0..2: deep -> mid -> light
                const int base = (int) level;
                const bool up = (level - (float) base) > t;
                const int tone = juce::jmin (2, base + (up ? 1 : 0));
                d.setPixelColour (x, y, tone == 2 ? light : tone == 1 ? mid : deep);
            }
    }
    return px;
}

/** (the 40 x 40 face never changes: built once, not at every knob repaint) */
void paintPixelFace (juce::Graphics& g, juce::Rectangle<float> body, float, float)
{
    static const juce::Image px = makePixelFace();
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.setOpacity (1.0f); // (drawImage takes the current colour's alpha: the knob's shadow left it at 35 %)
    g.drawImage (px, body, juce::RectanglePlacement::stretchToFit);
}
} // namespace

CrackleEditor::CrackleEditor (CrackleProcessor& p)
    : OneKnobEditor (p, makePalette(), "Crackle",
                     [&p] (gk::AudioFeatures&, const gk::Palette& palette) { return std::make_unique<HissMascot> (p, palette); })
{
    getMascot().setBounds (110, 54, 200, 180); // Hiss above GRAIN
    // GRAIN: a pixel cassette for a face, the knob's cap on top (Alan: "keep the big knob on it")
    getKnob().setBodyPainter (paintPixelFace);
    // MIX left of GRAIN, VOL right (Pew Pew's places)
    const std::pair<int, juce::Rectangle<int>> front[] { { CrackleDsp::mixKnob, { 10, 296, 64, 68 } }, { CrackleDsp::levelKnob, { 346, 296, 64, 68 } } };
    for (const auto& [k, r] : front)
    {
        frontKnobs.push_back (std::make_unique<gk::SmallKnob> (p.getKnobParameter (k), getPalette(), p.getConfig().knobs[(size_t) k].caption,
                                                               getPalette().arcColour (k == CrackleDsp::mixKnob ? 0.0f : 1.0f)));
        addToCanvas (*frontKnobs.back(), r);
    }
    panel = std::make_unique<SettingsPanel> (p, getPalette());
    addToCanvas (*panel, { 14, 56, 392, 360 });
    panel->setVisible (false);
    more = std::make_unique<MoreButton> (getPalette());
    addToCanvas (*more, { 362, 418, 46, 26 });
    more->onClick = [this] { panel->setVisible (more->getToggleState()); };
    // AGE under MIX, the mirror of "⋯"; the GRAIN heard drawn over the knob
    age = std::make_unique<AgeButton> (p.getAgeParameter(), getPalette());
    addToCanvas (*age, { 10, 418, 78, 26 });
    agedMark = std::make_unique<AgedMark> (getPalette());
    addToCanvas (*agedMark, getKnob().getBounds());
    panel->toFront (false); // (the panel covers the mark)

    // The preset bar's name opens our own (identical) menu: picking the current
    // preset again gives its settings back (the parameter would not change)
    for (auto* child : getPresetBar().getChildren())
        if (auto* b = dynamic_cast<juce::Button*> (child); b != nullptr && b->getName() == "Preset")
        {
            presetName = b;
            b->onClick = [this] { showPresetMenu(); };
        }
}

void CrackleEditor::showPresetMenu()
{
    auto& proc = static_cast<CrackleProcessor&> (processor);
    auto& param = proc.getPresetParameter();
    juce::PopupMenu m;
    for (int i = 0; i < param.choices.size(); ++i)
        m.addItem (juce::PopupMenu::Item (param.choices[i])
                       .setTicked (i == param.getIndex())
                       .setAction ([safe = juce::Component::SafePointer<CrackleEditor> (this), i]
                                   {
                                       if (safe != nullptr)
                                           static_cast<CrackleProcessor&> (safe->processor).choosePreset (i);
                                   }));
    auto options = juce::PopupMenu::Options();
    if (presetName != nullptr)
        options = options.withTargetComponent (presetName).withMinimumWidth (presetName->getWidth());
    m.showMenuAsync (options);
}

bool CrackleEditor::isNoiseOnlyShown() const noexcept
{
    return panel->noiseOnly->getToggleState();
}

void CrackleEditor::clickNoiseOnly()
{
    // (what a click does, synchronously)
    auto& b = *panel->noiseOnly;
    b.setToggleState (! b.getToggleState(), juce::dontSendNotification);
    if (b.onClick)
        b.onClick();
}

void CrackleEditor::clickNewDust()
{
    if (panel->newDust->onClick)
        panel->newDust->onClick();
}

CrackleEditor::~CrackleEditor()
{
    // NOISE ONLY is a listening aid: it never stays on once the window is closed
    static_cast<CrackleProcessor&> (processor).getCrackleDsp().setNoiseOnly (false);
}

void CrackleEditor::editorTick (double)
{
    // the GRAIN ring glows with the noise being added (its amount, steady)
    auto& proc = static_cast<CrackleProcessor&> (processor);
    getKnob().setPulse (juce::jlimit (0.0f, 1.0f, 0.7f * proc.getCrackleDsp().getTelemetry().noiseLevel.load (std::memory_order_relaxed)));
    refreshAgedMark();
}

void CrackleEditor::refreshAgedMark()
{
    // AGE: where GRAIN is on its way (only while it plays)
    auto& proc = static_cast<CrackleProcessor&> (processor);
    if (snapshotAged < 0.0f)
        agedMark->setValue (proc.isAging() ? proc.getFeatures().amount.load (std::memory_order_relaxed) : -1.0f);
}

juce::String CrackleEditor::getAgeLabel() const
{
    return age->getLabel();
}

float CrackleEditor::getShownAgedGrain() const noexcept
{
    return agedMark->getValue();
}

void CrackleEditor::showAgedGrainForSnapshot (float value)
{
    snapshotAged = value;
    agedMark->setValue (value);
}

void CrackleEditor::setPanelOpen (bool open)
{
    more->setToggleState (open, juce::dontSendNotification);
    panel->setVisible (open);
}
} // namespace crackle
