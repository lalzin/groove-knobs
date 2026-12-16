#include "HandsUpEditor.h"
#include <map>
#include "HypeMascot.h"

namespace hu
{
namespace
{
    using D = HandsUpDsp;
    const juce::Colour yellow (0xfffbc70f), purple (0xff10224f), white (0xffffffff); // the rocket's yellow; "purple" = the night blue
    const juce::Colour deep (0xff0a1534), panelPurple (0xff1d3a7a), ink (0xff070d22); // blues: the rocket's cone
    const char* const padTitles[] { "SNARE", "CLAP", "TOM", "SAMPLE" };

    juce::Font font (float h, float kerning = 0.06f) { return gk::GrooveFonts::font (h).withExtraKerningFactor (kerning); }

    bool isAudioFile (const juce::String& path)
    {
        return juce::File (path).hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;m4a;caf");
    }
} // namespace

gk::Palette HandsUpEditor::makePalette()
{
    gk::Palette p;
    p.background = purple;
    p.backgroundEdge = deep;
    p.surface = panelPurple;
    p.outline = ink;
    p.text = white;
    p.accent = yellow;
    p.beret = yellow; // power button, "LALZIN"
    p.track = white.withAlpha (0.12f);
    p.pointer = juce::Colour (0xff0e0a12); // the suite's glossy black cap
    p.plaque = white;
    p.arcStops = { white, yellow };
    p.knobBands = { yellow, panelPurple, yellow }; // HYPE: the rocket's yellow, a blue stripe
    p.knobRim = purple;
    p.pulse = yellow;
    p.arrowLeft = white;
    p.arrowRight = yellow;
    p.lowLabel = white;  // CHILL
    p.highLabel = yellow; // HYPE
    return p;
}

//==============================================================================
// The layout (base canvas 860 x 660)
namespace layout
{
    const juce::Rectangle<float> hypePanel { 8.0f, 84.0f, 196.0f, 330.0f }, centrePanel { 210.0f, 84.0f, 420.0f, 330.0f },
        padsPanel { 636.0f, 84.0f, 216.0f, 330.0f }, seqPanel { 8.0f, 420.0f, 844.0f, 172.0f };
    // the tabs on top of the centre panel (MAIN, FX...), the pages under them
    const juce::Rectangle<int> tabBar { 216, 90, 408, 24 };
    const juce::Rectangle<int> pageArea { 210, 116, 420, 298 };
    const juce::Point<float> knobCentre { 420.0f, 240.0f };
    constexpr int knobSize = 214;
    constexpr float ledRadius = 117.0f;
} // namespace layout

/** The panels behind the controls, and the sunburst behind HYPE (painted
    once, cached with the background). */
class HandsUpEditor::Backdrop final : public juce::Component
{
public:
    explicit Backdrop (const gk::Palette& p) : palette (p) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics& g) override
    {
        auto drawPanel = [&] (juce::Rectangle<float> r)
        {
            g.setColour (palette (deep).withAlpha (0.55f));
            g.fillRoundedRectangle (r, 14.0f);
            g.setColour (palette (white).withAlpha (0.06f));
            g.drawRoundedRectangle (r.reduced (0.5f), 14.0f, 1.0f);
        };
        drawPanel (layout::hypePanel);
        drawPanel (layout::padsPanel);
        drawPanel (layout::seqPanel);

        drawPanel (layout::centrePanel);
        // the build's track, outside HYPE's own ring
        {
            juce::Path track;
            const auto c = layout::knobCentre;
            track.addCentredArc (c.x, c.y, layout::ledRadius, layout::ledRadius, 0.0f, -0.75f * juce::MathConstants<float>::pi, 0.75f * juce::MathConstants<float>::pi, true);
            g.setColour (palette (white).withAlpha (0.07f));
            g.strokePath (track, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // section titles
        g.setFont (font (11.0f, 0.16f));
        g.setColour (palette (yellow).withAlpha (0.85f));
        g.drawText ("STEP SEQUENCER", juce::Rectangle<float> (22.0f, 432.0f, 140.0f, 20.0f), juce::Justification::centredLeft);
        // how to edit the steps
        g.setFont (font (9.5f, 0.1f));
        g.setColour (palette (white).withAlpha (0.45f));
        g.drawText (gk::tr ("CLIC : ON / OFF    GLISSER : V\xc3\x89LOCIT\xc3\x89    CLIC DROIT : CHANCE    NOM : MENU",
                            "CLICK: ON / OFF    DRAG: VELOCITY    RIGHT-DRAG: CHANCE    NAME: MENU"), juce::Rectangle<float> (450.0f, 556.0f, 392.0f, 26.0f),
                    juce::Justification::centredRight);
    }

private:
    const gk::Palette& palette;
};

//==============================================================================
/** Around HYPE: the build's progress on a ring of LEDs (they light up one by
    one, flash white on the drop), and under it the bars left before the drop.
    Its bounds are the centre panel's. */
class HandsUpEditor::Ring final : public juce::Component
{
public:
    Ring (HandsUpProcessor& p, const gk::Palette& pal) : proc (p), palette (pal) { setInterceptsMouseClicks (false, false); }

    void update (double dt)
    {
        const auto& t = proc.getHandsUpDsp().telemetry;
        phase = t.phase.load();
        const float target = phase == 0 || phase == 4 ? 0.0f : t.build.load();
        // smooth, but fast enough to follow the roll
        shown = dt <= 0.0 ? target : shown + (target - shown) * (float) juce::jmin (1.0, dt * 18.0); // (dt 0: a snapshot)
        barsLeft = t.barsLeft.load();
        riseLoop = t.riseLoop.load();
        loopBars = t.hostLoopBars.load();
        const int d = t.drops.load();
        if (d != drops)
        {
            drops = d;
            dropFlash = 1.0f;
        }
        const int h = t.hits.load();
        if (h != hits)
        {
            hits = h;
            hitFlash = 1.0f;
        }
        dropFlash = juce::jmax (0.0f, dropFlash - (float) dt * 1.2f);
        hitFlash = juce::jmax (0.0f, hitFlash - (float) dt * 10.0f);
        time += dt;
    }

    void paint (juce::Graphics& g) override
    {
        const auto origin = getPosition().toFloat();
        const auto c = layout::knobCentre - origin;
        // the build: a thick arc outside HYPE's ring, glowing, white on the drop / downlifter
        const bool down = phase == 5;
        const float a0 = -0.75f * juce::MathConstants<float>::pi, a1 = 0.75f * juce::MathConstants<float>::pi;
        const float fill = dropFlash > 0.0f ? 1.0f : shown;
        if (fill > 0.002f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, layout::ledRadius, layout::ledRadius, 0.0f, a0, a0 + (a1 - a0) * fill, true);
            const auto col = dropFlash > 0.0f || down ? white : yellow;
            g.setColour (palette (col).withAlpha (0.2f * fill + 0.25f * hitFlash * fill));
            g.strokePath (arc, juce::PathStrokeType (18.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (palette (col).withAlpha (dropFlash > 0.0f ? dropFlash : 1.0f));
            g.strokePath (arc, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (dropFlash > 0.0f)
        {
            const float r = layout::ledRadius + 6.0f + 30.0f * (1.0f - dropFlash);
            g.setColour (palette (yellow).withAlpha (dropFlash * 0.7f));
            g.drawEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c), 5.0f * dropFlash);
        }

        // the gauge: bars left before the drop
        auto gauge = juce::Rectangle<float> (0.0f, 277.0f, (float) getWidth(), 50.0f);
        juce::String text;
        juce::Colour col = white;
        bool big = false, idle = false; // "DROP!" big; the idle hint dimmed
        if (dropFlash > 0.0f)
        {
            text = "DROP!";
            big = true;
            col = yellow;
        }
        else if (phase == 3)
        {
            text = gk::tr ("RETIENS TON SOUFFLE", "HOLD YOUR BREATH");
            col = yellow;
        }
        else if (barsLeft >= 0.0f && phase == 1 && riseLoop == 2 && std::fmod (time, 3.0) >= 1.5)
        {
            // AUTO RISE LOOP with no loop from the host: said every other 1.5 s
            text = noLoopText();
            col = yellow;
        }
        else if (barsLeft >= 0.0f)
        {
            const float b = barsLeft;
            text = (b < 10.0f ? juce::String (b, 1) : juce::String (juce::roundToInt (b)))
                 + (phase == 5 ? gk::tr (" MESURES DE RETOMB\xc3\x89" "E", " BARS OF COOL DOWN") : gk::tr (" MESURES AVANT LE DROP", " BARS TO DROP"));
            col = b < 1.0f && phase != 5 ? yellow : white;
        }
        else if (phase == 1)
            text = gk::tr ("TIENS... L\xc3\x82" "CHE POUR LE DROP", "HOLD... LET GO TO DROP");
        else if (riseLoop == 2)
        {
            text = noLoopText();
            col = yellow;
        }
        else if (riseLoop == 1)
        {
            const float b = loopBars;
            text = gk::tr ("BOUCLE DE L'H\xc3\x94TE : ", "HOST LOOP: ")
                 + (std::abs (b - std::round (b)) < 0.01f ? juce::String (juce::roundToInt (b)) : juce::String (b, 2))
                 + gk::tr (" MESURES", " BARS");
            idle = true;
        }
        else
        {
            text = gk::tr ("TIENS UNE TOUCHE OU TOURNE HYPE", "HOLD A KEY OR TURN HYPE");
            idle = true;
        }
        g.setFont (font (big ? 20.0f : 13.0f, 0.08f));
        g.setColour (palette (col).withAlpha (idle ? 0.5f : 1.0f));
        g.drawText (text, gauge.removeFromTop (22.0f), juce::Justification::centred);
        // 16 segments, one per bar left
        const int segs = 16;
        const float w = 14.0f, gap = 4.0f, x0 = c.x - (segs * w + (segs - 1) * gap) * 0.5f;
        const int barsLit = barsLeft >= 0.0f ? juce::jlimit (0, segs, (int) std::ceil (barsLeft - 1.0e-3f)) : 0;
        for (int i = 0; i < segs; ++i)
        {
            const auto seg = juce::Rectangle<float> (x0 + (float) i * (w + gap), gauge.getY() + 4.0f, w, 7.0f);
            const bool on = i < barsLit;
            const bool last = on && i == barsLit - 1 && phase == 1 && std::fmod (time * 4.0, 1.0) < 0.5;
            g.setColour (palette (on ? (down ? white : yellow) : white).withAlpha (on ? (last ? 0.35f : 1.0f) : 0.12f));
            g.fillRoundedRectangle (seg, 2.5f);
        }
    }

private:
    static juce::String noLoopText()
    {
        return gk::tr ("PAS DE BOUCLE : ", "NO LOOP: ") + juce::String (HandsUpDsp::riseLoopFallbackBars) + gk::tr (" MESURES", " BARS");
    }

    HandsUpProcessor& proc;
    const gk::Palette& palette;
    float shown = 0.0f, barsLeft = -1.0f, dropFlash = 0.0f, hitFlash = 0.0f, loopBars = 0.0f;
    int phase = 0, drops = 0, hits = 0, riseLoop = 0;

public:
    /** The build as shown (0..1). */
    float getShown() const noexcept { return shown; }
private:
    double time = 0.0;
};

//==============================================================================
/** An on/off pill for a switch parameter. */
class HandsUpEditor::Chip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Chip (juce::AudioParameterBool& p, juce::String text, juce::String tip, const gk::Palette& pal)
        : param (p), label (std::move (text)), palette (pal), attachment (p, [this] (float) { repaint(); }, nullptr)
    {
        setTooltip (tip);
        setTitle (label);
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.5f);
        const bool on = param.get();
        g.setColour (palette (on ? yellow : ink).withMultipliedBrightness (isMouseOver() ? 1.12f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (on ? ink : white.withAlpha (0.35f)));
        g.drawRoundedRectangle (b.reduced (0.75f), b.getHeight() * 0.5f, 1.5f);
        g.setFont (font (10.5f, 0.1f));
        g.setColour (palette (on ? ink : white.withAlpha (0.7f)));
        g.drawText (label, b, juce::Justification::centred);
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (contains (e.getPosition()))
            attachment.setValueAsCompleteGesture (param.get() ? 0.0f : 1.0f);
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::spaceKey && k != juce::KeyPress::returnKey)
            return false;
        attachment.setValueAsCompleteGesture (param.get() ? 0.0f : 1.0f);
        return true;
    }

private:
    juce::AudioParameterBool& param;
    juce::String label;
    const gk::Palette& palette;
    juce::ParameterAttachment attachment;
};

//==============================================================================
/** One pad: its light (click: on / off; it flashes on every hit), the pad
    itself (hold it: PAD ROLL rolls it on the host's grid), its sound
    (arrows, or a click on the name for the list), a dropped audio file
    (CHOP takes its most percussive slice). */
class HandsUpEditor::Pad final : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    Pad (HandsUpProcessor& p, int index, const gk::Palette& pal)
        : proc (p), pad (index), palette (pal),
          onAttach (p.getSwitch (D::firstPadSwitch + index), [this] (float) { repaint(); }, nullptr),
          soundAttach (p.getChoice (D::firstPadSoundChoice + index), [this] (float v)
                       {
                           // another sound (a preset, the arrows): the note about the last drop goes
                           if (juce::roundToInt (v) != D::userSound)
                               setStatus ({});
                           repaint();
                       }, nullptr)
    {
        setTooltip ("Pad " + juce::String (index + 1) + " (" + juce::String (padTitles[index])
                    + gk::tr (") : clique la lumi\xc3\xa8re pour l'allumer ou l'\xc3\xa9teindre. TIENS le pad pour le faire rouler "
                              "sur le temps (PAD ROLL r\xc3\xa8gle la vitesse), comme les pads d'un multi-effet. Les fl\xc3\xa8" "ches ou le nom choisissent un son. D\xc3\xa9pose ici tes propres fichiers audio (un ou plusieurs) : "
                              "le premier joue sur ce pad (avec CHOP : sa tranche la plus percussive) et tous vont dans MY SOUNDS (Musique/Hands Up/My Sounds), "
                              "dans le menu de chaque pad. Tout fichier mis dans ce dossier y appara\xc3\xaet aussi.",
                              "): click the light to switch it on or off. HOLD the pad to roll it "
                              "on the beat (PAD ROLL sets the speed), like an effect unit's pads. The arrows or the name pick a sound. Drop your own audio files here (one or several): "
                              "the first plays on this pad (with CHOP: its most percussive slice) and they all go into MY SOUNDS (Music/Hands Up/My Sounds), "
                              "in every pad's menu. Any file put in that folder shows up there too."));
        setTitle (padTitles[index]);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onAttach.sendInitialUpdate();
        soundAttach.sendInitialUpdate();
        if (index == 3)
        {
            chop = std::make_unique<Chip> (p.getSwitch (D::chopSwitch), "CHOP",
                                            gk::tr ("CHOP : un morceau d\xc3\xa9pos\xc3\xa9 donne sa croche la plus percussive (le transitoire le plus fort), pas son d\xc3\xa9" "but",
                                                    "CHOP: a dropped song gives its most percussive 1/8 note (the strongest transient), not its start"), pal);
            addAndMakeVisible (*chop);
        }
    }

