#include "HandsUpEditor.h"
#include "HypeMascot.h"

namespace hu
{
namespace
{
    using D = HandsUpDsp;
    const juce::Colour yellow (0xffffd23f), purple (0xff2a1b3d), white (0xffffffff);
    const juce::Colour deep (0xff1a1026), panelPurple (0xff36244e), ink (0xff120a1a);
    const char* const padTitles[] { "SNARE", "CLAP", "VOICE", "SAMPLE" };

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
    p.pointer = purple;
    p.plaque = white;
    p.arcStops = { white, yellow };
    p.knobBands = { yellow }; // HYPE: the megaphone's yellow
    p.knobRim = purple;
    p.pulse = yellow;
    p.arrowLeft = white;
    p.arrowRight = yellow;
    p.lowLabel = white;  // CHILL
    p.highLabel = yellow; // HYPE
    return p;
}

//==============================================================================
// The layout (base canvas 860 x 620)
namespace layout
{
    const juce::Rectangle<float> hypePanel { 8.0f, 84.0f, 196.0f, 330.0f }, centrePanel { 210.0f, 84.0f, 420.0f, 330.0f },
        padsPanel { 636.0f, 84.0f, 216.0f, 330.0f }, seqPanel { 8.0f, 420.0f, 844.0f, 132.0f };
    const juce::Point<float> knobCentre { 420.0f, 224.0f };
    constexpr int knobSize = 226;
    constexpr float ledRadius = 123.0f;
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

        // HYPE's stage: a yellow-rimmed panel, rays from the knob
        const auto stage = layout::centrePanel;
        g.setColour (palette (deep).withAlpha (0.7f));
        g.fillRoundedRectangle (stage, 16.0f);
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (stage, 16.0f);
            g.reduceClipRegion (clip);
            const auto c = layout::knobCentre;
            constexpr int rays = 28;
            for (int i = 0; i < rays; ++i)
            {
                const float a0 = juce::MathConstants<float>::twoPi * (float) i / (float) rays;
                const float a1 = a0 + juce::MathConstants<float>::twoPi * 0.5f / (float) rays;
                juce::Path ray;
                ray.startNewSubPath (c);
                ray.lineTo (c.getPointOnCircumference (420.0f, a0));
                ray.lineTo (c.getPointOnCircumference (420.0f, a1));
                ray.closeSubPath();
                g.setGradientFill (juce::ColourGradient (palette (yellow).withAlpha (0.13f), c, palette (yellow).withAlpha (0.0f), c.translated (0.0f, 230.0f), true));
                g.fillPath (ray);
            }
            // a soft glow around the knob
            g.setGradientFill (juce::ColourGradient (palette (yellow).withAlpha (0.16f), c, palette (yellow).withAlpha (0.0f), c.translated (0.0f, 165.0f), true));
            g.fillEllipse (juce::Rectangle<float> (330.0f, 330.0f).withCentre (c));
        }
        g.setColour (palette (yellow).withAlpha (0.45f));
        g.drawRoundedRectangle (stage.reduced (1.0f), 16.0f, 2.0f);

