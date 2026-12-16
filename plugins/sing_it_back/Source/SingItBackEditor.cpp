#include "SingItBackEditor.h"
#include "SugarMascot.h"

namespace sib
{
namespace
{
    const juce::Colour orange (0xffff8a3d), teal (0xff1fb5a8), plum (0xff5b2a86), cream (0xfff3e9d2);

    /** Is there a TooltipWindow already (in `root` or on the desktop)? */
    bool hasTooltipWindow (juce::Component& root)
    {
        std::function<bool (juce::Component&)> find = [&find] (juce::Component& c)
        {
            if (dynamic_cast<juce::TooltipWindow*> (&c) != nullptr)
                return true;
            for (auto* child : c.getChildren())
                if (find (*child))
                    return true;
            return false;
        };
        for (int i = 0; i < juce::Desktop::getInstance().getNumComponents(); ++i)
            if (dynamic_cast<juce::TooltipWindow*> (juce::Desktop::getInstance().getComponent (i)) != nullptr)
                return true;
        return find (root);
    }

    juce::String keyName (int pc, bool letters) { return Harmony::noteName (pc, letters); }
} // namespace

//==============================================================================
/** The bottom bar: ◀ key ▶ | scale ▾ | SNAP | LISTEN | the note being sung.
    LISTEN hears the music for ~8 bars and sets the key and the scale. */
class SingItBackEditor::ScaleBar final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ScaleBar (SingItBackProcessor& p, const gk::Palette& pal)
        : proc (p), palette (pal),
          keyAttachment (p.getKeyParameter(), [this] (float) { repaint(); }, nullptr),
          scaleAttachment (p.getScaleParameter(), [this] (float) { repaint(); }, nullptr),
          snapAttachment (p.getSnapParameter(), [this] (float) { repaint(); }, nullptr),
          notationAttachment (p.getNotationParameter(), [this] (float) { repaint(); }, nullptr)
    {
        setTitle ("Scale");
        setTooltip (gk::tr ("KEY et SCALE : la tonalit\xc3\xa9 et la gamme du morceau (les notes de la foule), SNAP : la foule sur les notes de la gamme. "
                            "LISTEN : \xc3\xa9" "coute la musique pendant environ 8 mesures et r\xc3\xa8gle la tonalit\xc3\xa9 et la gamme (Major / Minor) ; reclique pour arr\xc3\xaa" "ter",
                            "KEY and SCALE of the song (the crowd's notes), SNAP: the crowd on the scale's notes. "
                            "LISTEN: hears the music for about 8 bars and sets the key and the scale (Major / Minor); click again to stop"));
        setWantsKeyboardFocus (true);
        keyAttachment.sendInitialUpdate();
        scaleAttachment.sendInitialUpdate();
        snapAttachment.sendInitialUpdate();
    }

    /** While listening: the ring repainted (~ at the editor's rate). */
    void tickListen()
    {
        const bool on = proc.isListening();
        const float pr = on ? proc.listenProgress() : -1.0f;
        if (on != shownListening || std::abs (pr - shownProgress) > 0.01f)
        {
            if (shownListening && ! on)
                repaint(); // (KEY and SCALE may have changed)
            shownListening = on;
            shownProgress = pr;
            repaint (zone (listenZone).toNearestInt().expanded (2));
        }
    }

    void setDegree (int pitchClass, float voiced)
    {
        if (pitchClass >= 0)
            shownDegree = pitchClass;
        if (pitchClass != lastDegree || std::abs (voiced - lastVoiced) > 0.02f)
        {
            lastDegree = pitchClass;
            lastVoiced = voiced;
            repaint (zone (degreeZone).toNearestInt().expanded (2));
        }
    }

    void resized() override
    {
        plaque = getLocalBounds().toFloat().reduced (6.0f, 4.0f);
    }