    void update (double dt)
    {
        const int h = proc.getHandsUpDsp().telemetry.padHits[(size_t) pad].load();
        if (h != hits)
        {
            hits = h;
            flash = 1.0f;
        }
        else
            flash = juce::jmax (0.0f, flash - (float) dt * 9.0f);
        // the note under the pad ("ADDED TO MY SOUNDS", an error) goes after a while
        if (statusLeft > 0.0)
        {
            statusLeft -= dt;
            if (statusLeft <= 0.0)
                setStatus ({});
        }
    }
    bool needsRepaint() const noexcept { return flash > 0.0f || shownFlash > 0.0f || rolling != shownRolling; }
    ~Pad() override { setRolling (false); }

    void resized() override
    {
        if (chop != nullptr)
            chop->setBounds (getWidth() - 50, 10, 44, 20);
    }

    void paint (juce::Graphics& g) override
    {
        shownFlash = flash;
        shownRolling = rolling;
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = proc.getSwitch (D::firstPadSwitch + pad).get();
        g.setColour (palette (on ? panelPurple : deep));
        g.fillRoundedRectangle (b, 12.0f);
        if (rolling)
        {
            g.setColour (palette (yellow).withAlpha (0.18f));
            g.fillRoundedRectangle (b, 12.0f);
        }
        if (flash > 0.0f)
        {
            g.setColour (palette (white).withAlpha (0.10f * flash));
            g.fillRoundedRectangle (b, 12.0f);
        }
        g.setColour (palette (dragOver ? white : (on ? yellow.withAlpha (0.8f) : white.withAlpha (0.15f))));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, dragOver ? 3.0f : 1.5f);

        // the light
        const auto light = lightArea();
        g.setColour (palette (ink));
        g.fillEllipse (light);
        g.setColour (palette (on ? yellow.withMultipliedBrightness (0.55f + 0.45f * flash) : white.withAlpha (0.1f)));
        g.fillEllipse (light.reduced (3.0f));
        if (on && flash > 0.0f)
        {
            g.setColour (palette (white).withAlpha (flash));
            g.fillEllipse (light.reduced (8.0f));
        }

        // title, sound
        g.setFont (font (14.0f, 0.04f));
        g.setColour (palette (on ? white : white.withAlpha (0.45f)));
        g.drawText (juce::String (pad + 1) + "  " + padTitles[pad], juce::Rectangle<float> (50.0f, 6.0f, b.getWidth() - (pad == 3 ? 100.0f : 56.0f), 30.0f), juce::Justification::centredLeft);
        const auto sound = soundArea();
        g.setColour (palette (ink).withAlpha (0.8f));
        g.fillRoundedRectangle (sound, sound.getHeight() * 0.5f);
        const int s = proc.getChoice (D::firstPadSoundChoice + pad).getIndex();
        juce::String name = sounds::info (s).name;
        if (s == D::userSound)
        {
            const auto n = proc.getSampleName (pad);
            name = n.isNotEmpty() ? n : gk::tr ("D\xc3\x89POSE UN FICHIER", "DROP A FILE");
        }
        g.setFont (font (11.5f, 0.03f));
        g.setColour (palette (s == D::userSound && proc.getSampleName (pad).isEmpty() ? yellow.withAlpha (0.7f) : white));
        g.drawFittedText (name, sound.reduced (18.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
        g.setColour (palette (yellow));
        for (int i = 0; i < 2; ++i)
        {
            juce::Path tri;
            const float cx = i == 0 ? sound.getX() + 9.0f : sound.getRight() - 9.0f, cy = sound.getCentreY();
            if (i == 0)
                tri.addTriangle (cx + 3.0f, cy - 4.0f, cx + 3.0f, cy + 4.0f, cx - 3.0f, cy);
            else
                tri.addTriangle (cx - 3.0f, cy - 4.0f, cx - 3.0f, cy + 4.0f, cx + 3.0f, cy);
            g.fillPath (tri);
        }
        if (rolling || (hover && pad != 3))
        {
            g.setFont (font (10.0f, 0.1f));
            g.setColour (palette (yellow).withAlpha (rolling ? 1.0f : 0.55f));
            const auto rollText = rolling ? "ROLL " + proc.getChoice (D::padRollChoice).getCurrentChoiceName() : gk::tr ("TIENS : ROLL", "HOLD: ROLL");
            g.drawText (rollText, juce::Rectangle<float> (b.getRight() - 84.0f, 6.0f, 76.0f, 30.0f), juce::Justification::centredRight);
        }
        if (dragOver)
        {
            g.setFont (font (11.0f, 0.12f));
            g.setColour (palette (white));
            g.drawText (gk::tr ("L\xc3\x82" "CHE POUR CHARGER", "DROP TO LOAD"), b.withTrimmedTop (b.getHeight() - 16.0f), juce::Justification::centred);
        }
        if (! status.isEmpty())
        {
            g.setFont (font (10.0f));
            g.setColour (palette (yellow));
            g.drawText (status, b.withTrimmedTop (b.getHeight() - 14.0f), juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        // the pad's body (not its light, not its sound): PAD ROLL while held
        if (! e.mods.isPopupMenu() && ! lightArea().expanded (6.0f).contains (e.position) && ! soundArea().contains (e.position))
            setRolling (true);
    }
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (rolling)
        {
            setRolling (false);
            return;
        }
        if (! contains (e.getPosition()))
            return;
        if (e.mods.isPopupMenu())
        {
            showMenu();
            return;
        }
        const auto pos = e.position;
        const auto sound = soundArea();
        if (lightArea().expanded (6.0f).contains (pos))
        {
            onAttach.setValueAsCompleteGesture (proc.getSwitch (D::firstPadSwitch + pad).get() ? 0.0f : 1.0f);
            return;
        }
        if (pos.x < sound.getX() + 20.0f)
            stepSound (-1);
        else if (pos.x > sound.getRight() - 20.0f)
            stepSound (1);
        else
            showMenu();
    }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (! juce::exactlyEqual (w.deltaY, 0.0f))
            stepSound (w.deltaY > 0.0f ? -1 : 1);
    }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (const auto& f : files)
            if (isAudioFile (f))
                return true;
        return false;
    }
    void fileDragEnter (const juce::StringArray&, int, int) override
    {
        dragOver = true;
        repaint();
    }
    void fileDragExit (const juce::StringArray&) override
    {
        dragOver = false;
        repaint();
    }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        // the first one on this pad; all of them into MY SOUNDS
        dragOver = false;
        juce::Array<juce::File> audio;
        for (const auto& f : files)
            if (isAudioFile (f))
                audio.add (juce::File (f));
        addAndLoad (audio);
    }