        // the LED ring's sockets
        for (int i = 0; i < numLeds; ++i)
        {
            const auto p = ledPosition (i);
            g.setColour (palette (ink));
            g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (p));
            g.setColour (palette (white).withAlpha (0.10f));
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (p));
        }

        // section titles
        g.setFont (font (11.0f, 0.16f));
        g.setColour (palette (yellow).withAlpha (0.85f));
        g.drawText ("STEP SEQUENCER", juce::Rectangle<float> (22.0f, 432.0f, 140.0f, 20.0f), juce::Justification::centredLeft);
        // the note map, under Hype
        g.setFont (font (10.0f, 0.1f));
        g.setColour (palette (white).withAlpha (0.55f));
        g.drawText ("C1 BUILD  /  C2 DOWN", juce::Rectangle<float> (8.0f, 380.0f, 196.0f, 14.0f), juce::Justification::centred);
        g.setColour (palette (yellow).withAlpha (0.55f));
        g.drawText ("C#1 - E1  ONE PAD", juce::Rectangle<float> (8.0f, 394.0f, 196.0f, 14.0f), juce::Justification::centred);
    }

    static constexpr int numLeds = 41;
    static juce::Point<float> ledPosition (int i)
    {
        const float a = -0.75f * juce::MathConstants<float>::pi + 1.5f * juce::MathConstants<float>::pi * (float) i / (float) (numLeds - 1);
        return layout::knobCentre.getPointOnCircumference (layout::ledRadius, a);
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
        // the LEDs
        const int n = Backdrop::numLeds;
        const float lit = shown * (float) n;
        const bool down = phase == 5;
        for (int i = 0; i < n; ++i)
        {
            const float on = dropFlash > 0.0f ? dropFlash : juce::jlimit (0.0f, 1.0f, lit - (float) i);
            if (on <= 0.0f)
                continue;
            const auto p = Backdrop::ledPosition (i) - origin;
            const bool head = dropFlash <= 0.0f && i == (int) lit;
            const auto col = dropFlash > 0.0f ? white : (down ? white : ((float) i > (float) n * 0.8f ? juce::Colour (0xffff8a3d) : yellow));
            g.setColour (palette (col).withAlpha (0.22f * on));
            g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre (p));
            g.setColour (palette (col).withAlpha (on * (head ? 0.6f + 0.4f * hitFlash : 1.0f)));
            g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (p));
        }
        if (dropFlash > 0.0f)
        {
            const float r = layout::ledRadius + 6.0f + 30.0f * (1.0f - dropFlash);
            g.setColour (palette (yellow).withAlpha (dropFlash * 0.7f));
            g.drawEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c), 5.0f * dropFlash);
        }

        // the gauge: bars left before the drop
        auto gauge = juce::Rectangle<float> (0.0f, 270.0f, (float) getWidth(), 50.0f);
        juce::String text;
        juce::Colour col = white;
        if (dropFlash > 0.0f)
        {
            text = "DROP!";
            col = yellow;
        }
        else if (phase == 3)
        {
            text = "HOLD YOUR BREATH";
            col = yellow;
        }
        else if (barsLeft >= 0.0f)
        {
            const float b = barsLeft;
            text = (b < 10.0f ? juce::String (b, 1) : juce::String (juce::roundToInt (b))) + (phase == 5 ? " BARS OF COOL DOWN" : " BARS TO DROP");
            col = b < 1.0f && phase != 5 ? yellow : white;
        }
        else if (phase == 1)
            text = "HOLD... LET GO TO DROP";
        else
            text = "HOLD C1 TO BUILD";
        g.setFont (font (text == "DROP!" ? 20.0f : 13.0f, 0.08f));
        g.setColour (palette (col).withAlpha (text.startsWith ("HOLD C1") ? 0.5f : 1.0f));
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
    HandsUpProcessor& proc;
    const gk::Palette& palette;
    float shown = 0.0f, barsLeft = -1.0f, dropFlash = 0.0f, hitFlash = 0.0f;
    int phase = 0, drops = 0, hits = 0;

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
/** One pad: its light (click: on / off; it flashes on every hit), its sound
    (arrows, or a click on the name for the list), a dropped audio file
    (CHOP takes its most percussive slice). */