    void paint (juce::Graphics& g) override
    {
        // plaque: shadow, teal → orange → plum frame, cream inside (as the preset bars)
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (plaque.translated (2.0f, 4.0f), 9.0f);
        juce::ColourGradient frame (palette (teal), plaque.getX(), 0.0f, palette (plum), plaque.getRight(), 0.0f, false);
        frame.addColour (0.5, palette (orange));
        g.setGradientFill (frame);
        g.fillRoundedRectangle (plaque, 9.0f);
        const auto inner = plaque.reduced (5.0f, 4.0f);
        g.setColour (palette (palette.plaque));
        g.fillRoundedRectangle (inner, 5.0f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (plaque, 9.0f, 3.0f);
        g.drawRoundedRectangle (inner, 5.0f, 1.5f);

        const auto ink = palette (palette.outline);
        // key: ◀ name ▶
        for (int z : { keyDown, keyUp })
        {
            const auto r = value (z).reduced (5.0f, 7.0f);
            juce::Path tri;
            if (z == keyDown)
                tri.addTriangle (r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getCentreY());
            else
                tri.addTriangle (r.getX(), r.getY(), r.getX(), r.getBottom(), r.getRight(), r.getCentreY());
            g.setColour (palette (z == keyDown ? teal : orange).withMultipliedBrightness (hot == z ? 1.2f : 1.0f));
            g.fillPath (tri);
            g.setColour (ink);
            g.strokePath (tri, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (ink);
        g.setFont (gk::GrooveFonts::font (24.0f));
        g.drawFittedText (keyName (proc.getKeyParameter().getIndex(), letters()), value (keyZone).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        caption (g, "KEY", zone (keyDown).getUnion (zone (keyUp)));

        // scale ▾
        {
            caption (g, "SCALE", zone (scaleZone));
            g.setColour (ink.withAlpha (hot == scaleZone ? 1.0f : 0.9f));
            g.setFont (gk::GrooveFonts::font (18.0f));
            g.drawFittedText (proc.getScaleParameter().getCurrentChoiceName(), value (scaleZone).withTrimmedRight (14.0f).toNearestInt(),
                              juce::Justification::centred, 1, 0.75f);
            juce::Path tri;
            const float cx = zone (scaleZone).getRight() - 9.0f, cy = value (scaleZone).getCentreY() + 1.0f;
            tri.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
            g.setColour (palette (orange));
            g.fillPath (tri);
        }

        // SNAP: a pill, lit when on
        {
            const bool on = proc.getSnapParameter().get();
            caption (g, "SNAP", zone (snapZone));
            const auto r = value (snapZone).reduced (4.0f, 2.0f);
            g.setColour (palette (on ? teal : palette.surface).withMultipliedBrightness (hot == snapZone ? 1.15f : 1.0f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (ink);
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 2.0f);
            g.setColour (palette (on ? palette.outline : palette.text).withAlpha (on ? 1.0f : 0.6f));
            g.setFont (gk::GrooveFonts::font (14.0f).withExtraKerningFactor (0.08f));
            g.drawText (on ? "ON" : "OFF", r, juce::Justification::centred);
        }

        // LISTEN: an ear-like pair of arcs; listening, a ring that fills up
        {
            caption (g, "LISTEN", zone (listenZone));
            const auto r = value (listenZone).reduced (3.0f, 2.0f);
            const bool on = proc.isListening();
            g.setColour (palette (on ? orange : palette.surface).withMultipliedBrightness (hot == listenZone ? 1.15f : 1.0f));
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (ink);
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 2.0f);
            const auto c = r.getCentre();
            if (on)
            {
                juce::Path ring;
                const float rad = r.getHeight() * 0.32f;
                ring.addCentredArc (c.x, c.y, rad, rad, 0.0f, 0.0f, juce::MathConstants<float>::twoPi * juce::jmax (0.02f, proc.listenProgress()), true);
                g.strokePath (ring, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            else
                for (int k = 1; k <= 3; ++k)
                {
                    juce::Path wave;
                    const float rad = 3.0f * (float) k;
                    wave.addCentredArc (c.x - 5.0f, c.y, rad, rad, 0.0f, 0.35f * juce::MathConstants<float>::pi, 0.65f * juce::MathConstants<float>::pi, true);
                    g.strokePath (wave, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
        }

        // the note she is singing (dim between phrases)
        {
            caption (g, "NOTE", zone (degreeZone));
            const float a = 0.3f + 0.7f * lastVoiced;
            g.setColour (palette (plum).withAlpha (a));
            g.setFont (gk::GrooveFonts::font (23.0f));
            g.drawFittedText (shownDegree >= 0 ? keyName (shownDegree, letters()) : juce::String ("-"), value (degreeZone).toNearestInt(), juce::Justification::centred, 1,
                              0.8f);
        }

        // separators
        g.setColour (ink.withAlpha (0.25f));
        for (int z : { scaleZone, snapZone, listenZone, degreeZone })
            g.fillRect (zone (z).getX() - 1.0f, inner.getY() + 7.0f, 1.0f, inner.getHeight() - 14.0f);
        if (hasKeyboardFocus (false))
        {
            g.setColour (palette (palette.text).withAlpha (0.6f));
            g.drawRoundedRectangle (plaque.expanded (1.5f), 10.0f, 1.0f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHot (zoneAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHot (-1); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        switch (zoneAt (e.position))
        {
            case keyDown: stepKey (-1); break;
            case keyUp: stepKey (1); break;
            case keyZone: keyMenu(); break;
            case scaleZone: scaleMenu(); break;
            case snapZone: snapAttachment.setValueAsCompleteGesture (proc.getSnapParameter().get() ? 0.0f : 1.0f); break;
            case listenZone:
                if (proc.isListening())
                    proc.cancelListening();
                else
                    proc.startListening();
                repaint();
                break;
            default: break;
        }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (juce::exactlyEqual (w.deltaY, 0.0f))
            return;
        const int z = zoneAt (e.position), d = w.deltaY > 0.0f ? 1 : -1;
        if (z == scaleZone)
            scaleAttachment.setValueAsCompleteGesture ((float) ((proc.getScaleParameter().getIndex() - d + Harmony::numScales) % Harmony::numScales));
        else if (z <= keyUp)
            stepKey (d);
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::leftKey || k == juce::KeyPress::downKey)
            stepKey (-1);
        else if (k == juce::KeyPress::rightKey || k == juce::KeyPress::upKey)
            stepKey (1);
        else if (k == juce::KeyPress::returnKey)
            scaleMenu();
        else if (k == juce::KeyPress::spaceKey)
            snapAttachment.setValueAsCompleteGesture (proc.getSnapParameter().get() ? 0.0f : 1.0f);
        else
            return false;
        return true;
    }

private:
    enum Zone { keyDown, keyZone, keyUp, scaleZone, snapZone, listenZone, degreeZone, numZones };

    static constexpr float captionH = 14.0f;

    /** The caption above a zone's value: readable (11 px, dark ink). */
    void caption (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> z) const
    {
        g.setColour (palette (palette.outline).withAlpha (0.72f));
        g.setFont (gk::GrooveFonts::font (11.0f).withExtraKerningFactor (0.14f));
        g.drawText (text, z.withHeight (captionH), juce::Justification::centred);
    }
    juce::Rectangle<float> value (int z) const { return zone (z).withTrimmedTop (captionH - 1.0f); }

    juce::Rectangle<float> zone (int z) const
    {
        // widths of the zones across the plaque
        static const float widths[numZones] = { 30.0f, 62.0f, 30.0f, 112.0f, 62.0f, 50.0f, 0.0f };
        auto r = plaque.reduced (7.0f, 5.0f);
        for (int i = 0; i < z; ++i)
            r.removeFromLeft (widths[i]);
        return z == degreeZone ? r : r.removeFromLeft (widths[z]);
    }
    int zoneAt (juce::Point<float> p) const
    {
        for (int z = 0; z < numZones; ++z)
            if (zone (z).contains (p))
                return z;
        return -1;
    }
    void setHot (int z)
    {
        if (z == hot)
            return;
        hot = z;
        setMouseCursor (z >= 0 && z != degreeZone ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
    void stepKey (int d) { keyAttachment.setValueAsCompleteGesture ((float) ((proc.getKeyParameter().getIndex() + d + 12) % 12)); }
    void keyMenu()
    {
        juce::PopupMenu m;
        for (int i = 0; i < 12; ++i)
            m.addItem (juce::PopupMenu::Item (keyName (i, letters())).setTicked (i == proc.getKeyParameter().getIndex()).setAction ([this, i] {
                keyAttachment.setValueAsCompleteGesture ((float) i);
            }));
        // the note names: French solfège or letters
        m.addSeparator();
        const auto& names = proc.getNotationParameter().choices;
        for (int i = 0; i < names.size(); ++i)
            m.addItem (juce::PopupMenu::Item (names[i]).setTicked (i == proc.getNotationParameter().getIndex()).setAction ([this, i] {
                notationAttachment.setValueAsCompleteGesture ((float) i);
            }));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (zone (keyZone).toNearestInt())));
    }
    void scaleMenu()
    {
        juce::PopupMenu m;
        const auto& choices = proc.getScaleParameter().choices;
        for (int i = 0; i < choices.size(); ++i)
            m.addItem (juce::PopupMenu::Item (choices[i]).setTicked (i == proc.getScaleParameter().getIndex()).setAction ([this, i] {
                scaleAttachment.setValueAsCompleteGesture ((float) i);
            }));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (zone (scaleZone).toNearestInt())));
    }

    SingItBackProcessor& proc;
    const gk::Palette& palette;
    juce::ParameterAttachment keyAttachment, scaleAttachment, snapAttachment, notationAttachment;
    bool letters() const { return proc.getNotationParameter().getIndex() == 1; }
    juce::Rectangle<float> plaque;
    int hot = -1, lastDegree = -2, shownDegree = -1;
    float lastVoiced = 0.0f, shownProgress = -1.0f;
    bool shownListening = false;
};

//==============================================================================
/** "⋯": opens / closes the advanced panel. */
class SingItBackEditor::MoreButton final : public juce::Button
{
public:
    explicit MoreButton (const gk::Palette& p) : juce::Button ("More settings"), palette (p)
    {
        setClickingTogglesState (true);
        setTooltip (gk::tr ("Largeur, humanisation, trous de voix, salle", "Spread, humanize, dropouts, room"));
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

//==============================================================================
/** The advanced settings, over Sugar's stage: four small knobs and the room size. */
class SingItBackEditor::AdvancedPanel final : public juce::Component
{
public:
    AdvancedPanel (SingItBackProcessor& p, const gk::Palette& pal) : palette (pal)
    {
        const juce::RangedAudioParameter* params[] = { &p.getSpreadParameter(), &p.getHumanizeParameter(), &p.getDropoutsParameter(), &p.getRoomParameter() };
        const char* captions[] = { "SPREAD", "HUMAN", "DROPS", "ROOM" };
        const juce::Colour colours[] = { teal, orange, orange, plum.brighter (0.4f) };
        for (int i = 0; i < 4; ++i)
        {
            knobs.push_back (std::make_unique<gk::SmallKnob> (*const_cast<juce::RangedAudioParameter*> (params[i]), palette, captions[i], colours[i]));
            addAndMakeVisible (*knobs.back());
        }
        roomSize = std::make_unique<gk::ChoiceSelector> (p.getRoomSizeParameter(), "ROOM SIZE", plum.brighter (0.4f), palette);
        addAndMakeVisible (*roomSize);
        harmonyFrom = std::make_unique<gk::ChoiceSelector> (p.getHarmonySourceParameter(), "HARMONY FROM", teal, palette);
        harmonyFrom->setTooltip (gk::tr ("HARMONY FROM : Audio = la gamme, HARMONY et les parties ; MIDI = les notes que tu tiens sur une piste MIDI "
                                         "rout\xc3\xa9" "e vers le plug-in choisissent les notes de la foule (une chacune, \xc3\xa0 tour de r\xc3\xb4le ; rien de tenu : comme Audio)",
                                         "HARMONY FROM: Audio = the scale, HARMONY and the parts; MIDI = the notes you hold on a MIDI track "
                                         "routed to the plug-in choose the crowd's notes (one each, in turn; nothing held: as Audio)"));
        addAndMakeVisible (*harmonyFrom);
        setTitle ("Advanced settings");
    }

    void resized() override
    {
        auto b = getLocalBounds().reduced (10, 8);
        b.removeFromTop (24);
        auto row = b.removeFromTop (72);
        const int w = row.getWidth() / 4;
        for (auto& k : knobs)
            k->setBounds (row.removeFromLeft (w).withSizeKeepingCentre (64, 68));
        roomSize->setBounds (b.removeFromLeft (b.getWidth() / 2).withSizeKeepingCentre (110, 38));
        harmonyFrom->setBounds (b.withSizeKeepingCentre (110, 38));
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillRoundedRectangle (b.translated (2.0f, 4.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (palette (plum).darker (0.55f), b.getCentreX(), b.getY(), palette (palette.backgroundEdge), b.getCentreX(),
                                                 b.getBottom(), false));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (palette (orange).withAlpha (0.8f));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, 2.0f);
        g.setColour (palette (cream).withAlpha (0.8f));
        g.setFont (gk::GrooveFonts::font (12.0f).withExtraKerningFactor (0.2f));
        g.drawText ("CROWD SETTINGS", b.withHeight (30.0f), juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    std::unique_ptr<gk::ChoiceSelector> roomSize, harmonyFrom;
};

//==============================================================================
/** "VOICES": opens / closes the voice panel. */
class SingItBackEditor::PanelButton final : public juce::Button
{
public:
    PanelButton (const juce::String& text, const gk::Palette& p) : juce::Button (text), palette (p)
    {
        setClickingTogglesState (true);
        setTooltip (gk::tr ("Voix par voix : partie, niveau, pan, timbre, solo", "Voice by voice: part, level, pan, timbre, solo"));
        setWantsKeyboardFocus (true);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const bool on = getToggleState();
        g.setColour (palette (on ? teal : palette.surface).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        // three little faders
        const float x0 = b.getX() + 10.0f, cy = b.getCentreY();
        g.setColour (palette (on ? palette.outline : teal));
        for (int i = 0; i < 3; ++i)
        {
            const float x = x0 + 5.0f * (float) i, k = (float) ((i * 5 + 3) % 7) / 7.0f;
            g.fillRect (x - 0.5f, cy - 6.0f, 1.0f, 12.0f);
            g.fillRoundedRectangle (x - 2.0f, cy - 6.0f + 9.0f * k, 4.0f, 3.0f, 1.0f);
        }
        g.setColour (palette (on ? palette.outline : palette.text));
        g.setFont (gk::GrooveFonts::font (11.5f).withExtraKerningFactor (0.1f));
        g.drawText (getButtonText(), b.withTrimmedLeft (22.0f), juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
};

//==============================================================================
/** The voice panel, like a harmony engine: for each of the 12 voices its part,
    level, pan and size (formants), with a light when it sings. */
class SingItBackEditor::VoicePanel final : public juce::Component
{
public:
    VoicePanel (SingItBackProcessor& p, const gk::Palette& pal) : proc (p), palette (pal), sliderLook (pal)
    {
        setTitle ("Voices");
        for (int k = 0; k < SingItBackDsp::maxVoices; ++k)
        {
            auto c = std::make_unique<Column> (p, k, palette, sliderLook);
            addAndMakeVisible (*c);
            columns.push_back (std::move (c));
        }
        reset.setButtonText (gk::tr ("R\xc3\xa9initialiser", "Reset"));
        reset.setTooltip (gk::tr ("Chaque voix revient \xc3\xa0 sa partie du style, 0 dB, sa place, sa taille d'origine",
                                  "Every voice back to its style part, 0 dB, its place, its own size"));
        reset.onClick = [this] { resetAll(); };
        reset.setColour (juce::TextButton::buttonColourId, palette.surface);
        reset.setColour (juce::TextButton::textColourOffId, palette.text);
        addAndMakeVisible (reset);
        close.setButtonText (juce::String::fromUTF8 ("\xc3\x97"));
        close.setTooltip (gk::tr ("Fermer", "Close"));
        close.setColour (juce::TextButton::buttonColourId, teal);
        close.setColour (juce::TextButton::textColourOffId, palette.outline);
        close.onClick = [this] { if (onClose) onClose(); };
        addAndMakeVisible (close);
    }

    std::function<void()> onClose;

    void resized() override
    {
        auto b = getLocalBounds().reduced (10, 6);
        auto head = b.removeFromTop (26);
        close.setBounds (head.removeFromRight (26).reduced (0, 1));
        head.removeFromRight (6);
        reset.setBounds (head.removeFromRight (96).reduced (0, 2));
        b.removeFromTop (2);
        const int rowH = b.getHeight() / 2, colW = b.getWidth() / 6;
        for (int k = 0; k < (int) columns.size(); ++k)
            columns[(size_t) k]->setBounds (b.getX() + (k % 6) * colW, b.getY() + (k / 6) * rowH, colW, rowH);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (2.0f, 4.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (palette (plum).darker (0.6f), b.getCentreX(), b.getY(), palette (palette.backgroundEdge), b.getCentreX(),
                                                 b.getBottom(), false));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (palette (teal).withAlpha (0.85f));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, 2.0f);
        g.setColour (palette (cream).withAlpha (0.85f));
        g.setFont (gk::GrooveFonts::font (13.0f).withExtraKerningFactor (0.2f));
        g.drawText ("VOICES", b.reduced (14.0f, 0.0f).withHeight (32.0f), juce::Justification::centredLeft);
        g.setColour (palette (cream).withAlpha (0.55f));
        g.setFont (gk::GrooveFonts::font (10.0f).withExtraKerningFactor (0.05f));
        g.drawText (gk::tr ("partie \xc2\xb7 niveau \xc2\xb7 pan \xc2\xb7 timbre \xc2\xb7 solo", "part \xc2\xb7 level \xc2\xb7 pan \xc2\xb7 timbre \xc2\xb7 solo"), b.reduced (82.0f, 0.0f).withHeight (32.0f), juce::Justification::centredLeft);
    }

    /** Lights and the voices in use (VOICES), at frame rate. */
    void refresh()
    {
        auto& tel = proc.getDsp().getTelemetry();
        const int choice = proc.getVoicesParameter().getIndex();
        const int used = choice == 0 ? 4 : choice == 2 ? 12 : 8;
        const int soloed = proc.getDsp().soloedVoice();
        for (int k = 0; k < (int) columns.size(); ++k)
            columns[(size_t) k]->setState (k < used, juce::jlimit (0.0f, 1.0f, 6.0f * tel.voiceLevel[(size_t) k].load (std::memory_order_relaxed)), soloed);
    }

    /** SOLO is a preview: off when the panel closes (and with the editor). */
    void clearSolo() { proc.getDsp().soloVoice (-1); refresh(); }

private:
    /** Vertical (level) and horizontal (pan, size) sliders in the Stage colours. */
    struct SliderLook final : juce::LookAndFeel_V4
    {
        explicit SliderLook (const gk::Palette& p) : pal (p) {}
        void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle sliderStyle,
                               juce::Slider& s) override
        {
            const bool vertical = sliderStyle == juce::Slider::LinearVertical;
            const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
            const auto colour = s.findColour (juce::Slider::trackColourId);
            const float t = vertical ? 5.0f : 4.0f;
            const auto track = vertical ? r.withSizeKeepingCentre (t, r.getHeight()) : r.withSizeKeepingCentre (r.getWidth(), t);
            g.setColour (pal (pal.outline).withAlpha (0.9f));
            g.fillRoundedRectangle (track.expanded (1.5f), t);
            // filled part: from the bottom (level) or from the centre (pan, size)
            const bool fromCentre = s.getMinimum() < 0.0;
            juce::Rectangle<float> fill;
            if (vertical)
                fill = juce::Rectangle<float>::leftTopRightBottom (track.getX(), pos, track.getRight(), track.getBottom());
            else
            {
                const float c = fromCentre ? r.getCentreX() : r.getX();
                fill = juce::Rectangle<float>::leftTopRightBottom (juce::jmin (c, pos), track.getY(), juce::jmax (c, pos), track.getBottom());
            }
            g.setColour (pal (colour).withAlpha (s.isEnabled() ? 0.95f : 0.35f));
            g.fillRoundedRectangle (fill, t * 0.5f);
            const auto thumb = juce::Rectangle<float> (vertical ? 14.0f : 10.0f, vertical ? 8.0f : 12.0f)
                                   .withCentre (vertical ? juce::Point<float> (r.getCentreX(), pos) : juce::Point<float> (pos, r.getCentreY()));
            g.setColour (pal (pal.text));
            g.fillRoundedRectangle (thumb, 3.0f);
            g.setColour (pal (pal.outline));
            g.drawRoundedRectangle (thumb, 3.0f, 1.5f);
        }
        const gk::Palette& pal;
    };

    class Column final : public juce::Component
    {
    public:
        Column (SingItBackProcessor& p, int voice, const gk::Palette& pal, SliderLook& look)
            : palette (pal), index (voice),
              part (p.getPartParameter (voice), "VOICE " + juce::String (voice + 1), voice % 2 == 0 ? teal : orange, pal)
        {
            part.setDisplayNames ({ "Style", "Unison", "3rd +", "4th +", "5th +", "8ve +", juce::String::fromUTF8 ("3rd \xe2\x88\x92"),
                                    juce::String::fromUTF8 ("5th \xe2\x88\x92"), juce::String::fromUTF8 ("8ve \xe2\x88\x92"), "Muted" });
            addAndMakeVisible (part);
            setup (level, juce::Slider::LinearVertical, p.getVoiceLevelParameter (voice), orange, gk::tr ("Niveau", "Level"));
            setup (pan, juce::Slider::LinearHorizontal, p.getVoicePanParameter (voice), teal, "Pan");
            setup (size, juce::Slider::LinearHorizontal, p.getVoiceSizeParameter (voice), plum.brighter (0.5f),
                   gk::tr ("Timbre (+ une voix plus petite et plus brillante ; - une plus grande et plus sombre)", "Timbre (+ a smaller, brighter voice; - a bigger, darker one)"));
            // SOLO: hear this voice alone (a preview, not saved)
            solo.setButtonText ("S");
            solo.setTooltip (gk::tr ("SOLO : \xc3\xa9" "coute cette voix seule (reclique pour toute la foule)", "SOLO: hear this voice alone (click again for the whole crowd)"));
            solo.setClickingTogglesState (false);
            solo.setColour (juce::TextButton::buttonColourId, pal.surface);
            solo.setColour (juce::TextButton::buttonOnColourId, voice % 2 == 0 ? teal : orange);
            solo.setColour (juce::TextButton::textColourOffId, pal.text);
            solo.setColour (juce::TextButton::textColourOnId, pal.outline);
            solo.onClick = [&p, voice] { p.getDsp().soloVoice (p.getDsp().soloedVoice() == voice ? -1 : voice); };
            addAndMakeVisible (solo);
            level.setLookAndFeel (&look);
            pan.setLookAndFeel (&look);
            size.setLookAndFeel (&look);
            attachments.push_back (std::make_unique<juce::SliderParameterAttachment> (p.getVoiceLevelParameter (voice), level));
            attachments.push_back (std::make_unique<juce::SliderParameterAttachment> (p.getVoicePanParameter (voice), pan));
            attachments.push_back (std::make_unique<juce::SliderParameterAttachment> (p.getVoiceSizeParameter (voice), size));
            level.setDoubleClickReturnValue (true, 0.0);
            pan.setDoubleClickReturnValue (true, SingItBackDsp::defaultPan (voice));
            size.setDoubleClickReturnValue (true, 0.0);
        }
        ~Column() override
        {
            for (auto* s : { &level, &pan, &size })
                s->setLookAndFeel (nullptr);
        }

        void setState (bool used, float singing, int soloed)
        {
            if (solo.getToggleState() != (soloed == index))
                solo.setToggleState (soloed == index, juce::dontSendNotification);
            if (used != inUse)
            {
                inUse = used;
                setAlpha (used ? 1.0f : 0.4f);
            }
            if (std::abs (singing - light) > 0.05f)
            {
                light = singing;
                repaint (lightArea().toNearestInt().expanded (2));
            }
        }

        void resized() override
        {
            // (the pan and timbre rows: 11 px captions, 18 px sliders: easy to grab)
            auto b = getLocalBounds().reduced (3, 2);
            part.setBounds (b.removeFromTop (36));
            b.removeFromTop (2);
            auto bottom = b.removeFromBottom (58);
            level.setBounds (b.withSizeKeepingCentre (22, b.getHeight()).withTrimmedBottom (13));
            solo.setBounds (juce::Rectangle<int> (b.getRight() - 18, b.getY() + 2, 17, 17));
            pan.setBounds (bottom.removeFromTop (29).withTrimmedTop (11));
            size.setBounds (bottom.withTrimmedTop (11));
        }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.5f);
            g.setColour (palette (palette.surface).withAlpha (0.25f));
            g.fillRoundedRectangle (b, 6.0f);
            // the light: this voice sings
            const auto l = lightArea();
            g.setColour (palette (index % 2 == 0 ? teal : orange).withAlpha (0.15f + 0.85f * light));
            g.fillEllipse (l);
            g.setColour (palette (palette.outline));
            g.drawEllipse (l, 1.0f);
            // level value, pan / size captions
            g.setColour (palette (cream).withAlpha (0.8f));
            g.setFont (gk::GrooveFonts::font (10.0f));
            const float db = (float) level.getValue();
            const float shown = std::abs (db) < 0.05f ? 0.0f : db; // no "-0.0"
            g.drawText (db <= -29.9f ? juce::String ("off") : (shown > 0.0f ? "+" : "") + juce::String (shown, 1), level.getBounds().toFloat().withY ((float) level.getBottom()).withHeight (13.0f).expanded (12.0f, 0.0f),
                        juce::Justification::centred);
            g.setColour (palette (cream).withAlpha (0.65f));
            g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.1f));
            g.drawText ("PAN", pan.getBounds().toFloat().translated (0.0f, -11.0f).withHeight (11.0f), juce::Justification::centred);
            g.drawText ("TIMBRE", size.getBounds().toFloat().translated (0.0f, -11.0f).withHeight (11.0f), juce::Justification::centred);
        }

    private:
        juce::Rectangle<float> lightArea() const { return juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) getWidth() - 9.0f, 8.5f }); }
        void setup (juce::Slider& s, juce::Slider::SliderStyle sliderStyle, juce::RangedAudioParameter& param, juce::Colour colour, const juce::String& tip)
        {
            s.setSliderStyle (sliderStyle);
            s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
            s.setColour (juce::Slider::trackColourId, colour);
            s.setTooltip (tip);
            s.setPopupDisplayEnabled (true, true, nullptr);
            s.onValueChange = [this] { repaint(); };
            s.setTitle (param.getName (32));
            addAndMakeVisible (s);
        }

        const gk::Palette& palette;
        int index;
        gk::ChoiceSelector part;
        juce::Slider level, pan, size;
        juce::TextButton solo;
        std::vector<std::unique_ptr<juce::SliderParameterAttachment>> attachments;
        bool inUse = true;
        float light = 0.0f;
    };

    void resetAll()
    {
        for (int k = 0; k < SingItBackDsp::maxVoices; ++k)
        {
            auto set = [] (juce::RangedAudioParameter& prm, float plain)
            {
                prm.beginChangeGesture();
                prm.setValueNotifyingHost (prm.convertTo0to1 (plain));
                prm.endChangeGesture();
            };
            set (proc.getPartParameter (k), 0.0f);
            set (proc.getVoiceLevelParameter (k), 0.0f);
            set (proc.getVoicePanParameter (k), SingItBackDsp::defaultPan (k));
            set (proc.getVoiceSizeParameter (k), 0.0f);
        }
    }

    SingItBackProcessor& proc;
    const gk::Palette& palette;
    SliderLook sliderLook;
    std::vector<std::unique_ptr<Column>> columns;
    juce::TextButton reset, close;
};

//==============================================================================
gk::Palette SingItBackEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff36363c); // the suite's charcoal
    p.backgroundEdge = juce::Colour (0xff1b1b1f);
    p.surface = juce::Colour (0xff45454d);
    p.outline = juce::Colour (0xff141414);
    p.text = cream;
    p.accent = orange;
    p.beret = orange; // power button
    p.track = juce::Colours::white.withAlpha (0.12f);
    p.pointer = juce::Colour (0xff1a1a1d);
    p.plaque = juce::Colour (0xffefe6d0);
    p.arcStops = { orange, plum.brighter (0.25f) }; // CROWD: orange → plum
    p.knobBands = { orange, plum, orange, plum };
    p.knobBandWave = 2.5f;
    p.pulse = orange; // breathes with the crowd's singing
    p.arrowLeft = teal;
    p.arrowRight = orange;
    p.lowLabel = orange;                // SOLO
    p.highLabel = plum.brighter (0.45f); // CROWD
    return p;
}

SingItBackEditor::SingItBackEditor (SingItBackProcessor& p)
    : OneKnobEditor (p, makePalette(), SIB_PRODUCT_NAME,
                     [&p] (gk::AudioFeatures&, const gk::Palette& palette) { return std::make_unique<SugarMascot> (p, palette); }),
      proc (p)
{
    auto& pal = getPalette();
    getMascot().setBounds (10, 58, 400, 172); // Sugar and her crowd need the whole band
    setBackgroundCached (true);

    style = std::make_unique<gk::ChoiceSelector> (p.getStyleParameter(), "STYLE", orange, pal);
    response = std::make_unique<gk::ChoiceSelector> (p.getResponseParameter(), "RESPONSE", teal, pal);
    harmony = std::make_unique<gk::ChoiceSelector> (p.getHarmonyParameter(), "HARMONY", orange, pal);
    voices = std::make_unique<gk::ChoiceSelector> (p.getVoicesParameter(), "VOICES", plum.brighter (0.45f), pal);
    style->setTooltip (gk::tr ("Style de la foule : qui chante quoi, et comment", "Crowd style: who sings what, and how"));
    response->setTooltip (gk::tr ("Ensemble, ou la foule te renvoie ta phrase une demi-mesure / une mesure plus tard",
                                  "Together, or the crowd sings your phrase back half a bar / a bar later"));
    addToCanvas (*style, { 6, 290, 80, 38 });
    addToCanvas (*response, { 6, 340, 80, 38 });
    addToCanvas (*harmony, { 334, 290, 80, 38 });
    addToCanvas (*voices, { 334, 340, 80, 38 });

    volume = std::make_unique<gk::SmallKnob> (p.getVolumeParameter(), pal, "VOL", orange);
    addToCanvas (*volume, { 10, 386, 64, 68 });

    scaleBar = std::make_unique<ScaleBar> (p, pal);
    addToCanvas (*scaleBar, { 0, 460, baseWidth, 60 });

    advanced = std::make_unique<AdvancedPanel> (p, pal);
    addToCanvas (*advanced, { 30, 62, 360, 168 });
    advanced->setVisible (false);
    voicePanel = std::make_unique<VoicePanel> (p, pal);
    addToCanvas (*voicePanel, { 6, 58, 408, 400 });
    voicePanel->setVisible (false);
    more = std::make_unique<MoreButton> (pal);
    addToCanvas (*more, { 362, 418, 46, 26 });
    voicesButton = std::make_unique<PanelButton> ("VOICES", pal);
    addToCanvas (*voicesButton, { 330, 386, 80, 26 });
    // one panel at a time; the buttons stay above the voice panel
    more->onClick = [this]
    {
        advanced->setVisible (more->getToggleState());
        if (more->getToggleState())
        {
            voicesButton->setToggleState (false, juce::dontSendNotification);
            voicePanel->setVisible (false);
        }
    };
    voicesButton->onClick = [this]
    {
        const bool open = voicesButton->getToggleState();
        voicePanel->setVisible (open);
        // the panel has its own close button; the two buttons would sit on voice 12
        voicesButton->setVisible (! open);
        more->setVisible (! open);
        if (open)
        {
            more->setToggleState (false, juce::dontSendNotification);
            advanced->setVisible (false);
            voicePanel->refresh();
        }
    };
    voicePanel->onClose = [this]
    {
        voicePanel->clearSolo();
        voicesButton->setToggleState (false, juce::sendNotification);
    };
    if (! hasTooltipWindow (*this))
        tooltips = std::make_unique<juce::TooltipWindow> (this, 700);
}

SingItBackEditor::~SingItBackEditor()
{
    proc.getDsp().soloVoice (-1); // (SOLO is a preview of the open panel)
}

void SingItBackEditor::setPreview (bool singing, int syllable, bool advancedOpen, bool voicesOpen)
{
    voicesButton->setToggleState (voicesOpen, juce::dontSendNotification);
    voicePanel->setVisible (voicesOpen);
    voicesButton->setVisible (! voicesOpen);
    more->setVisible (! voicesOpen);
    static_cast<SugarMascot&> (getMascot()).setPreview (singing, syllable);
    previewDegree = singing ? 4 : -1; // Mi / nothing
    more->setToggleState (advancedOpen, juce::dontSendNotification);
    advanced->setVisible (advancedOpen);
}

void SingItBackEditor::editorTick (double dt)
{
    auto& tel = proc.getDsp().getTelemetry();
    // the note being sung, in the scale bar
    const bool voiced = previewDegree >= -1 ? previewDegree >= 0 : tel.voicedFlag.load (std::memory_order_relaxed);
    scaleBar->setDegree (previewDegree >= -1 ? previewDegree : tel.degreePitchClass.load (std::memory_order_relaxed), voiced ? 1.0f : 0.0f);
    // the knob breathes with the crowd's singing
    float sing = 0.0f;
    for (auto& l : tel.voiceLevel)
        sing = juce::jmax (sing, l.load (std::memory_order_relaxed));
    const float target = juce::jlimit (0.0f, 1.0f, 5.0f * sing) * proc.getCrowdParameter().getValue();
    pulse += (target - pulse) * (dt <= 0.0 ? 1.0f : (float) juce::jmin (1.0, dt / 0.25));
    // in steps of 1/8: the big knob repaints when the glow visibly changes,
    // not on every frame
    getKnob().setPulse (std::round (pulse * 8.0f) / 8.0f);
    if (voicePanel->isVisible())
        voicePanel->refresh();
    scaleBar->tickListen();
    // RESPONSE: a bar longer than the 8 s the crowd can wait (a very slow tempo) is shortened: said here
    const bool clamped = proc.getResponseParameter().getIndex() > 0 && tel.responseClamped.load (std::memory_order_relaxed);
    if (clamped != responseClampShown)
    {
        responseClampShown = clamped;
        response->setTooltip (clamped ? gk::tr ("RESPONSE : \xc3\xa0 ce tempo, la r\xc3\xa9ponse arriverait plus de 8 s apr\xc3\xa8s ; la foule r\xc3\xa9pond au bout de 8 s (le plus qu'elle peut attendre)",
                                                "RESPONSE: at this tempo the answer would come more than 8 s later; the crowd answers after 8 s (the longest it can wait)")
                                      : gk::tr ("Ensemble, ou la foule te renvoie ta phrase une demi-mesure / une mesure plus tard",
                                                "Together, or the crowd sings your phrase back half a bar / a bar later"));
        response->setAlpha (clamped ? 0.7f : 1.0f);
    }
}
} // namespace sib