private:
    juce::Rectangle<float> lightArea() const { return { 12.0f, 8.0f, 30.0f, 30.0f }; }
    juce::Rectangle<float> soundArea() const { return { 10.0f, (float) getHeight() - 32.0f, (float) getWidth() - 20.0f, 24.0f }; }

    void stepSound (int delta)
    {
        const int n = D::userSound + 1;
        const int s = (proc.getChoice (D::firstPadSoundChoice + pad).getIndex() + delta + n) % n;
        soundAttach.setValueAsCompleteGesture ((float) s);
    }

public:
    /** Copies `files` into MY SOUNDS, loads the first one on this pad. */
    void addAndLoad (const juce::Array<juce::File>& files)
    {
        if (files.isEmpty())
            return;
        int added = 0;
        for (const auto& f : files)
            if (HandsUpProcessor::addToMySounds (f) != juce::File())
                ++added;
        load (files.getFirst());
        if (status.isEmpty() && added > 0)
            setStatus (added > 1 ? juce::String (added) + gk::tr (" SONS AJOUT\xc3\x89S \xc3\x80 MY SOUNDS", " SOUNDS ADDED TO MY SOUNDS")
                                 : gk::tr ("AJOUT\xc3\x89 \xc3\x80 MY SOUNDS", "ADDED TO MY SOUNDS"));
        repaint();
    }

private:
    void setStatus (const juce::String& text, double seconds = 3.0)
    {
        status = text;
        statusLeft = text.isEmpty() ? 0.0 : seconds;
        repaint();
    }
    void load (const juce::File& f)
    {
        const auto r = proc.loadSampleFile (pad, f);
        setStatus (r.wasOk() ? juce::String() : r.getErrorMessage(), 6.0);
        if (r.wasOk())
        {
            soundAttach.setValueAsCompleteGesture ((float) D::userSound);
            onAttach.setValueAsCompleteGesture (1.0f);
        }
        repaint();
    }

    void showMenu()
    {
        juce::PopupMenu m;
        const juce::String groups[] { gk::tr ("Caisses claires", "Snares"), "Claps", "Toms", "Hits" };
        const int current = proc.getChoice (D::firstPadSoundChoice + pad).getIndex();
        for (int cat = 0; cat < 4; ++cat)
        {
            juce::PopupMenu sub;
            for (int i = 0; i < sounds::count; ++i)
                if ((int) sounds::info (i).category == cat)
                    sub.addItem (i + 1, sounds::info (i).name, true, i == current);
            m.addSubMenu (groups[cat], sub);
        }
        m.addSeparator();
        const auto userName = proc.getSampleName (pad);
        m.addItem (D::userSound + 1, userName.isNotEmpty() ? gk::tr ("Sample : ", "Sample: ") + userName : gk::tr ("Sample (aucun charg\xc3\xa9)", "Sample (none loaded)"), true, current == D::userSound);
        // MY SOUNDS: the user's library (Music/Hands Up/My Sounds), one sub-menu per sub-folder
        const auto mine = HandsUpProcessor::mySounds();
        const auto root = HandsUpProcessor::mySoundsFolder();
        juce::PopupMenu my;
        std::map<juce::String, juce::PopupMenu> folders;
        for (int k = 0; k < mine.size(); ++k)
        {
            const auto& f = mine.getReference (k);
            const bool same = f.getFileNameWithoutExtension() == userName && current == D::userSound;
            if (f.getParentDirectory() == root)
                my.addItem (2000 + k, f.getFileNameWithoutExtension(), true, same);
            else
                folders[f.getParentDirectory().getFileName()].addItem (2000 + k, f.getFileNameWithoutExtension(), true, same);
        }
        for (auto& [name, sub] : folders)
            my.addSubMenu (name, sub);
        if (mine.isEmpty())
            my.addItem (-1, gk::tr ("(vide : d\xc3\xa9pose tes sons sur un pad, ou ajoute-les ci-dessous)", "(empty: drop your sounds on a pad, or add them below)"), false);
        my.addSeparator();
        my.addItem (1002, gk::tr ("Ajouter des sons...", "Add sounds..."));
        my.addItem (1003, gk::tr ("Ouvrir le dossier My Sounds", "Open the My Sounds folder"));
        m.addSubMenu ("My Sounds", my);
        m.addItem (1000, gk::tr ("Charger un fichier audio...", "Load an audio file..."));
        if (userName.isNotEmpty())
            m.addItem (1001, gk::tr ("Retirer le sample", "Clear the sample"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<Pad> (this)] (int r)
        {
            if (safe == nullptr || r == 0)
                return;
            if (r >= 2000)
            {
                const auto mine = HandsUpProcessor::mySounds();
                if (r - 2000 < mine.size())
                    safe->load (mine[r - 2000]);
            }
            else if (r == 1002)
                safe->chooseToAdd();
            else if (r == 1003)
            {
                const auto root = HandsUpProcessor::mySoundsFolder();
                root.createDirectory();
                root.revealToUser();
            }
            else if (r == 1000)
                safe->choose();
            else if (r == 1001)
            {
                safe->proc.clearSample (safe->pad);
                safe->repaint();
            }
            else
                safe->soundAttach.setValueAsCompleteGesture ((float) (r - 1));
        });
    }

    /** Several files at once: into MY SOUNDS, the first one on this pad. */
    void chooseToAdd()
    {
        chooser = std::make_unique<juce::FileChooser> (gk::tr ("Ajouter des sons \xc3\xa0 My Sounds", "Add sounds to My Sounds"), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems,
                              [safe = juce::Component::SafePointer<Pad> (this)] (const juce::FileChooser& fc)
                              {
                                  if (safe != nullptr)
                                      safe->addAndLoad (fc.getResults());
                              });
    }

    void choose()
    {
        chooser = std::make_unique<juce::FileChooser> (gk::tr ("Charger un sample sur le pad ", "Load a sample on pad ") + juce::String (pad + 1), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe = juce::Component::SafePointer<Pad> (this)] (const juce::FileChooser& fc)
                              {
                                  if (safe != nullptr && fc.getResult().existsAsFile())
                                      safe->addAndLoad ({ fc.getResult() });
                              });
    }

    HandsUpProcessor& proc;
    const int pad;
    const gk::Palette& palette;
    juce::ParameterAttachment onAttach, soundAttach;
    std::unique_ptr<Chip> chop;
    std::unique_ptr<juce::FileChooser> chooser;
    void setRolling (bool on)
    {
        if (on == rolling)
            return;
        rolling = on;
        auto& dsp = proc.getHandsUpDsp();
        const int bit = 1 << pad;
        dsp.setPadHold (on ? (dsp.getPadHold() | bit) : (dsp.getPadHold() & ~bit));
        repaint();
    }

    int hits = 0;
    float flash = 0.0f, shownFlash = 0.0f;
    bool dragOver = false, rolling = false, shownRolling = false, hover = false;
    juce::String status;
    double statusLeft = 0.0;
};

//==============================================================================
/** RENDER: a click renders the build (off the audio thread) to ~/Music/Hands
    Up; then the handle drags the WAV into the DAW. The MIDI handle: the same
    render, its roll as a MIDI file (one note per hit and pad). */
class HandsUpEditor::RenderHandle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    RenderHandle (HandsUpProcessor& p, const gk::Palette& pal, bool asMidi = false) : proc (p), palette (pal), midi (asMidi)
    {
        if (midi)
            setTooltip (gk::tr ("MIDI : le rendu en clip pour Hands Up lui-m\xc3\xaame (la touche tenue jusqu'au drop, la molette de modulation qui monte quand AUTO RISE est coup\xc3\xa9) : "
                                "clique pour lancer le rendu, puis glisse-le sur la piste de Hands Up. Le roll pour un drum rack : le _drums.mid \xc3\xa0 c\xc3\xb4t\xc3\xa9, dans Musique/Hands Up.",
                                "MIDI: the render as a clip for Hands Up itself (the key held until the drop, the mod wheel rising when AUTO RISE is off): "
                                "click to render, then drag it onto Hands Up's track. The roll for a drum rack: the _drums.mid beside it, in Music/Hands Up."));
        else
            setTooltip (gk::tr ("RENDER : rend la mont\xc3\xa9" "e telle que r\xc3\xa9gl\xc3\xa9" "e (mesures, queue et mode dans FX > RENDER) au tempo de l'h\xc3\xb4te, drop et queues compris, "
                                "en WAV 24 bits dans Musique/Hands Up (avec son MIDI). Puis glisse cette poign\xc3\xa9" "e dans ton DAW.",
                                "RENDER: renders the build as set (bars, tail and mode in FX > RENDER) at the host's tempo, drop and tails included, "
                                "to a 24-bit WAV in Music/Hands Up (and its MIDI). Then drag this handle into your DAW."));
        setTitle (midi ? "MIDI" : "Render");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    std::function<void()> onDragOut;

    void update (double dt)
    {
        const bool r = proc.isRendering();
        const auto f = midi ? proc.getLastMidi() : proc.getLastRender();
        if (r != wasRendering || f != file)
        {
            wasRendering = r;
            file = f;
            repaint();
        }
        if (r)
        {
            spin += dt;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.5f);
        const bool ready = file.existsAsFile() && ! wasRendering;
        g.setColour (palette (ready ? yellow : ink).withMultipliedBrightness (isMouseOver() ? 1.12f : 1.0f));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (palette (ready ? ink : yellow));
        g.drawRoundedRectangle (b.reduced (1.0f), 10.0f, 2.0f);
        g.setFont (font (13.0f, 0.1f));
        g.setColour (palette (ready ? ink : yellow));
        const juce::String word = midi ? "MIDI" : "RENDER";
        if (wasRendering)
        {
            const int dots = (int) std::fmod (spin * 4.0, 4.0);
            g.drawText (midi ? word : word + juce::String::repeatedString (".", dots), b, juce::Justification::centred);
            return;
        }
        if (ready)
        {
            // a grip, then DRAG
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 2; ++j)
                    g.fillEllipse (b.getX() + (midi ? 6.0f : 9.0f) + 5.0f * (float) j, b.getCentreY() - 7.0f + 6.0f * (float) i, 3.0f, 3.0f);
            g.drawText (midi ? "MIDI" : "DRAG WAV", b.withTrimmedLeft (midi ? 12.0f : 16.0f), juce::Justification::centred);
        }
        else
            g.drawText (word, b, juce::Justification::centred);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { dragged = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged || e.getDistanceFromDragStart() < 6 || ! file.existsAsFile() || wasRendering)
            return;
        dragged = true;
        if (onDragOut)
            onDragOut();
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragged || ! contains (e.getPosition()))
            return;
        if (e.mods.isPopupMenu() && file.existsAsFile())
        {
            file.revealToUser();
            return;
        }
        proc.startRender();
        update (0.0);
    }