class HandsUpEditor::Pad final : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
{
public:
    Pad (HandsUpProcessor& p, int index, const gk::Palette& pal)
        : proc (p), pad (index), palette (pal),
          onAttach (p.getSwitch (D::firstPadSwitch + index), [this] (float) { repaint(); }, nullptr),
          soundAttach (p.getChoice (D::firstPadSoundChoice + index), [this] (float) { repaint(); }, nullptr)
    {
        setTooltip ("Pad " + juce::String (index + 1) + " (" + juce::String (padTitles[index]) + "): click the light to switch it on or off, the arrows or the name to "
                    "pick a sound. Drop an audio file here to play it (with CHOP: its most percussive slice). C#1 to E1 play one pad alone.");
        setTitle (padTitles[index]);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        onAttach.sendInitialUpdate();
        soundAttach.sendInitialUpdate();
        if (index == 3)
        {
            chop = std::make_unique<Chip> (p.getSwitch (D::chopSwitch), "CHOP",
                                            "CHOP: a dropped song gives its most percussive 1/8 note (the strongest transient), not its start", pal);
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
    }
    bool needsRepaint() const noexcept { return flash > 0.0f || shownFlash > 0.0f; }

    void resized() override
    {
        if (chop != nullptr)
            chop->setBounds (getWidth() - 50, 10, 44, 20);
    }

    void paint (juce::Graphics& g) override
    {
        shownFlash = flash;
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool on = proc.getSwitch (D::firstPadSwitch + pad).get();
        g.setColour (palette (on ? panelPurple : deep));
        g.fillRoundedRectangle (b, 12.0f);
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
            name = n.isNotEmpty() ? n : juce::String ("DROP A FILE");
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
        if (dragOver)
        {
            g.setFont (font (11.0f, 0.12f));
            g.setColour (palette (white));
            g.drawText ("DROP TO LOAD", b.withTrimmedTop (b.getHeight() - 16.0f), juce::Justification::centred);
        }
        if (! status.isEmpty())
        {
            g.setFont (font (10.0f));
            g.setColour (palette (yellow));
            g.drawText (status, b.withTrimmedTop (b.getHeight() - 14.0f), juce::Justification::centred);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! contains (e.getPosition()))
            return;
        if (e.mods.isPopupMenu())
        {
            showMenu();
            return;
        }
        const auto pos = e.position;
        const auto sound = soundArea();
        if (lightArea().expanded (6.0f).contains (pos) || ! sound.contains (pos))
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

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return files.size() == 1 && isAudioFile (files[0]); }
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
        dragOver = false;
        load (juce::File (files[0]));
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

    void load (const juce::File& f)
    {
        const auto r = proc.loadSampleFile (pad, f);
        status = r.wasOk() ? juce::String() : r.getErrorMessage();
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
        const char* const groups[] { "Snares", "Claps", "Voices", "Toms", "Noise" };
        const int current = proc.getChoice (D::firstPadSoundChoice + pad).getIndex();
        for (int cat = 0; cat < 5; ++cat)
        {
            juce::PopupMenu sub;
            for (int i = 0; i < sounds::count; ++i)
                if ((int) sounds::info (i).category == cat)
                    sub.addItem (i + 1, sounds::info (i).name, true, i == current);
            m.addSubMenu (groups[cat], sub);
        }
        m.addSeparator();
        const auto userName = proc.getSampleName (pad);
        m.addItem (D::userSound + 1, userName.isNotEmpty() ? "Sample: " + userName : juce::String ("Sample (none loaded)"), true, current == D::userSound);
        m.addItem (1000, "Load an audio file...");
        if (userName.isNotEmpty())
            m.addItem (1001, "Clear the sample");
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<Pad> (this)] (int r)
        {
            if (safe == nullptr || r == 0)
                return;
            if (r == 1000)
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

    void choose()
    {
        chooser = std::make_unique<juce::FileChooser> ("Load a sample on pad " + juce::String (pad + 1), juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe = juce::Component::SafePointer<Pad> (this)] (const juce::FileChooser& fc)
                              {
                                  if (safe != nullptr && fc.getResult().existsAsFile())
                                      safe->load (fc.getResult());
                              });
    }

    HandsUpProcessor& proc;
    const int pad;
    const gk::Palette& palette;
    juce::ParameterAttachment onAttach, soundAttach;
    std::unique_ptr<Chip> chop;
    std::unique_ptr<juce::FileChooser> chooser;
    int hits = 0;
    float flash = 0.0f, shownFlash = 0.0f;
    bool dragOver = false;
    juce::String status;
};

//==============================================================================
/** RENDER: a click renders the build (off the audio thread) to ~/Music/Hands
    Up; then the handle drags the WAV into the DAW. */
class HandsUpEditor::RenderHandle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    RenderHandle (HandsUpProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        setTooltip ("RENDER: renders the build as set (bars, tail and mode in FX > RENDER) at the host's tempo, drop and tails included, "
                    "to a 24-bit WAV in Music/Hands Up. Then drag this handle into your DAW.");
        setTitle ("Render");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void update (double dt)
    {
        const bool r = proc.isRendering();
        const auto f = proc.getLastRender();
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
        if (wasRendering)
        {
            const int dots = (int) std::fmod (spin * 4.0, 4.0);
            g.drawText ("RENDER" + juce::String::repeatedString (".", dots), b, juce::Justification::centred);
            return;
        }
        if (ready)
        {
            // a grip, then DRAG
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 2; ++j)
                    g.fillEllipse (b.getX() + 9.0f + 5.0f * (float) j, b.getCentreY() - 7.0f + 6.0f * (float) i, 3.0f, 3.0f);
            g.drawText ("DRAG WAV", b.withTrimmedLeft (16.0f), juce::Justification::centred);
        }
        else
            g.drawText ("RENDER", b, juce::Justification::centred);
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent&) override { dragged = false; }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged || e.getDistanceFromDragStart() < 6 || ! file.existsAsFile() || wasRendering)
            return;
        dragged = true;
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
    juce::File file;
    bool wasRendering = false, dragged = false;
    double spin = 0.0;
};

