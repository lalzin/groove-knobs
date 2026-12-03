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
/** The panels behind the controls (painted once, cached with the background). */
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
        drawPanel ({ 8.0f, 82.0f, 160.0f, 318.0f });   // Hype
        drawPanel ({ 174.0f, 82.0f, 270.0f, 318.0f });  // HYPE
        drawPanel ({ 450.0f, 82.0f, 182.0f, 318.0f });  // the pads
        // the note map, bottom left
        g.setFont (font (10.0f, 0.1f));
        g.setColour (palette (white).withAlpha (0.55f));
        g.drawText ("C1 BUILD  /  C2 DOWN", juce::Rectangle<float> (8.0f, 412.0f, 160.0f, 16.0f), juce::Justification::centred);
        g.setColour (palette (yellow).withAlpha (0.55f));
        g.drawText ("C#1 - E1  ONE PAD", juce::Rectangle<float> (8.0f, 428.0f, 160.0f, 16.0f), juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
};

//==============================================================================
/** Around HYPE: the build's progress (a yellow ring that fills, glows near the
    top), and under it the bars left before the drop. */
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
        dropFlash = juce::jmax (0.0f, dropFlash - (float) dt * 1.2f);
        time += dt;
    }

    void paint (juce::Graphics& g) override
    {
        const auto c = juce::Point<float> ((float) getWidth() * 0.5f, 98.0f);
        const float r = 88.0f;
        const float a0 = -0.75f * juce::MathConstants<float>::pi, a1 = 0.75f * juce::MathConstants<float>::pi;
        juce::Path track;
        track.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
        g.setColour (palette (white).withAlpha (0.10f));
        g.strokePath (track, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (shown > 0.002f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a0 + (a1 - a0) * shown, true);
            const bool down = phase == 5;
            const auto col = down ? white : yellow;
            // glow near the top
            g.setColour (palette (col).withAlpha (0.18f * shown));
            g.strokePath (arc, juce::PathStrokeType (14.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (palette (col));
            g.strokePath (arc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        if (dropFlash > 0.0f)
        {
            g.setColour (palette (yellow).withAlpha (dropFlash * 0.7f));
            g.drawEllipse (juce::Rectangle<float> (2.0f * (r + 14.0f * (1.0f - dropFlash)), 2.0f * (r + 14.0f * (1.0f - dropFlash))).withCentre (c), 4.0f * dropFlash);
        }

        // the gauge: bars left before the drop
        auto gauge = juce::Rectangle<float> (0.0f, 196.0f, (float) getWidth(), 30.0f);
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
        g.setFont (font (12.0f, 0.08f));
        g.setColour (palette (col).withAlpha (text.startsWith ("HOLD C1") ? 0.45f : 1.0f));
        g.drawText (text, gauge.removeFromTop (15.0f), juce::Justification::centred);
        // 16 segments, one per bar left
        const int n = 16;
        const float w = 9.0f, gap = 3.0f, x0 = c.x - (n * w + (n - 1) * gap) * 0.5f;
        const int lit = barsLeft >= 0.0f ? juce::jlimit (0, n, (int) std::ceil (barsLeft - 1.0e-3f)) : 0;
        for (int i = 0; i < n; ++i)
        {
            const auto seg = juce::Rectangle<float> (x0 + (float) i * (w + gap), gauge.getY() + 3.0f, w, 6.0f);
            const bool on = i < lit;
            const bool last = on && i == lit - 1 && phase == 1 && std::fmod (time * 4.0, 1.0) < 0.5;
            g.setColour (palette (on ? (phase == 5 ? white : yellow) : white.withAlpha (0.12f)).withAlpha (last ? 0.35f : 1.0f));
            g.fillRoundedRectangle (seg, 2.0f);
        }
    }

private:
    HandsUpProcessor& proc;
    const gk::Palette& palette;
    float shown = 0.0f, barsLeft = -1.0f, dropFlash = 0.0f;
    int phase = 0, drops = 0;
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
/** The sequencer's 16 steps: drag a bar for its velocity (to the bottom: a
    rest), double-click to switch a step on / off. The playing step is lit. */
class HandsUpEditor::StepGrid final : public juce::Component, public juce::SettableTooltipClient
{
public:
    StepGrid (HandsUpProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        setTooltip ("The pattern: drag a step up or down for its velocity (at the bottom: a rest), double-click to switch it. SEQ on: it replaces RAMP, at DIV");
    }
    void update()
    {
        const int s = proc.getHandsUpDsp().telemetry.step.load();
        if (s != step)
        {
            step = s;
            repaint();
        }
    }
    void paint (juce::Graphics& g) override
    {
        auto& dsp = proc.getHandsUpDsp();
        const int pat = proc.getChoice (D::seqPatternChoice).getIndex();
        const float w = (float) getWidth() / 16.0f, h = (float) getHeight();
        for (int s = 0; s < 16; ++s)
        {
            const auto cell = juce::Rectangle<float> ((float) s * w, 0.0f, w, h).reduced (1.5f, 0.0f);
            g.setColour (palette (s % 4 == 0 ? panelPurple.brighter (0.15f) : panelPurple));
            g.fillRoundedRectangle (cell, 3.0f);
            const float v = dsp.getStep (pat, s);
            if (v > 0.0f)
            {
                g.setColour (palette (s == step ? white : yellow));
                g.fillRoundedRectangle (cell.withTrimmedTop (cell.getHeight() * (1.0f - v)), 3.0f);
            }
            else if (s == step)
            {
                g.setColour (palette (white).withAlpha (0.3f));
                g.fillRoundedRectangle (cell, 3.0f);
            }
        }
    }
    void mouseDown (const juce::MouseEvent& e) override { setFrom (e); }
    void mouseDrag (const juce::MouseEvent& e) override { setFrom (e); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int pat = proc.getChoice (D::seqPatternChoice).getIndex();
        const int s = juce::jlimit (0, 15, (int) (e.position.x / (float) getWidth() * 16.0f));
        auto& dsp = proc.getHandsUpDsp();
        dsp.setStep (pat, s, dsp.getStep (pat, s) > 0.0f ? 0.0f : 1.0f);
        repaint();
    }

private:
    void setFrom (const juce::MouseEvent& e)
    {
        const int pat = proc.getChoice (D::seqPatternChoice).getIndex();
        const int s = juce::jlimit (0, 15, (int) (e.position.x / (float) getWidth() * 16.0f));
        float v = juce::jlimit (0.0f, 1.0f, 1.0f - e.position.y / (float) getHeight());
        if (v < 0.08f)
            v = 0.0f;
        proc.getHandsUpDsp().setStep (pat, s, v);
        repaint();
    }

    HandsUpProcessor& proc;
    const gk::Palette& palette;
    int step = -1;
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

    void update()
    {
        if (grid != nullptr && isVisible() && page == 1)
            grid->update();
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
        knob (pg, D::swingKnob, { 10, 14, 58, 62 });
        knob (pg, D::humanKnob, { 70, 14, 58, 62 });
        knob (pg, D::freeRateKnob, { 130, 14, 58, 62 }, "FREE RATE");
        knob (pg, D::velStartKnob, { 190, 14, 58, 62 });
        knob (pg, D::velEndKnob, { 250, 14, 58, 62 });
        title (1, "RAMP / FIXED", { 16, 84, 200, 14 });
        selector (pg, D::rampStyleChoice, "STYLE", { 12, 98, 72, 38 }, "RAMP: STEP (a division per stage, changing on the bar lines) or SMOOTH (a continuous speed-up)");
        selector (pg, D::rampFromChoice, "FROM", { 88, 98, 64, 38 }, "RAMP: the first division");
        selector (pg, D::rampTopChoice, "TOP", { 156, 98, 64, 38 }, "RAMP: the last division");
        selector (pg, D::fixedDivChoice, "DIV", { 224, 98, 64, 38 }, "FIXED (and the sequencer): the division");
        selector (pg, D::feelChoice, "FEEL", { 292, 98, 84, 38 }, "FIXED (and the sequencer): straight, triplet or dotted");
        selector (pg, D::riseShapeChoice, "SHAPE", { 380, 98, 76, 38 }, "AUTO RISE's curve: linear, exponential, tension");
        title (1, "SEQUENCER", { 16, 146, 200, 14 });
        chip (pg, D::seqSwitch, "SEQ", { 12, 164, 60, 24 }, "The 16-step pattern replaces RAMP (at DIV and FEEL)");
        selector (pg, D::seqPatternChoice, "PATTERN", { 78, 156, 72, 38 });
        auto random = std::make_unique<juce::TextButton> ("RANDOM");
        random->setColour (juce::TextButton::buttonColourId, ink);
        random->setColour (juce::TextButton::textColourOffId, yellow);
        random->setTooltip ("A new random pattern (the first step always plays)");
        random->onClick = [this]
        {
            proc.getHandsUpDsp().randomisePattern (proc.getChoice (D::seqPatternChoice).getIndex(), rng);
            if (grid != nullptr)
                grid->repaint();
        };
        random->setBounds (158, 164, 76, 24);
        pg.addAndMakeVisible (*random);
        buttons.push_back (std::move (random));
        grid = std::make_unique<StepGrid> (proc, palette);
        grid->setBounds (12, 198, getWidthHint() - 24, 72);
        pg.addAndMakeVisible (*grid);
        patternAttach = std::make_unique<juce::ParameterAttachment> (proc.getChoice (D::seqPatternChoice), [this] (float) { if (grid != nullptr) grid->repaint(); }, nullptr);
    }

    void buildPads (juce::Component& pg)
    {
        for (int p = 0; p < D::numPads; ++p)
        {
            const int y = 2 + p * 66;
            title (2, juce::String (p + 1) + " " + padTitles[p], { 16, y + 24, 80, 14 });
            const D::PadKnob ks[] { D::padPitch, D::padDecay, D::padTone, D::padGain, D::padPan };
            for (int k = 0; k < 5; ++k)
                knob (pg, D::padKnob (p, ks[k]), { 96 + k * 70, y, 60, 64 }, {}, k == 3 ? white : yellow);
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

    int getWidthHint() const { return 464; }

    HandsUpProcessor& proc;
    const gk::Palette& palette;
    std::vector<std::unique_ptr<juce::TextButton>> tabs, buttons;
    std::vector<std::unique_ptr<juce::Component>> pages;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    std::vector<std::unique_ptr<gk::ChoiceSelector>> selectors;
    std::vector<std::unique_ptr<Chip>> chips;
    std::unique_ptr<StepGrid> grid;
    std::unique_ptr<juce::ParameterAttachment> patternAttach;
    std::array<std::vector<std::pair<juce::String, juce::Rectangle<int>>>, 4> titles;
    juce::Random rng;
    int page = 0;
};

//==============================================================================
HandsUpEditor::HandsUpEditor (HandsUpProcessor& p)
    : OneKnobEditor (p, makePalette(), HU_PRODUCT_NAME,
                     [&p] (gk::AudioFeatures& f, const gk::Palette& palette) { return std::make_unique<HypeMascot> (p, f, palette); })
{
    auto& pal = getPalette();
    setBackgroundCached (true);
    backdrop = std::make_unique<Backdrop> (pal);
    addToCanvas (*backdrop, { 0, 0, getBaseWidth(), getBaseHeight() });
    backdrop->toBack();

    // Hype on the left (150 px), HYPE in the middle, the presets along the bottom
    placeMascotAndKnob ({ 12, 88, 152, 196 }, juce::Rectangle<int> (150, 150).withCentre ({ 309, 186 }));
    getPresetBar().setBounds (172, 406, 286, 48);

    ring = std::make_unique<Ring> (p, pal);
    addToCanvas (*ring, { 189, 88, 240, 230 });

    // under HYPE: AUTO RISE, ROLL, GAP, IMPACT; the chips
    struct Sel { int choice; const char* caption; juce::Rectangle<int> at; const char* tip; };
    const Sel sels[] {
        { D::riseChoice, "AUTO RISE", { 180, 318, 66, 38 }, "AUTO RISE: the build rises by itself over 1 to 16 bars from the note (Off: HYPE drives it)" },
        { D::rollChoice, "ROLL", { 244, 318, 66, 38 }, "RAMP: 1/4, 1/8, 1/16, 1/32 over the build. FIXED: one division. FREE: a rate in Hz" },
        { D::gapChoice, "GAP", { 308, 318, 66, 38 }, "GAP: complete silence just before the drop" },
        { D::impactChoice, "IMPACT", { 372, 318, 68, 38 }, "IMPACT: a sound on the drop: a crash, a sub kick, a reverse swell (ending on the drop), a shouted \"hands up\"" },
        // left, under Hype
        { D::riseShapeChoice, "SHAPE", { 20, 300, 66, 38 }, "AUTO RISE's curve: linear, exponential (slow start), tension (slow, then very fast at the end)" },
        { D::downLengthChoice, "DOWN", { 90, 300, 66, 38 }, "DOWNLIFTER (notes C2 to B2): its length" },
    };
    for (const auto& s : sels)
    {
        selectors.push_back (std::make_unique<gk::ChoiceSelector> (p.getChoice (s.choice), s.caption, yellow, pal));
        selectors.back()->setTooltip (s.tip);
        addToCanvas (*selectors.back(), s.at);
    }
    struct C { int sw; const char* label; juce::Rectangle<int> at; const char* tip; };
    const C cs[] {
        { D::dropOnBarSwitch, "ON BAR", { 186, 366, 80, 24 }, "DROP ON BAR: the drop falls on the next beat 1, wherever you let go" },
        { D::seqSwitch, "SEQ", { 270, 366, 78, 24 }, "The 16-step sequencer replaces RAMP (pattern in FX > ROLL)" },
        { D::keepTailsSwitch, "TAILS", { 352, 366, 84, 24 }, "Keep the reverb and echo tails during the GAP (otherwise: complete silence)" },
    };
    for (const auto& c : cs)
    {
        chips.push_back (std::make_unique<Chip> (p.getSwitch (c.sw), c.label, c.tip, pal));
        addToCanvas (*chips.back(), c.at);
    }
    // the left column's bottom: the riser and the noise, the quick ones
    chips.push_back (std::make_unique<Chip> (p.getSwitch (D::riserSwitch), "RISER", "The supersaw riser on / off", pal));
    addToCanvas (*chips.back(), { 18, 350, 68, 24 });
    chips.push_back (std::make_unique<Chip> (p.getSwitch (D::noiseSwitch), "NOISE", "The noise whoosh on / off", pal));
    addToCanvas (*chips.back(), { 90, 350, 68, 24 });

    // the pads
    for (int i = 0; i < D::numPads; ++i)
    {
        pads.push_back (std::make_unique<Pad> (p, i, pal));
        addToCanvas (*pads.back(), { 456, 88 + i * 78, 170, 74 });
    }

    // bottom right: RENDER, FX
    render = std::make_unique<RenderHandle> (p, pal);
    addToCanvas (*render, { 464, 412, 98, 36 });
    fx = std::make_unique<FxButton> (pal);
    addToCanvas (*fx, { 568, 412, 62, 36 });
    panel = std::make_unique<FxPanel> (p, pal);
    addToCanvas (*panel, { 170, 82, 464, 318 });
    panel->setVisible (false);
    fx->onClick = [this] { panel->setVisible (fx->getToggleState()); };
}

HandsUpEditor::~HandsUpEditor() = default;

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
    panel->update();
    if (limiter.due (dt))
    {
        ring->repaint();
        for (auto& p : pads)
            if (p->needsRepaint())
                p->repaint();
    }
}
} // namespace hu