private:
    HandsUpProcessor& proc;
    const gk::Palette& palette;
    const bool midi;
    juce::File file;
    bool wasRendering = false, dragged = false;
    double spin = 0.0;
};

//==============================================================================
/** The sequencer: one line per pad (SNARE, CLAP, TOM, SAMPLE), 16 steps
    each, always in view. Click a step to switch it on or off (drag across:
    several), drag up or down for its velocity; right-drag sets its chance to
    play (a right-click alone: 100, 75, 50, 25 %). A line's name: a menu
    (generate, fill, clear, copy) and its pad on / off. The playing step
    lights up (when its pattern is the one shown); the beats grouped by four. */
class HandsUpEditor::StepGrid final : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
{
public:
    /** An audio file dropped on a line: loaded on that line's pad (and copied into MY SOUNDS). */
    std::function<void (int line, const juce::Array<juce::File>&)> onFilesDropped;
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (const auto& f : files)
            if (isAudioFile (f))
                return true;
        return false;
    }
    void fileDragMove (const juce::StringArray&, int, int y) override
    {
        const int l = lineAt ((float) y);
        if (l != dropLine)
        {
            dropLine = l;
            repaint();
        }
    }
    void fileDragExit (const juce::StringArray&) override
    {
        dropLine = -1;
        repaint();
    }
    void filesDropped (const juce::StringArray& files, int, int y) override
    {
        dropLine = -1;
        juce::Array<juce::File> audio;
        for (const auto& f : files)
            if (isAudioFile (f))
                audio.add (juce::File (f));
        if (onFilesDropped != nullptr && ! audio.isEmpty())
            onFilesDropped (lineAt ((float) y), audio);
        repaint();
    }
    StepGrid (HandsUpProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        setTooltip (gk::tr ("Une ligne par pad : chaque pad son propre rythme. Clique un pas pour l'allumer ou l'\xc3\xa9teindre (en glissant : plusieurs), "
                            "glisse vers le haut ou le bas pour sa v\xc3\xa9locit\xc3\xa9, glisse avec le clic droit pour sa chance de jouer (clic droit : 100, 75, 50, 25 %). "
                            "La lumi\xc3\xa8re devant le nom d'une ligne : la ligne (son pad) allum\xc3\xa9" "e ou \xc3\xa9teinte ; clique le nom : g\xc3\xa9n\xc3\xa9rer, remplir, vider, copier. D\xc3\xa9pose un fichier audio sur une ligne : il joue sur ce pad. "
                            "Avec SEQ allum\xc3\xa9, les lignes remplacent RAMP, \xc3\xa0 DIV et FEEL (FX > ROLL) ; LENGTH encha\xc3\xaene les patterns",
                            "One line per pad: each pad its own rhythm. Click a step to switch it on or off (drag across: several), "
                            "drag up or down for its velocity, right-drag for its chance to play (right-click: 100, 75, 50, 25 %). "
                            "The light before a line's name: the line (its pad) on or off; click the name: generate, fill, clear, copy. Drop an audio file on a line: it plays on that pad. "
                            "With SEQ on the lines replace RAMP, at DIV and FEEL (FX > ROLL); LENGTH chains the patterns"));
        setTitle ("Steps");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void update (double dt)
    {
        const auto& t = proc.getHandsUpDsp().telemetry;
        const int s = t.seqPattern.load() == pattern() ? t.step.load() : -1;
        const bool on = proc.getSwitch (D::seqSwitch).get();
        int mask = 0;
        for (int l = 0; l < D::numPads; ++l)
            mask |= proc.getSwitch (D::firstPadSwitch + l).get() ? 1 << l : 0;
        if (s != step || on != seqOn || mask != padsOn)
        {
            if (s != step && s >= 0)
                flash = 1.0f;
            step = s;
            seqOn = on;
            padsOn = mask;
            repaint();
        }
        if (flash > 0.0f)
        {
            flash = juce::jmax (0.0f, flash - (float) dt * 8.0f);
            dirty = true;
        }
    }
    bool takeDirty() noexcept { return std::exchange (dirty, false); }

    void paint (juce::Graphics& g) override
    {
        auto& dsp = proc.getHandsUpDsp();
        const int pat = pattern();
        for (int l = 0; l < D::numPads; ++l)
        {
            const bool padOn = (padsOn & (1 << l)) != 0;
            // the line's name (a menu)
            auto name = labelArea (l);
            g.setColour (palette (padOn ? panelPurple : ink));
            g.fillRoundedRectangle (name, 5.0f);
            // its on / off light (a click: the pad on or off)
            const auto led = ledArea (l);
            g.setColour (palette (padOn ? yellow : ink));
            g.fillEllipse (led);
            g.setColour (palette (padOn ? ink : white).withAlpha (padOn ? 0.6f : 0.35f));
            g.drawEllipse (led, 1.2f);
            g.setFont (font (10.5f, 0.08f));
            g.setColour (palette (padOn ? yellow : white).withAlpha (padOn ? 1.0f : 0.4f));
            g.drawText (juce::String (l + 1) + " " + padTitles[l], name.withTrimmedLeft (led.getRight() + 3.0f).reduced (2.0f, 0.0f),
                        juce::Justification::centredLeft);
            if (l == dropLine) // a file dragged over this line
            {
                g.setColour (palette (yellow));
                g.drawRoundedRectangle (juce::Rectangle<float> (0.0f, name.getY(), (float) getWidth(), name.getHeight()).reduced (0.5f), 4.0f, 1.5f);
                g.setFont (font (10.0f, 0.08f));
                g.drawText (gk::tr ("L\xc3\x82" "CHE : CHARGER SUR LE PAD ", "DROP: LOAD ON PAD ") + juce::String (l + 1), juce::Rectangle<float> (0.0f, name.getY(), (float) getWidth() - 8.0f, name.getHeight()),
                            juce::Justification::centredRight);
            }
            for (int s = 0; s < 16; ++s)
            {
                const auto cell = cellArea (l, s);
                const float v = dsp.getLaneStep (l, pat, s);
                const float chance = dsp.getLaneChance (l, pat, s);
                const bool playing = s == step && step >= 0 && seqOn;
                g.setColour (palette (s % 4 == 0 ? panelPurple.brighter (0.15f) : panelPurple).withAlpha (padOn ? 1.0f : 0.5f));
                g.fillRoundedRectangle (cell, 4.0f);
                if (v > 0.0f)
                {
                    // the velocity: a fill from the bottom (a step that may not play: paler)
                    auto fill = cell.withTrimmedTop (cell.getHeight() * (1.0f - (0.35f + 0.65f * v)));
                    const float a = (0.35f + 0.65f * chance) * (padOn ? 1.0f : 0.4f);
                    g.setColour (seqOn ? palette (yellow).withMultipliedBrightness (0.7f + 0.3f * v).withAlpha (a) : palette (white).withAlpha (0.3f * a));
                    g.fillRoundedRectangle (fill, 4.0f);
                }
                if (chance < 0.995f && v > 0.0f)
                {
                    g.setFont (font (9.0f, 0.0f));
                    g.setColour (palette (seqOn ? ink : white).withAlpha (0.85f));
                    g.drawText (juce::String (juce::roundToInt (chance * 100.0f)) + "%", cell, juce::Justification::centred);
                }
                if (playing)
                {
                    g.setColour (palette (white).withAlpha (0.18f + 0.5f * (v > 0.0f && padOn ? flash : 0.2f)));
                    g.fillRoundedRectangle (cell, 4.0f);
                }
            }
        }
        // the step numbers' lights, above
        for (int s = 0; s < 16; ++s)
        {
            const auto c = cellArea (0, s);
            const auto led = juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ c.getCentreX(), 4.0f });
            g.setColour (palette (s == step && seqOn ? yellow : white.withAlpha (s % 4 == 0 ? 0.25f : 0.1f)));
            g.fillEllipse (led);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = false;
        chanceEdit = e.mods.isPopupMenu() || e.mods.isAltDown();
        downLine = lineAt (e.position.y);
        downStep = e.position.x < labelArea (0).getRight() + 2.0f ? -1 : stepAt (e.position.x);
        if (downStep < 0)
        {
            if (! chanceEdit && e.position.x < ledArea (downLine).getRight() + 4.0f)
                togglePad (downLine);
            else
                lineMenu (downLine);
            return;
        }
        auto& dsp = proc.getHandsUpDsp();
        startValue = chanceEdit ? dsp.getLaneChance (downLine, pattern(), downStep) : dsp.getLaneStep (downLine, pattern(), downStep);
        paintMode = -1;
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (downStep < 0 || (! dragged && e.getDistanceFromDragStart() < 4))
            return;
        auto& dsp = proc.getHandsUpDsp();
        const auto off = e.getOffsetFromDragStart();
        if (! dragged)
        {
            dragged = true;
            // across: paint the steps of this line on (or off); up / down: the value
            if (! chanceEdit && std::abs (off.x) > std::abs (off.y))
                paintMode = startValue > 0.0f ? 0 : 1;
        }
        if (paintMode >= 0)
        {
            const int s = stepAt (e.position.x);
            if (paintMode == 0)
                dsp.setLaneStep (downLine, pattern(), s, 0.0f);
            else if (dsp.getLaneStep (downLine, pattern(), s) <= 0.0f)
                dsp.setLaneStep (downLine, pattern(), s, s % 4 == 0 ? 1.0f : 0.75f);
            dsp.setLaneStep (downLine, pattern(), downStep, paintMode == 0 ? 0.0f : juce::jmax (startValue, 0.75f));
        }
        else
        {
            float v = juce::jlimit (0.0f, 1.0f, (startValue <= 0.0f && ! chanceEdit ? 0.5f : startValue) - (float) off.y / 60.0f);
            if (chanceEdit)
                dsp.setLaneChance (downLine, pattern(), downStep, juce::jmax (0.05f, std::round (v * 20.0f) / 20.0f)); // 5 % steps
            else
                dsp.setLaneStep (downLine, pattern(), downStep, v < 0.05f ? 0.0f : juce::jmax (0.1f, v));
        }
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (dragged || downStep < 0)
            return;
        auto& dsp = proc.getHandsUpDsp();
        if (chanceEdit)
        {
            // 100 -> 75 -> 50 -> 25 -> 100 %
            const float c = dsp.getLaneChance (downLine, pattern(), downStep);
            dsp.setLaneChance (downLine, pattern(), downStep, c > 0.8f ? 0.75f : (c > 0.55f ? 0.5f : (c > 0.3f ? 0.25f : 1.0f)));
        }
        else
            dsp.setLaneStep (downLine, pattern(), downStep, startValue > 0.0f ? 0.0f : (downStep % 4 == 0 ? 1.0f : 0.75f));
        repaint();
    }