//==============================================================================
class HandsUpEditor::FxButton final : public juce::Button
{
public:
    explicit FxButton (const gk::Palette& p) : juce::Button ("FX"), palette (p)
    {
        setClickingTogglesState (true);
        setTooltip ("FX: the five effects, the roll and the sequencer, the pads' settings, the render settings");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.5f);
        const bool on = getToggleState();
        g.setColour (palette (on ? white : ink).withMultipliedBrightness (over ? 1.12f : 1.0f));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (palette (on ? ink : white.withAlpha (0.6f)));
        g.drawRoundedRectangle (b.reduced (1.0f), 10.0f, 2.0f);
        g.setFont (font (14.0f, 0.12f));
        g.setColour (palette (on ? purple : white));
        g.drawText (on ? "CLOSE" : "FX", b, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
};

//==============================================================================
/** The sequencer's 16 steps, always in view: click a step to switch it on or
    off, drag up or down for its velocity (drag across to paint several). The
    playing step lights up; the beats are grouped by four. */
class HandsUpEditor::StepGrid final : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepGrid (HandsUpProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        setTooltip ("The 16 steps: click to switch a step on or off, drag up or down for its velocity (across: several steps). "
                    "With SEQ on they replace RAMP, at DIV and FEEL (FX > ROLL)");
        setTitle ("Steps");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void update (double dt)
    {
        const int s = proc.getHandsUpDsp().telemetry.step.load();
        const bool on = proc.getSwitch (D::seqSwitch).get();
        if (s != step || on != seqOn)
        {
            if (s != step && s >= 0)
                flash = 1.0f;
            step = s;
            seqOn = on;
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
        const int pat = proc.getChoice (D::seqPatternChoice).getIndex();
        for (int s = 0; s < 16; ++s)
        {
            const auto cell = cellArea (s);
            const float v = dsp.getStep (pat, s);
            const bool playing = s == step && step >= 0;
            // the socket
            g.setColour (palette (ink));
            g.fillRoundedRectangle (cell, 7.0f);
            auto face = cell.reduced (3.0f);
            g.setColour (palette (s % 4 == 0 ? panelPurple.brighter (0.18f) : panelPurple));
            g.fillRoundedRectangle (face, 5.0f);
            if (v > 0.0f)
            {
                // the velocity: a yellow fill from the bottom, the top edge lighter
                auto fill = face.withTrimmedTop (face.getHeight() * (1.0f - v));
                g.setColour (seqOn ? palette (yellow).withMultipliedBrightness (0.75f + 0.25f * v) : palette (white).withAlpha (0.22f));
                g.fillRoundedRectangle (fill, 5.0f);
                g.setColour (palette (white).withAlpha (seqOn ? 0.55f : 0.25f));
                g.fillRoundedRectangle (fill.withHeight (3.0f).reduced (3.0f, 0.0f), 1.5f);
            }
            if (playing && seqOn)
            {
                g.setColour (palette (white).withAlpha (0.25f + 0.55f * (v > 0.0f ? flash : 0.3f)));
                g.fillRoundedRectangle (face, 5.0f);
            }
            // the step's number
            g.setFont (font (10.0f, 0.0f));
            g.setColour (palette (v > 0.6f ? ink : white).withAlpha (v > 0.6f ? 0.6f : 0.35f));
            g.drawText (juce::String (s + 1), face.withHeight (16.0f), juce::Justification::centred);
            // the LED above
            const auto led = juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ cell.getCentreX(), 5.0f });
            g.setColour (palette (playing && seqOn ? yellow : white.withAlpha (s % 4 == 0 ? 0.22f : 0.1f)));
            g.fillEllipse (led);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = false;
        downStep = stepAt (e.position.x);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragged && e.getDistanceFromDragStart() < 4)
            return;
        dragged = true;
        const int s = stepAt (e.position.x);
        const auto cell = cellArea (s).reduced (3.0f);
        float v = juce::jlimit (0.0f, 1.0f, (cell.getBottom() - e.position.y) / cell.getHeight());
        if (v < 0.08f)
            v = 0.0f;
        proc.getHandsUpDsp().setStep (pattern(), s, v);
        repaint();
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragged || downStep < 0 || stepAt (e.position.x) != downStep)
            return;
        auto& dsp = proc.getHandsUpDsp();
        dsp.setStep (pattern(), downStep, dsp.getStep (pattern(), downStep) > 0.0f ? 0.0f : (downStep % 4 == 0 ? 1.0f : 0.75f));
        repaint();
    }