private:
    int pattern() const { return proc.getChoice (D::seqPatternChoice).getIndex(); }
    static constexpr float labelW = 74.0f, top = 10.0f, rowGap = 3.0f;
    float rowHeight() const { return ((float) getHeight() - top - rowGap * (D::numPads - 1)) / (float) D::numPads; }
    juce::Rectangle<float> labelArea (int l) const { return { 0.0f, top + (float) l * (rowHeight() + rowGap), labelW, rowHeight() }; }
    juce::Rectangle<float> cellArea (int l, int s) const
    {
        // 4 groups of 4, a wider gap between the groups
        const float groupGap = 9.0f, gap = 3.0f, x0 = labelW + 8.0f;
        const float w = ((float) getWidth() - x0 - 3.0f * groupGap - 12.0f * gap) / 16.0f;
        const float x = x0 + (float) s * (w + gap) + (float) (s / 4) * (groupGap - gap);
        return { x, labelArea (l).getY(), w, rowHeight() };
    }
    int stepAt (float x) const
    {
        for (int s = 0; s < 16; ++s)
            if (x < cellArea (0, s).getRight() + 1.5f)
                return s;
        return 15;
    }
    juce::Rectangle<float> ledArea (int l) const
    {
        const auto a = labelArea (l);
        const float d = juce::jmin (11.0f, a.getHeight() - 4.0f);
        return juce::Rectangle<float> (d, d).withCentre ({ a.getX() + 4.0f + d * 0.5f, a.getCentreY() });
    }
    void togglePad (int l)
    {
        auto& sw = proc.getSwitch (D::firstPadSwitch + l);
        sw.beginChangeGesture();
        sw.setValueNotifyingHost (sw.get() ? 0.0f : 1.0f);
        sw.endChangeGesture();
        padsOn ^= 1 << l;
        repaint();
    }
    int lineAt (float y) const { return juce::jlimit (0, D::numPads - 1, (int) ((y - top) / (rowHeight() + rowGap))); }

    void lineMenu (int l)
    {
        auto& dsp = proc.getHandsUpDsp();
        juce::PopupMenu m;
        const bool on = proc.getSwitch (D::firstPadSwitch + l).get();
        m.addSectionHeader (juce::String (l + 1) + " " + padTitles[l] + " (pattern " + juce::String::charToString ((juce::juce_wchar) ('A' + pattern())) + ")");
        m.addItem (1, gk::tr ("Pad allum\xc3\xa9", "Pad on"), true, on);
        m.addSeparator();
        m.addItem (2, gk::tr ("G\xc3\xa9n\xc3\xa9rer cette ligne", "Generate this line"));
        m.addItem (3, gk::tr ("Remplir", "Fill"));
        m.addItem (4, gk::tr ("Vider", "Clear"));
        for (int k = 0; k < D::numPads; ++k)
            if (k != l)
                m.addItem (10 + k, gk::tr ("Copier la ligne ", "Copy line ") + juce::String (k + 1) + " (" + padTitles[k] + ")");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (labelArea (l).toNearestInt())),
                         [this, l, &dsp] (int id)
                         {
                             const int pat = pattern();
                             if (id == 1)
                                 togglePad (l);
                             else if (id == 2)
                             {
                                 juce::Random rng;
                                 dsp.generateLane (l, pat, proc.generatorStyle.load(), rng);
                             }
                             else if (id == 3 || id == 4)
                                 dsp.fillLane (l, pat, id == 3);
                             else if (id >= 10)
                                 for (int s = 0; s < 16; ++s)
                                 {
                                     dsp.setLaneStep (l, pat, s, dsp.getLaneStep (id - 10, pat, s));
                                     dsp.setLaneChance (l, pat, s, dsp.getLaneChance (id - 10, pat, s));
                                 }
                             repaint();
                         });
    }

    HandsUpProcessor& proc;
    const gk::Palette& palette;
    int step = -1, downStep = -1, downLine = 0, padsOn = 1, paintMode = -1, dropLine = -1;
    bool seqOn = false, dragged = false, dirty = false, chanceEdit = false;
    float flash = 0.0f, startValue = 0.0f;
};

//==============================================================================
/** A small flat button (pattern letters, CLEAR, FILL, GENERATE, the style
    arrows): `lit` draws it yellow. */
class HandsUpEditor::FlatButton final : public juce::Button
{
public:
    FlatButton (juce::String text, const gk::Palette& p, bool big = false) : juce::Button (text), palette (p), large (big)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    std::function<bool()> lit, dot; // dot: a small light (the pattern playing now)
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.5f);
        const bool on = (lit && lit()) || large;
        g.setColour (palette (on ? yellow : ink).withMultipliedBrightness (over ? 1.12f : 1.0f).withMultipliedBrightness (down ? 0.85f : 1.0f));
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (palette (on ? ink : white.withAlpha (0.3f)));
        g.drawRoundedRectangle (b.reduced (0.75f), 8.0f, 1.5f);
        g.setColour (palette (on ? ink : white.withAlpha (0.8f)));
        auto text = b;
        if (large)
        {
            // a die
            const auto die = text.removeFromLeft (b.getHeight()).reduced (6.0f);
            g.drawRoundedRectangle (die, 3.0f, 1.6f);
            const float d = die.getWidth() * 0.18f;
            for (const auto& pt : { die.getCentre(), die.getTopLeft().translated (d * 1.4f, d * 1.4f), die.getBottomRight().translated (-d * 1.4f, -d * 1.4f) })
                g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (pt));
        }
        g.setFont (font (large ? 13.0f : 11.5f, 0.1f));
        g.drawText (getButtonText(), text, juce::Justification::centred);
        if (dot && dot())
        {
            g.setColour (palette (on ? ink : yellow));
            g.fillEllipse (b.getRight() - 7.0f, b.getY() + 3.0f, 4.0f, 4.0f);
        }
    }

private:
    const gk::Palette& palette;
    const bool large;
};

//==============================================================================
/** A flat horizontal slider for a knob parameter (SWING, HUMAN under the
    steps): drag across, double-click for its default; its value in percent. */
class HandsUpEditor::BarSlider final : public juce::Component, public juce::SettableTooltipClient
{
public:
    BarSlider (juce::RangedAudioParameter& p, juce::String label, juce::String tip, const gk::Palette& pal)
        : param (p), text (std::move (label)), palette (pal), attach (p, [this] (float) { repaint(); }, nullptr)
    {
        setTooltip (tip);
        setTitle (text);
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        attach.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float v = param.getValue();
        g.setColour (palette (ink));
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (palette (yellow).withAlpha (v > 0.0f ? 0.85f : 0.0f));
        g.fillRoundedRectangle (b.reduced (2.0f).withWidth (juce::jmax (0.0f, (b.getWidth() - 4.0f) * v)), 6.0f);
        g.setColour (palette (white).withAlpha (0.25f));
        g.drawRoundedRectangle (b, 8.0f, 1.0f);
        const float plain = param.convertFrom0to1 (v);
        g.setFont (font (11.0f, 0.1f));
        g.setColour (palette (v > 0.5f ? ink : white));
        g.drawText (text + "  " + juce::String (juce::roundToInt (plain * 100.0f)) + " %", b, juce::Justification::centred);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        attach.beginGesture();
        setFrom (e.position.x);
    }
    void mouseDrag (const juce::MouseEvent& e) override { setFrom (e.position.x); }
    void mouseUp (const juce::MouseEvent&) override { attach.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        attach.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue()));
    }

private:
    void setFrom (float x)
    {
        const float v = juce::jlimit (0.0f, 1.0f, (x - 3.0f) / juce::jmax (1.0f, (float) getWidth() - 6.0f));
        attach.setValueAsPartOfGesture (param.convertFrom0to1 (v));
    }
    juce::RangedAudioParameter& param;
    const juce::String text;
    const gk::Palette& palette;
    juce::ParameterAttachment attach;
};

//==============================================================================
/** The advanced panel, four pages: FX (the five effects: switch, amount,
    curve; the reverb and the riser), ROLL (swing, feel, velocity, the ramp,
    the sequencer), PADS (pitch, decay, tone, gain, pan of each pad), RENDER. */
class HandsUpEditor::FxPanel final : public juce::Component
{
public:
    FxPanel (HandsUpProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        // (its tabs are the editor's, on top of the centre panel)
        for (int i = 0; i < 5; ++i)
        {
            pages.push_back (std::make_unique<juce::Component>());
            addChildComponent (*pages.back());
        }
        buildFx (*pages[0]);
        buildRoll (*pages[1]);
        buildPads (*pages[2]);
        buildMix (*pages[3]);
        buildRender (*pages[4]);
        setPage (0);
    }

    void setPage (int i)
    {
        page = i;
        for (int k = 0; k < (int) pages.size(); ++k)
            pages[(size_t) k]->setVisible (k == i);
        repaint();
    }

    void resized() override
    {
        for (auto& pg : pages)
            pg->setBounds (0, 4, getWidth(), getHeight() - 4);
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (palette (purple));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (palette (deep).withAlpha (0.6f));
        g.fillRoundedRectangle (b, 14.0f);
        g.setColour (palette (yellow).withAlpha (0.6f));
        g.drawRoundedRectangle (b.reduced (1.0f), 14.0f, 2.0f);
        // section titles
        g.setFont (font (10.5f, 0.14f));
        for (const auto& [text, at] : titles[(size_t) page])
        {
            g.setColour (palette (yellow).withAlpha (0.8f));
            g.drawText (text, at.translated (0, 4), juce::Justification::centredLeft);
        }
    }

private:
    gk::SmallKnob& knob (juce::Component& parent, int k, juce::Rectangle<int> at, juce::String caption = {}, juce::Colour c = yellow)
    {
        const auto& spec = proc.getConfig().knobs[(size_t) k];
        knobs.push_back (std::make_unique<gk::SmallKnob> (proc.getKnob (k), palette, caption.isNotEmpty() ? caption : spec.caption, c));
        parent.addAndMakeVisible (*knobs.back());
        knobs.back()->setBounds (at);
        return *knobs.back();
    }
    void selector (juce::Component& parent, int c, juce::String caption, juce::Rectangle<int> at, juce::String tip = {})
    {
        selectors.push_back (std::make_unique<gk::ChoiceSelector> (proc.getChoice (c), caption, yellow, palette));
        if (tip.isNotEmpty())
            selectors.back()->setTooltip (tip);
        parent.addAndMakeVisible (*selectors.back());
        selectors.back()->setBounds (at);
    }
    void chip (juce::Component& parent, int s, juce::String label, juce::Rectangle<int> at, juce::String tip)
    {
        chips.push_back (std::make_unique<Chip> (proc.getSwitch (s), label, tip, palette));
        parent.addAndMakeVisible (*chips.back());
        chips.back()->setBounds (at);
    }
    void title (int pg, juce::String text, juce::Rectangle<int> at) { titles[(size_t) pg].push_back ({ text, at }); }

    void buildFx (juce::Component& pg)
    {
        // the five effects, one row each: ON, AMOUNT, CURVE
        struct Row { int sw, amount, curve; const char* name; juce::String tip; };
        const Row rows[] {
            { D::hpfSwitch, D::hpfAmountKnob, D::hpfCurveChoice, "FILTER",
              gk::tr ("Passe-haut de 20 Hz \xc3\xa0 800 Hz avec la mont\xc3\xa9" "e (en downlifter : un passe-bas qui se ferme)",
                      "High-pass 20 Hz to 800 Hz with the build (the downlifter: a low-pass closing)") },
            { D::pitchSwitch, D::pitchDepthKnob, D::pitchCurveChoice, "PITCH",
              gk::tr ("Les coups montent en hauteur avec la mont\xc3\xa9" "e, jusqu'\xc3\xa0 la profondeur (12 demi-tons, jusqu'\xc3\xa0 24)",
                      "The hits rise in pitch with the build, up to the depth (12 semitones, up to 24)") },
            { D::reverbSwitch, D::reverbAmountKnob, D::reverbCurveChoice, "REVERB",
              gk::tr ("Reverb et \xc3\xa9" "cho : de 5 % \xc3\xa0 60 % avec la mont\xc3\xa9" "e, la queue plus longue ; elles r\xc3\xa9sonnent apr\xc3\xa8s le drop",
                      "Reverb and echo: 5 % to 60 % with the build, the decay longer; they ring on after the drop") },
            { D::noiseSwitch, D::noiseAmountKnob, D::noiseCurveChoice, "NOISE",
              gk::tr ("Un souffle de bruit blanc, son filtre qui s'ouvre, jusqu'\xc3\xa0 -12 dB",
                      "A white-noise whoosh, its filter opening, up to -12 dB") },
            { D::riserSwitch, D::riserAmountKnob, D::riserCurveChoice, "RISER",
              gk::tr ("Un supersaw qui monte d'une octave au fil de la mont\xc3\xa9" "e, depuis sa KEY",
                      "A supersaw rising one octave over the build, from its KEY") },
        };
        title (0, gk::tr ("EFFETS", "EFFECTS"), { 16, 0, 200, 14 });
        for (int i = 0; i < 5; ++i)
        {
            const int y = 16 + i * 52;
            chip (pg, rows[i].sw, rows[i].name, { 10, y + 14, 66, 24 }, rows[i].tip);
            knob (pg, rows[i].amount, { 78, y - 2, 52, 56 }, rows[i].amount == D::pitchDepthKnob ? "DEPTH" : "AMOUNT");
            knob (pg, D::firstStartKnob + i, { 132, y - 2, 52, 56 }, "START");
            selector (pg, rows[i].curve, "CURVE", { 188, y + 6, 86, 38 },
                      gk::tr ("Comment cet effet suit la mont\xc3\xa9" "e : LINEAR, EXPONENTIAL (d\xc3\xa9part lent), TENSION (lent, puis tr\xc3\xa8s rapide \xc3\xa0 la fin), EARLY (rapide, puis se pose), "
                              "S-CURVE (lent, rapide, lent), STEPS (quatre marches), WOBBLE (des vagues en montant)",
                              "How this effect follows the build: LINEAR, EXPONENTIAL (slow start), TENSION (slow, then very fast at the end), EARLY (fast, then settling), "
                              "S-CURVE (slow, fast, slow), STEPS (four stairs), WOBBLE (waves on the way up)"));
        }
        title (0, "REVERB", { 284, 0, 160, 14 });
        knob (pg, D::reverbSizeKnob, { 280, 16, 60, 64 });
        knob (pg, D::reverbDecayKnob, { 346, 16, 60, 64 });
        title (0, "RISER", { 284, 92, 160, 14 });
        knob (pg, D::riserVoicesKnob, { 280, 108, 60, 64 });
        knob (pg, D::riserDetuneKnob, { 346, 108, 60, 64 });
        knob (pg, D::riserOctaveKnob, { 280, 170, 60, 60 }, "OCTAVE");
        selector (pg, D::riserKeyChoice, "KEY", { 346, 180, 60, 38 },
                  gk::tr ("La note du riser : NOTE = la touche que tu joues (joue dans la tonalit\xc3\xa9 de ton morceau), ou une note fixe. Il part de l\xc3\xa0 (dans OCTAVE) et monte d'une octave",
                          "The riser's note: NOTE = the key you play (play in your track's key), or a fixed note. It starts there (in OCTAVE) and rises an octave"));
        knob (pg, D::pumpKnob, { 280, 232, 60, 60 }, "PUMP");
        knob (pg, D::volumeKnob, { 346, 232, 60, 60 }, "VOLUME", white);
    }

    void buildRoll (juce::Component& pg)
    {
        title (1, "FEEL", { 16, 0, 200, 14 });
        knob (pg, D::swingKnob, { 10, 14, 64, 66 });
        knob (pg, D::humanKnob, { 90, 14, 64, 66 });
        knob (pg, D::freeRateKnob, { 170, 14, 64, 66 }, "FREE RATE");
        knob (pg, D::velStartKnob, { 250, 14, 64, 66 });
        knob (pg, D::velEndKnob, { 330, 14, 64, 66 });
        title (1, "RAMP", { 16, 90, 200, 14 });
        selector (pg, D::rampStyleChoice, "STYLE", { 12, 106, 90, 38 }, gk::tr ("RAMP : STEP (une division par palier, qui change sur les barres de mesure) ou SMOOTH (une acc\xc3\xa9l\xc3\xa9ration continue)",
                                                                              "RAMP: STEP (a division per stage, changing on the bar lines) or SMOOTH (a continuous speed-up)"));
        selector (pg, D::rampFromChoice, "FROM", { 110, 106, 80, 38 }, gk::tr ("RAMP : la premi\xc3\xa8re division", "RAMP: the first division"));
        selector (pg, D::rampTopChoice, "TOP", { 198, 106, 80, 38 }, gk::tr ("RAMP : la derni\xc3\xa8re division", "RAMP: the last division"));
        selector (pg, D::riseShapeChoice, "SHAPE", { 286, 106, 96, 38 }, gk::tr ("La courbe d'AUTO RISE : lin\xc3\xa9" "aire, exponentielle, tension", "AUTO RISE's curve: linear, exponential, tension"));
        title (1, gk::tr ("FIXED ET LE S\xc3\x89QUENCEUR", "FIXED AND THE SEQUENCER"), { 16, 160, 300, 14 });
        selector (pg, D::fixedDivChoice, "DIV", { 12, 176, 90, 38 }, gk::tr ("FIXED (et le s\xc3\xa9quenceur) : la division", "FIXED (and the sequencer): the division"));
        selector (pg, D::feelChoice, "FEEL", { 110, 176, 110, 38 }, gk::tr ("FIXED (et le s\xc3\xa9quenceur) : droit, en triolets ou point\xc3\xa9", "FIXED (and the sequencer): straight, triplet or dotted"));
    }

    void buildPads (juce::Component& pg)
    {
        for (int p = 0; p < D::numPads; ++p)
        {
            const int y = 2 + p * 66;
            title (2, juce::String (p + 1) + " " + padTitles[p], { 16, y + 24, 80, 14 });
            const D::PadKnob ks[] { D::padPitch, D::padDecay, D::padTone, D::padGain, D::padPan };
            for (int k = 0; k < 5; ++k)
                knob (pg, D::padKnob (p, ks[k]), { 96 + k * 64, y, 60, 64 }, {}, k == 3 ? white : yellow);
        }
    }

    void buildMix (juce::Component& pg)
    {
        title (3, gk::tr ("LES PADS", "THE PADS"), { 16, 0, 200, 14 });
        for (int p = 0; p < D::numPads; ++p)
        {
            knob (pg, D::padKnob (p, D::padGain), { 14 + p * 100, 16, 70, 72 }, juce::String (p + 1) + " " + padTitles[p], white);
            chip (pg, D::firstPadSwitch + p, "ON", { 26 + p * 100, 92, 46, 22 }, gk::tr ("Ce pad allum\xc3\xa9 ou \xc3\xa9teint", "This pad on or off"));
        }
        title (3, gk::tr ("LA MONT\xc3\x89" "E", "THE BUILD"), { 16, 128, 200, 14 });
        knob (pg, D::riserLevelKnob, { 14, 144, 70, 72 }, "RISER", white);
        chip (pg, D::riserSwitch, "ON", { 26, 220, 46, 22 }, gk::tr ("Le riser allum\xc3\xa9 ou \xc3\xa9teint (\xc3\xa9teint : le bruit seul)", "The riser on or off (off: the noise alone)"));
        knob (pg, D::noiseLevelKnob, { 114, 144, 70, 72 }, "NOISE", white);
        chip (pg, D::noiseSwitch, "ON", { 126, 220, 46, 22 }, gk::tr ("Le bruit allum\xc3\xa9 ou \xc3\xa9teint (\xc3\xa9teint : le riser seul)", "The noise on or off (off: the riser alone)"));
        knob (pg, D::impactLevelKnob, { 214, 144, 70, 72 }, "IMPACT", white);
        knob (pg, D::volumeKnob, { 314, 144, 70, 72 }, "MASTER", white);
    }

    void buildRender (juce::Component& pg)
    {
        title (4, "RENDER", { 16, 0, 200, 14 });
        selector (pg, D::renderBarsChoice, "BARS", { 14, 18, 90, 38 }, gk::tr ("La longueur de la mont\xc3\xa9" "e (le drop tombe sur la mesure suivante)", "The length of the build (the drop falls on the bar after it)"));
        selector (pg, D::renderTailChoice, "TAIL", { 112, 18, 90, 38 }, gk::tr ("Mesures apr\xc3\xa8s le drop : les queues de la reverb et de l'\xc3\xa9" "cho, l'impact", "Bars after the drop: the tails of the reverb and the echo, the impact"));
        selector (pg, D::renderModeChoice, "MODE", { 210, 18, 110, 38 }, gk::tr ("BUILD (une touche \xc3\xa0 partir de C3) ou DOWNLIFTER (une touche sous C3)", "BUILD (a key from C3 up) or DOWNLIFTER (a key below C3)"));
        title (4, gk::tr ("Au tempo de l'h\xc3\xb4te, WAV 24 bits, dans Musique/Hands Up :", "At the host's tempo, 24-bit WAV, in Music/Hands Up:"), { 16, 74, 420, 14 });
        title (4, gk::tr ("HandsUp_<preset>_<bpm>bpm_<bars>bars.wav, puis glisse la poign\xc3\xa9" "e.", "HandsUp_<preset>_<bpm>bpm_<bars>bars.wav, then drag the handle."), { 16, 92, 420, 14 });
        title (4, gk::tr ("Sans AUTO RISE, HYPE monte de 0 \xc3\xa0 1 pendant le rendu.", "Without AUTO RISE, HYPE rises from 0 to 1 over the render."), { 16, 110, 420, 14 });
        auto open = std::make_unique<FlatButton> (gk::tr ("OUVRIR LE DOSSIER", "OPEN THE FOLDER"), palette);
        open->onClick = []
        {
            auto f = HandsUpProcessor::renderFolder();
            f.createDirectory();
            f.revealToUser();
        };
        open->setBounds (14, 138, 150, 26);
        pg.addAndMakeVisible (*open);
        buttons.push_back (std::move (open));
    }