private:
    int pattern() const { return proc.getChoice (D::seqPatternChoice).getIndex(); }
    juce::Rectangle<float> cellArea (int s) const
    {
        // 4 groups of 4, a wider gap between the groups
        const float groupGap = 10.0f, gap = 4.0f;
        const float w = ((float) getWidth() - 3.0f * groupGap - 12.0f * gap) / 16.0f;
        const float x = (float) s * (w + gap) + (float) (s / 4) * (groupGap - gap);
        return { x, 12.0f, w, (float) getHeight() - 12.0f };
    }
    int stepAt (float x) const
    {
        for (int s = 0; s < 16; ++s)
            if (x < cellArea (s).getRight() + 2.0f)
                return s;
        return 15;
    }

    HandsUpProcessor& proc;
    const gk::Palette& palette;
    int step = -1, downStep = -1;
    bool seqOn = false, dragged = false, dirty = false;
    float flash = 0.0f;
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
    std::function<bool()> lit;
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
    }

private:
    const gk::Palette& palette;
    const bool large;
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
        const char* const names[] { "FX", "ROLL", "PADS", "RENDER" };
        for (int i = 0; i < 4; ++i)
        {
            auto t = std::make_unique<juce::TextButton> (names[i]);
            t->setClickingTogglesState (false);
            t->onClick = [this, i] { setPage (i); };
            t->setColour (juce::TextButton::buttonColourId, ink);
            t->setColour (juce::TextButton::buttonOnColourId, yellow);
            t->setColour (juce::TextButton::textColourOffId, white);
            t->setColour (juce::TextButton::textColourOnId, ink);
            addAndMakeVisible (*t);
            tabs.push_back (std::move (t));
            pages.push_back (std::make_unique<juce::Component>());
            addChildComponent (*pages.back());
        }
        buildFx (*pages[0]);
        buildRoll (*pages[1]);
        buildPads (*pages[2]);
        buildRender (*pages[3]);
        setPage (0);
    }

    void setPage (int i)
    {
        page = i;
        for (int k = 0; k < (int) pages.size(); ++k)
        {
            pages[(size_t) k]->setVisible (k == i);
            tabs[(size_t) k]->setToggleState (k == i, juce::dontSendNotification);
        }
    }

    void resized() override
    {
        const float w = (float) (getWidth() - 24) / 4.0f;
        for (int i = 0; i < 4; ++i)
            tabs[(size_t) i]->setBounds (12 + (int) (w * (float) i) + 2, 8, (int) w - 4, 24);
        for (auto& pg : pages)
            pg->setBounds (0, 36, getWidth(), getHeight() - 36);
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
            g.drawText (text, at.translated (0, 36), juce::Justification::centredLeft);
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
        struct Row { int sw, amount, curve; const char* name; const char* tip; };
        const Row rows[] {
            { D::hpfSwitch, D::hpfAmountKnob, D::hpfCurveChoice, "FILTER", "High-pass 20 Hz to 800 Hz with the build (the downlifter: a low-pass closing)" },
            { D::pitchSwitch, D::pitchDepthKnob, D::pitchCurveChoice, "PITCH", "The hits rise in pitch with the build, up to the depth (12 semitones, up to 24)" },
            { D::reverbSwitch, D::reverbAmountKnob, D::reverbCurveChoice, "REVERB", "Reverb and echo: 5 % to 60 % with the build, the decay longer; they ring on after the drop" },
            { D::noiseSwitch, D::noiseAmountKnob, D::noiseCurveChoice, "NOISE", "A white-noise whoosh, its filter opening, up to -12 dB" },
            { D::riserSwitch, D::riserAmountKnob, D::riserCurveChoice, "RISER", "A supersaw rising one octave over the build" },
        };
        title (0, "EFFECTS", { 16, 0, 200, 14 });
        for (int i = 0; i < 5; ++i)
        {
            const int y = 16 + i * 52;
            chip (pg, rows[i].sw, rows[i].name, { 14, y + 14, 74, 24 }, rows[i].tip);
            knob (pg, rows[i].amount, { 96, y - 2, 56, 56 }, rows[i].amount == D::pitchDepthKnob ? "DEPTH" : "AMOUNT");
            selector (pg, rows[i].curve, "CURVE", { 158, y + 6, 96, 38 }, "How this effect follows the build: linear, exponential (slow start), tension (slow, then very fast at the end)");
        }
        title (0, "REVERB", { 284, 0, 160, 14 });
        knob (pg, D::reverbSizeKnob, { 280, 16, 60, 64 });
        knob (pg, D::reverbDecayKnob, { 346, 16, 60, 64 });
        title (0, "RISER", { 284, 92, 160, 14 });
        knob (pg, D::riserVoicesKnob, { 280, 108, 60, 64 });
        knob (pg, D::riserDetuneKnob, { 346, 108, 60, 64 });
        knob (pg, D::riserOctaveKnob, { 280, 176, 60, 64 }, "OCTAVE");
        knob (pg, D::volumeKnob, { 346, 176, 60, 64 }, "VOLUME", white);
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
        selector (pg, D::rampStyleChoice, "STYLE", { 12, 106, 90, 38 }, "RAMP: STEP (a division per stage, changing on the bar lines) or SMOOTH (a continuous speed-up)");
        selector (pg, D::rampFromChoice, "FROM", { 110, 106, 80, 38 }, "RAMP: the first division");
        selector (pg, D::rampTopChoice, "TOP", { 198, 106, 80, 38 }, "RAMP: the last division");
        selector (pg, D::riseShapeChoice, "SHAPE", { 286, 106, 96, 38 }, "AUTO RISE's curve: linear, exponential, tension");
        title (1, "FIXED AND THE SEQUENCER", { 16, 160, 300, 14 });
        selector (pg, D::fixedDivChoice, "DIV", { 12, 176, 90, 38 }, "FIXED (and the sequencer): the division");
        selector (pg, D::feelChoice, "FEEL", { 110, 176, 110, 38 }, "FIXED (and the sequencer): straight, triplet or dotted");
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

    void buildRender (juce::Component& pg)
    {
        title (3, "RENDER", { 16, 0, 200, 14 });
        selector (pg, D::renderBarsChoice, "BARS", { 14, 18, 90, 38 }, "The length of the build (the drop falls on the bar after it)");
        selector (pg, D::renderTailChoice, "TAIL", { 112, 18, 90, 38 }, "Bars after the drop: the tails of the reverb and the echo, the impact");
        selector (pg, D::renderModeChoice, "MODE", { 210, 18, 110, 38 }, "BUILD (a note from C1) or DOWNLIFTER (from C2)");
        title (3, "At the host's tempo, 24-bit WAV, in Music/Hands Up:", { 16, 74, 420, 14 });
        title (3, "HandsUp_<preset>_<bpm>bpm_<bars>bars.wav, then drag the handle.", { 16, 92, 420, 14 });
        title (3, "Without AUTO RISE, HYPE rises from 0 to 1 over the render.", { 16, 110, 420, 14 });
        auto open = std::make_unique<juce::TextButton> ("OPEN THE FOLDER");
        open->setColour (juce::TextButton::buttonColourId, ink);
        open->setColour (juce::TextButton::textColourOffId, yellow);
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
    std::vector<std::unique_ptr<juce::TextButton>> tabs, buttons;
    std::vector<std::unique_ptr<juce::Component>> pages;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    std::vector<std::unique_ptr<gk::ChoiceSelector>> selectors;
    std::vector<std::unique_ptr<Chip>> chips;
    std::array<std::vector<std::pair<juce::String, juce::Rectangle<int>>>, 4> titles;
    int page = 0;
};

//==============================================================================
namespace
{
    /** HYPE's face: a yellow sunburst turning with the knob, a dark centre
        showing the value in big digits, a white dot for the position. */
    void paintHypeFace (juce::Graphics& g, juce::Rectangle<float> body, float value, float angle, const gk::Palette& palette)
    {
        const auto c = body.getCentre();
        const float r = body.getWidth() * 0.5f;
        g.setGradientFill (juce::ColourGradient (palette (juce::Colour (0xffffe680)), c.translated (-r * 0.3f, -r * 0.4f),
                                                 palette (juce::Colour (0xfff2b100)), c.translated (r * 0.6f, r * 0.8f), true));
        g.fillEllipse (body);
        // rays, turning with the knob
        constexpr int rays = 18;
        g.setColour (palette (juce::Colour (0xffe8a000)).withAlpha (0.55f));
        for (int i = 0; i < rays; ++i)
        {
            const float a0 = angle + juce::MathConstants<float>::twoPi * (float) i / (float) rays;
            const float a1 = a0 + juce::MathConstants<float>::pi / (float) rays;
            juce::Path ray;
            ray.startNewSubPath (c);
            ray.lineTo (c.getPointOnCircumference (r * 1.1f, a0));
            ray.lineTo (c.getPointOnCircumference (r * 1.1f, a1));
            ray.closeSubPath();
            g.fillPath (ray);
        }
        // the dark centre and its rim
        const float inner = r * 0.6f;
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (juce::Rectangle<float> (2.0f * inner, 2.0f * inner).withCentre (c.translated (0.0f, 3.0f)));
        g.setColour (palette (ink));
        g.fillEllipse (juce::Rectangle<float> (2.0f * inner, 2.0f * inner).withCentre (c));
        g.setColour (palette (purple).brighter (0.3f));
        g.drawEllipse (juce::Rectangle<float> (2.0f * inner, 2.0f * inner).withCentre (c).reduced (3.0f), 2.0f);
        // the value
        const int pct = juce::roundToInt (value * 100.0f);
        g.setColour (palette (pct >= 100 ? white : yellow));
        g.setFont (gk::GrooveFonts::font (inner * 0.78f));
        g.drawText (juce::String (pct), juce::Rectangle<float> (2.0f * inner, inner * 0.9f).withCentre (c.translated (0.0f, -inner * 0.08f)), juce::Justification::centred);
        g.setFont (font (inner * 0.22f, 0.2f));
        g.setColour (palette (white).withAlpha (0.7f));
        g.drawText ("HYPE %", juce::Rectangle<float> (2.0f * inner, inner * 0.3f).withCentre (c.translated (0.0f, inner * 0.5f)), juce::Justification::centred);
        // the position: a white dot on the sunburst
        const auto dot = c.getPointOnCircumference (r * 0.8f, angle);
        const float d = r * 0.16f;
        g.setColour (palette (ink));
        g.fillEllipse (juce::Rectangle<float> (d + 4.0f, d + 4.0f).withCentre (dot));
        g.setColour (palette (white));
        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (dot));
    }
} // namespace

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
    // the face's digits follow the build itself (AUTO RISE drives it, not the knob)
    getKnob().setBodyPainter ([this, &pal] (juce::Graphics& g, juce::Rectangle<float> body, float value, float angle)
    {
        paintHypeFace (g, body, juce::jmax (value, ring != nullptr ? ring->getShown() : 0.0f), angle, pal);
    });
    getKnob().setPointerVisible (false);
    getPresetBar().setBounds (287, 562, 286, 48);

    ring = std::make_unique<Ring> (p, pal);
    addToCanvas (*ring, layout::centrePanel.toNearestInt());

    // around HYPE: AUTO RISE, ROLL, ON BAR on the left; GAP, IMPACT, TAILS on the right
    struct Sel { int choice; const char* caption; juce::Rectangle<int> at; const char* tip; };
    const Sel sels[] {
        { D::riseChoice, "AUTO RISE", { 220, 96, 68, 38 }, "AUTO RISE: the build rises by itself over 1 to 16 bars from the note (Off: HYPE drives it)" },
        { D::rollChoice, "ROLL", { 220, 146, 68, 38 }, "RAMP: 1/4, 1/8, 1/16, 1/32 over the build. FIXED: one division. FREE: a rate in Hz" },
        { D::gapChoice, "GAP", { 552, 96, 68, 38 }, "GAP: complete silence just before the drop" },
        { D::impactChoice, "IMPACT", { 552, 146, 68, 38 }, "IMPACT: a sound on the drop: a crash, a sub kick, a reverse swell (ending on the drop), a shouted \"hands up\"" },
        // left, under Hype
        { D::riseShapeChoice, "SHAPE", { 20, 290, 84, 38 }, "AUTO RISE's curve: linear, exponential (slow start), tension (slow, then very fast at the end)" },
        { D::downLengthChoice, "DOWN", { 108, 290, 84, 38 }, "DOWNLIFTER (notes C2 to B2): its length" },
        // the sequencer's division
        { D::fixedDivChoice, "DIV", { 360, 424, 66, 38 }, "The sequencer's division (and FIXED's); its feel in FX > ROLL" },
    };
    for (const auto& sl : sels)
    {
        selectors.push_back (std::make_unique<gk::ChoiceSelector> (p.getChoice (sl.choice), sl.caption, yellow, pal));
        selectors.back()->setTooltip (sl.tip);
        addToCanvas (*selectors.back(), sl.at);
    }
    struct C { int sw; const char* label; juce::Rectangle<int> at; const char* tip; };
    const C cs[] {
        { D::dropOnBarSwitch, "ON BAR", { 220, 196, 68, 24 }, "DROP ON BAR: the drop falls on the next beat 1, wherever you let go" },
        { D::keepTailsSwitch, "TAILS", { 552, 196, 68, 24 }, "Keep the reverb and echo tails during the GAP (otherwise: complete silence)" },
        { D::riserSwitch, "RISER", { 22, 340, 80, 24 }, "The supersaw riser on / off" },
        { D::noiseSwitch, "NOISE", { 110, 340, 80, 24 }, "The noise whoosh on / off" },
        { D::seqSwitch, "SEQ", { 156, 432, 56, 24 }, "SEQ on: the 16 steps below replace RAMP (at DIV)" },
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
        b.setTooltip ("Pattern " + juce::String::charToString ((juce::juce_wchar) ('A' + i)) + " (4 patterns, automatable)");
        b.onClick = [this, i] { patternAttach->setValueAsCompleteGesture ((float) i); };
    }
    // the generator's style: < NAME >
    auto& prev = addButton (std::make_unique<FlatButton> ("<", pal), { 442, 432, 24, 24 });
    prev.onClick = [this] { stepStyle (-1); };
    prev.setTooltip ("The generator's style");
    auto& name = addButton (std::make_unique<FlatButton> (styleName(), pal), { 468, 432, 98, 24 });
    name.setTooltip ("The generator's style: GROOVE, FOUR, GALLOP, BROKEN, TRAP, CRESCENDO (click: the next one)");
    name.onClick = [this] { stepStyle (1); };
    styleButton = &name;
    auto& next = addButton (std::make_unique<FlatButton> (">", pal), { 568, 432, 24, 24 });
    next.onClick = [this] { stepStyle (1); };
    next.setTooltip ("The generator's style");
    auto& gen = addButton (std::make_unique<FlatButton> ("GENERATE", pal, true), { 600, 428, 124, 32 });
    gen.setTooltip ("A new pattern in the chosen style, on the current pattern (switches SEQ on)");
    gen.onClick = [this]
    {
        proc.getHandsUpDsp().generatePattern (proc.getChoice (D::seqPatternChoice).getIndex(), proc.generatorStyle.load(), rng);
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
    clear.setTooltip ("Every step off");
    clear.onClick = [this] { proc.getHandsUpDsp().fillPattern (proc.getChoice (D::seqPatternChoice).getIndex(), false); steps->repaint(); };
    auto& fill = addButton (std::make_unique<FlatButton> ("FILL", pal), { 790, 432, 54, 24 });
    fill.setTooltip ("Every step on, full velocity");
    fill.onClick = [this] { proc.getHandsUpDsp().fillPattern (proc.getChoice (D::seqPatternChoice).getIndex(), true); steps->repaint(); };

    steps = std::make_unique<StepGrid> (p, pal);
    addToCanvas (*steps, { 18, 466, 824, 78 });

    // bottom right: RENDER, FX
    render = std::make_unique<RenderHandle> (p, pal);
    addToCanvas (*render, { 640, 566, 120, 40 });
    fx = std::make_unique<FxButton> (pal);
    addToCanvas (*fx, { 768, 566, 80, 40 });
    panel = std::make_unique<FxPanel> (p, pal);
    addToCanvas (*panel, layout::centrePanel.toNearestInt());
    panel->setVisible (false);
    fx->onClick = [this] { panel->setVisible (fx->getToggleState()); };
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
    fx->setToggleState (page >= 0, juce::dontSendNotification);
    panel->setVisible (page >= 0);
    if (page >= 0)
        panel->setPage (page);
}

void HandsUpEditor::editorTick (double dt)
{
    ring->update (dt);
    for (auto& p : pads)
        p->update (dt);
    render->update (dt);
    steps->update (dt);
    if (limiter.due (dt))
    {
        ring->repaint();
        if (std::abs (ring->getShown() - faceShown) > 0.004f)
        {
            faceShown = ring->getShown();
            getKnob().repaint();
        }
        if (steps->takeDirty())
            steps->repaint();
        for (auto& p : pads)
            if (p->needsRepaint())
                p->repaint();
    }
}
} // namespace hu