    HandsUpProcessor& proc;
    const gk::Palette& palette;
    std::vector<std::unique_ptr<FlatButton>> buttons;
    std::vector<std::unique_ptr<juce::Component>> pages;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    std::vector<std::unique_ptr<gk::ChoiceSelector>> selectors;
    std::vector<std::unique_ptr<Chip>> chips;
    std::array<std::vector<std::pair<juce::String, juce::Rectangle<int>>>, 5> titles;
    int page = 0;
};

//==============================================================================
HandsUpEditor::HandsUpEditor (HandsUpProcessor& p)
    : OneKnobEditor (p, makePalette(), HU_PRODUCT_NAME,
                     [&p] (gk::AudioFeatures& f, const gk::Palette& palette) { return std::make_unique<HypeMascot> (p, f, palette); }),
      proc (p)
{
    auto& pal = getPalette();
    setBackgroundCached (true);
    backdrop = std::make_unique<Backdrop> (pal);
    addToCanvas (*backdrop, { 0, 0, getBaseWidth(), getBaseHeight() });
    backdrop->toBack();

    // Hype on the left, HYPE big in the middle, the presets along the bottom
    placeMascotAndKnob ({ 16, 90, 180, 196 },
                        juce::Rectangle<int> (layout::knobSize, layout::knobSize).withCentre (layout::knobCentre.toInt()));
    getPresetBar().setBounds (287, 604, 286, 48);

    ring = std::make_unique<Ring> (p, pal);
    addToCanvas (*ring, layout::centrePanel.toNearestInt());

    // around HYPE: AUTO RISE, ROLL, ON BAR on the left; GAP, IMPACT, TAILS on the right
    struct Sel { int choice; const char* caption; juce::Rectangle<int> at; juce::String tip; };
    const Sel sels[] {
        { D::riseChoice, "AUTO RISE", { 220, 120, 68, 38 },
          gk::tr ("AUTO RISE : la mont\xc3\xa9" "e se fait toute seule sur 1 \xc3\xa0 16 mesures \xc3\xa0 partir de la note (Off : HYPE la pilote). "
                  "LOOP : jusqu'\xc3\xa0 la fin de la boucle de ton s\xc3\xa9quenceur, le drop tombe dessus ; si l'h\xc3\xb4te ne donne pas de boucle : 8 mesures",
                  "AUTO RISE: the build rises by itself over 1 to 16 bars from the note (Off: HYPE drives it). "
                  "LOOP: up to the end of your DAW's loop, the drop lands on it; if the host gives no loop: 8 bars") },
        { D::rollChoice, "ROLL", { 220, 166, 68, 38 },
          gk::tr ("RAMP : 1/4, 1/8, 1/16, 1/32 au fil de la mont\xc3\xa9" "e. FIXED : une seule division. FREE : une vitesse en Hz",
                  "RAMP: 1/4, 1/8, 1/16, 1/32 over the build. FIXED: one division. FREE: a rate in Hz") },
        { D::gapChoice, "GAP", { 552, 120, 68, 38 },
          gk::tr ("GAP : un silence complet juste avant le drop", "GAP: complete silence just before the drop") },
        { D::impactChoice, "IMPACT", { 552, 166, 68, 38 },
          gk::tr ("IMPACT : un son sur le drop : un crash, un gros kick, le crash \xc3\xa0 l'envers (qui finit sur le drop)",
                  "IMPACT: a sound on the drop: a crash, a big kick, the crash reversed (ending on the drop)") },
        // left, under Hype
        { D::riseShapeChoice, "SHAPE", { 20, 290, 84, 38 },
          gk::tr ("La courbe d'AUTO RISE : lin\xc3\xa9" "aire, exponentielle (d\xc3\xa9part lent), tension (lent, puis tr\xc3\xa8s rapide \xc3\xa0 la fin)",
                  "AUTO RISE's curve: linear, exponential (slow start), tension (slow, then very fast at the end)") },
        { D::downLengthChoice, "DOWN", { 108, 290, 84, 38 },
          gk::tr ("DOWNLIFTER (toute touche sous C3) : sa dur\xc3\xa9" "e", "DOWNLIFTER (any key below C3): its length") },
        { D::riserTypeChoice, "RISER", { 20, 334, 84, 38 },
          gk::tr ("Le son du riser : SUPERSAW (large, brillant), SQUARE (creux, 8 bits), SINE (pur), SIREN (un vibrato qui acc\xc3\xa9l\xc3\xa8re), HOOVER (une scie et son octave en dessous, \xc3\xa9pais), PULSE (qui s'affine en montant), CHORD (les voix sur un accord majeur), ORGAN (tirettes), WOBBLE (son niveau qui pulse de plus en plus vite), LASER (des zaps qui tombent, de plus en plus vite). Sa note : KEY",
                  "The riser's sound: SUPERSAW (wide, bright), SQUARE (hollow, 8-bit), SINE (pure), SIREN (a vibrato speeding up), HOOVER (a saw and its octave below, thick), PULSE (narrowing as it rises), CHORD (the voices on a major chord), ORGAN (drawbars), WOBBLE (its level throbbing faster), LASER (falling zaps, faster and faster). Its note: KEY") },
        { D::riserKeyChoice, "KEY", { 20, 372, 64, 38 },
          gk::tr ("La note du riser : NOTE = la touche que tu joues (C3 et au-dessus : un build ; sous C3 : un downlifter), ou une note fixe de C \xc3\xa0 B. Il part de l\xc3\xa0 (dans OCTAVE, FX) et monte d'une octave",
                  "The riser's note: NOTE = the key you play (C3 and up: a build; below C3: a downlifter), or a fixed note C to B. It starts there (in OCTAVE, FX) and rises an octave") },
        { D::noiseTypeChoice, "NOISE", { 108, 334, 84, 38 },
          gk::tr ("Le son du bruit : WASH (un filtre qui s'ouvre), SWEEP (une bande sifflante qui monte), DARK (un grondement grave), GATED (hach\xc3\xa9 par les coups du roll). On / off et quantit\xc3\xa9 : FX",
                  "The noise's sound: WASH (a filter opening), SWEEP (a whistling band rising), DARK (a low rumble), GATED (chopped by the roll's hits). On / off and amount: FX") },
        // RMX-like: what the build does at the drop; the pads' roll
        { D::padRollChoice, "PAD ROLL", { 220, 252, 68, 38 },
          gk::tr ("PAD ROLL : tiens un pad (\xc3\xa0 droite) et il roule sur le temps \xc3\xa0 cette vitesse, tout seul, mont\xc3\xa9" "e ou pas",
                  "PAD ROLL: hold a pad (on the right) and it rolls on the beat at this speed, on its own, building or not") },
        { D::releaseFxChoice, "RELEASE", { 552, 252, 68, 38 },
          gk::tr ("RELEASE FX : ce que fait le son de la mont\xc3\xa9" "e au drop. CUT (net), ECHO (il s'efface dans un \xc3\xa9" "cho), BRAKE (un arr\xc3\xaat de platine), SPIN (un backspin)",
                  "RELEASE FX: what the build's sound does at the drop. CUT (clean), ECHO (it fades into an echo), BRAKE (a turntable stop), SPIN (a backspin)") },
        // the sequencer's division
        { D::fixedDivChoice, "DIV", { 360, 424, 66, 38 },
          gk::tr ("La division du s\xc3\xa9quenceur (et de FIXED) ; son feel dans FX > ROLL", "The sequencer's division (and FIXED's); its feel in FX > ROLL") },
    };
    for (const auto& sl : sels)
    {
        selectors.push_back (std::make_unique<gk::ChoiceSelector> (p.getChoice (sl.choice), sl.caption, yellow, pal));
        selectors.back()->setTooltip (sl.tip);
        addToCanvas (*selectors.back(), sl.at);
    }
    struct C { int sw; const char* label; juce::Rectangle<int> at; juce::String tip; };
    const C cs[] {
        { D::dropOnBarSwitch, "ON BAR", { 220, 214, 68, 24 },
          gk::tr ("DROP ON BAR : le drop tombe sur le prochain temps 1, peu importe quand tu l\xc3\xa2" "ches",
                  "DROP ON BAR: the drop falls on the next beat 1, wherever you let go") },
        { D::keepTailsSwitch, "TAILS", { 552, 214, 68, 24 },
          gk::tr ("Garde les queues de reverb et d'\xc3\xa9" "cho pendant le GAP (sinon : silence complet)",
                  "Keep the reverb and echo tails during the GAP (otherwise: complete silence)") },
        { D::seqSwitch, "SEQ", { 156, 432, 56, 24 },
          gk::tr ("SEQ allum\xc3\xa9 : les pas ci-dessous remplacent RAMP (\xc3\xa0 DIV) ; LENGTH encha\xc3\xaene les patterns",
                  "SEQ on: the steps below replace RAMP (at DIV); LENGTH chains the patterns") },
        { D::riserSwitch, "RISER", { 90, 386, 50, 24 },
          gk::tr ("Le riser allum\xc3\xa9 ou \xc3\xa9teint (\xc3\xa9teint : le bruit seul). Son niveau : FX > MIX",
                  "The riser on or off (off: the noise alone). Its level: FX > MIX") },
        { D::noiseSwitch, "NOISE", { 144, 386, 50, 24 },
          gk::tr ("Le bruit allum\xc3\xa9 ou \xc3\xa9teint (\xc3\xa9teint : le riser seul). Son niveau : FX > MIX",
                  "The noise on or off (off: the riser alone). Its level: FX > MIX") },
    };
    for (const auto& c : cs)
    {
        chips.push_back (std::make_unique<Chip> (p.getSwitch (c.sw), c.label, c.tip, pal));
        addToCanvas (*chips.back(), c.at);
    }

    // the pads
    for (int i = 0; i < D::numPads; ++i)
    {
        pads.push_back (std::make_unique<Pad> (p, i, pal));
        addToCanvas (*pads.back(), { 642, 90 + i * 80, 204, 76 });
    }

    // the sequencer: patterns A..D, the step generator, CLEAR / FILL, the steps
    auto addButton = [this] (std::unique_ptr<FlatButton> b, juce::Rectangle<int> at) -> FlatButton&
    {
        addToCanvas (*b, at);
        buttons.push_back (std::move (b));
        return *buttons.back();
    };
    patternAttach = std::make_unique<juce::ParameterAttachment> (p.getChoice (D::seqPatternChoice), [this] (float)
    {
        for (auto& b : buttons)
            b->repaint();
        if (steps != nullptr)
            steps->repaint();
    }, nullptr);
    for (int i = 0; i < 4; ++i)
    {
        auto& b = addButton (std::make_unique<FlatButton> (juce::String::charToString ((juce::juce_wchar) ('A' + i)), pal), { 222 + i * 33, 432, 31, 24 });
        b.lit = [this, i] { return proc.getChoice (D::seqPatternChoice).getIndex() == i; };
        b.dot = [this, i]
        {
            const auto& t = proc.getHandsUpDsp().telemetry;
            return proc.getSwitch (D::seqSwitch).get() && t.step.load() >= 0 && t.seqPattern.load() == i;
        };
        b.setTooltip ("Pattern " + juce::String::charToString ((juce::juce_wchar) ('A' + i)) + gk::tr (" (4 patterns, automatisables ; le point : celui qui joue)", " (4 patterns, automatable; the dot: the one playing)"));
        b.onClick = [this, i] { patternAttach->setValueAsCompleteGesture ((float) i); };
    }
    // the generator's style: < NAME >
    auto& prev = addButton (std::make_unique<FlatButton> ("<", pal), { 442, 432, 24, 24 });
    prev.onClick = [this] { stepStyle (-1); };
    prev.setTooltip (gk::tr ("Le style du g\xc3\xa9n\xc3\xa9rateur", "The generator's style"));
    auto& name = addButton (std::make_unique<FlatButton> (styleName(), pal), { 468, 432, 98, 24 });
    name.setTooltip (gk::tr ("Le style du g\xc3\xa9n\xc3\xa9rateur : GROOVE, FOUR, GALLOP, BROKEN, TRAP, CRESCENDO (clic : le suivant)",
                             "The generator's style: GROOVE, FOUR, GALLOP, BROKEN, TRAP, CRESCENDO (click: the next one)"));
    name.onClick = [this] { stepStyle (1); };
    styleButton = &name;
    auto& next = addButton (std::make_unique<FlatButton> (">", pal), { 568, 432, 24, 24 });
    next.onClick = [this] { stepStyle (1); };
    next.setTooltip (gk::tr ("Le style du g\xc3\xa9n\xc3\xa9rateur", "The generator's style"));
    auto& gen = addButton (std::make_unique<FlatButton> ("GENERATE", pal, true), { 600, 428, 124, 32 });
    gen.setTooltip (gk::tr ("Un nouveau pattern dans le style choisi, sur le pattern en cours, toutes les lignes (allume SEQ) : ligne 1 dans le style, "
                            "ligne 2 un backbeat, ligne 3 un fill, ligne 4 quelques accents. Une seule ligne : clique son nom",
                            "A new pattern in the chosen style, on the current pattern, every line (switches SEQ on): line 1 in the style, "
                            "line 2 a backbeat, line 3 a fill, line 4 a few accents. One line only: click its name"));
    gen.onClick = [this]
    {
        proc.getHandsUpDsp().generatePattern (proc.getChoice (D::seqPatternChoice).getIndex(), proc.generatorStyle.load(), rng);
        static_cast<HypeMascot&> (getMascot()).react (HypeMascot::fistUp, 0.7);
        auto& seq = proc.getSwitch (D::seqSwitch);
        if (! seq.get())
        {
            seq.beginChangeGesture();
            seq.setValueNotifyingHost (1.0f);
            seq.endChangeGesture();
        }
        steps->repaint();
    };
    auto& clear = addButton (std::make_unique<FlatButton> ("CLEAR", pal), { 732, 432, 54, 24 });
    clear.setTooltip (gk::tr ("Tous les pas \xc3\xa9teints, toutes les lignes (une seule ligne : clique son nom)", "Every step off, every line (one line: click its name)"));
    clear.onClick = [this] { proc.getHandsUpDsp().fillPattern (proc.getChoice (D::seqPatternChoice).getIndex(), false); steps->repaint(); };
    auto& fill = addButton (std::make_unique<FlatButton> ("FILL", pal), { 790, 432, 54, 24 });
    fill.setTooltip (gk::tr ("Tous les pas allum\xc3\xa9s, v\xc3\xa9locit\xc3\xa9 max, toutes les lignes (une seule ligne : clique son nom)",
                             "Every step on, full velocity, every line (one line: click its name)"));
    fill.onClick = [this] { proc.getHandsUpDsp().fillPattern (proc.getChoice (D::seqPatternChoice).getIndex(), true); steps->repaint(); };

    steps = std::make_unique<StepGrid> (p, pal);
    steps->onFilesDropped = [this] (int line, const juce::Array<juce::File>& files)
    {
        if (line >= 0 && line < (int) pads.size())
            pads[(size_t) line]->addAndLoad (files);
    };
    addToCanvas (*steps, { 18, 462, 824, 84 });

    // under the steps: LENGTH, SWING, HUMAN
    {
        selectors.push_back (std::make_unique<gk::ChoiceSelector> (p.getChoice (D::seqLengthChoice), "LENGTH", yellow, pal));
        selectors.back()->setTooltip (gk::tr ("LENGTH : 16 pas (le pattern), 32 (le pattern, puis le suivant) ou 64 (les quatre, \xc3\xa0 partir de celui choisi)",
                                              "LENGTH: 16 steps (the pattern), 32 (the pattern, then the next one) or 64 (all four, from the one chosen)"));
        addToCanvas (*selectors.back(), { 18, 550, 76, 38 });
        bars.push_back (std::make_unique<BarSlider> (p.getKnob (D::swingKnob), "SWING",
                                                     gk::tr ("SWING : un coup sur deux retard\xc3\xa9 (le s\xc3\xa9quenceur, FIXED et RAMP) ; double-clic : aucun",
                                                             "SWING: every second hit later (the sequencer, FIXED and RAMP); double-click: none"), pal));
        addToCanvas (*bars.back(), { 106, 557, 160, 26 });
        bars.push_back (std::make_unique<BarSlider> (p.getKnob (D::humanKnob), "HUMAN",
                                                     gk::tr ("HUMAN : une petite variation al\xc3\xa9" "atoire de la v\xc3\xa9locit\xc3\xa9 de chaque coup ; double-clic : 5 %",
                                                             "HUMAN: a small random variation of every hit's velocity; double-click: 5 %"), pal));
        addToCanvas (*bars.back(), { 274, 557, 160, 26 });
    }

    // bottom right: MIDI, RENDER, FX
    midiHandle = std::make_unique<RenderHandle> (p, pal, true);
    addToCanvas (*midiHandle, { 650, 608, 60, 40 });
    render = std::make_unique<RenderHandle> (p, pal);
    addToCanvas (*render, { 718, 608, 130, 40 });
    midiHandle->onDragOut = [this] { static_cast<HypeMascot&> (getMascot()).react (HypeMascot::thumbsUp, 1.0); };
    render->onDragOut = midiHandle->onDragOut;
    panel = std::make_unique<FxPanel> (p, pal);
    addToCanvas (*panel, layout::pageArea);
    panel->setVisible (false);

    // the centre panel's tabs, always in view: MAIN (HYPE) and the settings pages
    const char* const names[] { "MAIN", "FX", "ROLL", "PADS", "MIX", "RENDER" };
    const juce::String tips[] {
        gk::tr ("MAIN : HYPE, les r\xc3\xa9glages principaux de la mont\xc3\xa9" "e", "MAIN: HYPE, the build's main settings"),
        gk::tr ("FX : les cinq effets (filtre, pitch, reverb, bruit, riser) : on / off, quantit\xc3\xa9, START, courbe ; la reverb et le riser",
                "FX: the five effects (filter, pitch, reverb, noise, riser): on / off, amount, START, curve; the reverb and the riser"),
        gk::tr ("ROLL : RAMP, FIXED ou FREE, la v\xc3\xa9locit\xc3\xa9, le feel", "ROLL: RAMP, FIXED or FREE, the velocity, the feel"),
        gk::tr ("PADS : la hauteur, le timbre, le pan, le niveau et la d\xc3\xa9" "croissance de chaque pad", "PADS: each pad's pitch, tone, pan, level, decay"),
        gk::tr ("MIX : le niveau des 4 pads, du riser, du bruit, de l'impact, du master", "MIX: the level of the 4 pads, the riser, the noise, the impact, the master"),
        gk::tr ("RENDER : la mont\xc3\xa9" "e en WAV (mesures, queue, build ou downlifter)", "RENDER: the build as a WAV (bars, tail, build or downlifter)"),
    };
    const auto bar = layout::tabBar;
    const float w = (float) bar.getWidth() / 6.0f;
    for (int i = 0; i < 6; ++i)
    {
        auto t = std::make_unique<FlatButton> (names[i], pal);
        t->lit = [this, i] { return centrePage == i - 1; };
        t->onClick = [this, i] { showPanelPage (i - 1); };
        t->setTooltip (tips[i]);
        addToCanvas (*t, { bar.getX() + (int) (w * (float) i) + 1, bar.getY(), (int) w - 2, bar.getHeight() });
        tabs.push_back (std::move (t));
    }
}

HandsUpEditor::~HandsUpEditor() = default;

juce::String HandsUpEditor::styleName() const
{
    const char* const names[] { "GROOVE", "FOUR", "GALLOP", "BROKEN", "TRAP", "CRESCENDO" };
    return names[juce::jlimit (0, HandsUpDsp::numGenStyles - 1, proc.generatorStyle.load())];
}

void HandsUpEditor::stepStyle (int delta)
{
    const int n = HandsUpDsp::numGenStyles;
    proc.generatorStyle.store ((proc.generatorStyle.load() + delta + n) % n);
    styleButton->setButtonText (styleName());
}

void HandsUpEditor::showPanelPage (int page)
{
    centrePage = juce::jlimit (-1, 4, page);
    panel->setVisible (centrePage >= 0);
    if (centrePage >= 0)
        panel->setPage (centrePage);
    for (auto& t : tabs)
        t->repaint();
}

void HandsUpEditor::editorTick (double dt)
{
    ring->update (dt);
    for (auto& p : pads)
        p->update (dt);
    render->update (dt);
    midiHandle->update (dt);
    steps->update (dt);
    if (limiter.due (dt))
    {
        ring->repaint();
        if (steps->takeDirty())
            steps->repaint();
        for (int i = 0; i < 4; ++i)
            buttons[(size_t) i]->repaint(); // the pattern playing (its dot)
        for (auto& p : pads)
            if (p->needsRepaint())
                p->repaint();
    }
}
} // namespace hu
