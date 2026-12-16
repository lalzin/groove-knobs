#include "PewPewEditor.h"
#include "TomiMascot.h"
#include "PewBounce.h"

namespace pp
{
namespace
{
const juce::Colour gold (0xffe8b531), cherry (0xffd7336b), indigo (0xff3b2e7e), cream (0xfff3e9d2);
}

gk::Palette PewPewEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff36363c); // same charcoal as the rest of the suite
    p.backgroundEdge = juce::Colour (0xff1b1b1f);
    p.surface = juce::Colour (0xff45454d);
    p.outline = juce::Colour (0xff141414);
    p.text = cream;
    p.accent = gold;
    p.beret = cherry; // power button
    p.track = juce::Colours::white.withAlpha (0.12f);
    p.pointer = juce::Colour (0xff1a1a1d);
    p.plaque = juce::Colour (0xffefe6d0);
    p.arcStops = { gold, cherry };
    // The PEW knob is a drum skin seen from above: cherry rim, indigo / gold rings
    p.knobBands = { indigo };
    p.knobRings = { indigo, gold, indigo, gold, indigo };
    p.knobRim = cherry;
    p.pulse = cherry; // the halo on every hit above 80 %
    p.arrowLeft = gold;
    p.arrowRight = cherry;
    p.frameLeft = gold;
    p.frameRight = cherry;
    p.lowLabel = gold;    // PLAIN
    p.highLabel = cherry; // PEW
    return p;
}

/** SOLO | MULTI, bottom right: one pew at a time, or up to 8 overlapping. */
class PewPewEditor::ModeSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModeSwitch (juce::AudioParameterChoice& p, const gk::Palette& pal)
        : param (p), palette (pal), attachment (p, [this] (float) { repaint(); }, nullptr)
    {
        setTitle ("Voice mode");
        setTooltip (gk::tr ("SOLO : chaque note coupe la pr\xc3\xa9" "c\xc3\xa9" "dente. MULTI : jusqu'\xc3\xa0 8 pews se superposent",
                            "SOLO: each note cuts the previous one. MULTI: up to 8 pews overlap"));
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.12f));
        g.setColour (palette (gold).withAlpha (0.85f));
        g.drawText ("MODE", b.removeFromTop (13.0f), juce::Justification::centred);
        const auto r = b.withSizeKeepingCentre (b.getWidth(), 22.0f).reduced (1.5f);
        const float rad = r.getHeight() * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (1.5f, 2.5f), rad);
        g.setColour (palette (palette.outline));
        g.fillRoundedRectangle (r, rad);
        const bool solo = param.getIndex() == 1;
        // the lit half
        auto lit = r.reduced (2.0f);
        lit = solo ? lit.removeFromLeft (lit.getWidth() * 0.5f) : lit.removeFromRight (lit.getWidth() * 0.5f);
        g.setColour (palette (solo ? cherry : gold).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillRoundedRectangle (lit, lit.getHeight() * 0.5f);
        g.setFont (gk::GrooveFonts::font (10.5f).withExtraKerningFactor (0.05f));
        auto halves = r;
        const auto left = halves.removeFromLeft (halves.getWidth() * 0.5f);
        g.setColour (palette (solo ? palette.outline : palette.text).withAlpha (solo ? 1.0f : 0.55f));
        g.drawText ("SOLO", left, juce::Justification::centred);
        g.setColour (palette (solo ? palette.text : palette.outline).withAlpha (solo ? 0.55f : 1.0f));
        g.drawText ("MULTI", halves, juce::Justification::centred);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (r, rad, 2.0f);
        if (hasKeyboardFocus (false))
        {
            g.setColour (palette (palette.text).withAlpha (0.6f));
            g.drawRoundedRectangle (r.expanded (1.5f), rad + 1.5f, 1.0f);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (contains (e.getPosition()))
            set (e.position.x < (float) getWidth() * 0.5f); // click a half to choose it
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey)
            set (param.getIndex() != 1);
        else if (k == juce::KeyPress::leftKey)
            set (true);
        else if (k == juce::KeyPress::rightKey)
            set (false);
        else
            return false;
        return true;
    }

private:
    void set (bool solo) { attachment.setValueAsCompleteGesture (solo ? 1.0f : 0.0f); }

    juce::AudioParameterChoice& param;
    const gk::Palette& palette;
    juce::ParameterAttachment attachment;
    bool over = false;
};

/** WAVE: the preset's oscillator (PRESET) or another, a row of segments. */
class PewPewEditor::WaveSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    WaveSwitch (juce::AudioParameterChoice& p, const gk::Palette& pal)
        : param (p), palette (pal), attachment (p, [this] (float) { repaint(); }, nullptr)
    {
        setTitle ("Wave");
        setTooltip (gk::tr ("WAVE : PRESET garde l'oscillateur du preset ; SINE (sinus), TRI (triangle), SQUARE (carr\xc3\xa9, 8 bits), FM, METAL (cloche en modulation en anneau)",
                            "WAVE: PRESET keeps the preset's oscillator; SINE, TRI, SQUARE (8-bit), FM, METAL (ring-modulated bell)"));
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.14f));
        g.setColour (palette (gold).withAlpha (0.95f));
        g.drawText ("WAVE", b.removeFromLeft (50.0f), juce::Justification::centredLeft);
        const auto r = b.withSizeKeepingCentre (b.getWidth(), 22.0f).reduced (1.5f);
        g.setColour (palette (palette.outline));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        const int n = labels.size(), on = param.getIndex();
        const float w = (r.getWidth() - 4.0f) / (float) n;
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.04f));
        for (int i = 0; i < n; ++i)
        {
            const juce::Rectangle<float> seg (r.getX() + 2.0f + w * (float) i, r.getY() + 2.0f, w, r.getHeight() - 4.0f);
            if (i == on)
            {
                g.setColour (palette (i == 0 ? gold : cherry).withMultipliedBrightness (over ? 1.15f : 1.0f));
                g.fillRoundedRectangle (seg, seg.getHeight() * 0.5f);
            }
            g.setColour (palette (i == on ? (i == 0 ? palette.outline : palette.text) : palette.text).withAlpha (i == on ? 1.0f : 0.55f));
            g.drawText (labels[i], seg, juce::Justification::centred);
        }
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 2.0f);
        if (hasKeyboardFocus (false))
        {
            g.setColour (palette (palette.text).withAlpha (0.6f));
            g.drawRoundedRectangle (r.expanded (1.5f), r.getHeight() * 0.5f + 1.5f, 1.0f);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (contains (e.getPosition()) && e.position.x > 50.0f)
            choose ((int) ((e.position.x - 50.0f) / ((float) getWidth() - 50.0f) * (float) labels.size()));
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        const int i = param.getIndex();
        if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey)
            choose ((i + 1) % labels.size());
        else if (k == juce::KeyPress::leftKey)
            choose (i - 1);
        else if (k == juce::KeyPress::rightKey)
            choose (i + 1);
        else
            return false;
        return true;
    }

private:
    void choose (int i) { attachment.setValueAsCompleteGesture ((float) juce::jlimit (0, labels.size() - 1, i)); }

    juce::AudioParameterChoice& param;
    const gk::Palette& palette;
    juce::ParameterAttachment attachment;
    const juce::StringArray labels { "PRESET", "SINE", "TRI", "SQUARE", "FM", "METAL" };
    bool over = false;
};

/** "⋯": opens / closes the settings panel. */
class PewPewEditor::MoreButton final : public juce::Button
{
public:
    explicit MoreButton (const gk::Palette& p) : juce::Button ("Settings"), palette (p)
    {
        setClickingTogglesState (true);
        setTooltip (gk::tr ("Plus : onde, accord, d\xc3\xa9" "croissance, glide, d\xc3\xa9saccord, plage du bend, drive, clic, bruit, timbre, wobble, taille de la pi\xc3\xa8" "ce, "
                            "r\xc3\xa9injection et largeur de l'\xc3\xa9" "cho, v\xc3\xa9locit\xc3\xa9, suivi du clavier, roulement",
                            "More: wave, tune, decay, glide, detune, bend range, drive, click, noise, tone, wobble, room size, echo feedback and width, velocity, key track, roll"));
        setWantsKeyboardFocus (true);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (palette (getToggleState() ? gold : palette.surface).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        g.setColour (palette (getToggleState() ? palette.outline : palette.text));
        for (int i = -1; i <= 1; ++i)
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (b.getCentre().translated (7.0f * (float) i, 0.0f)));
        if (badge && ! getToggleState())
        {
            // a panel setting is off its neutral value: a small dot, top right
            const auto dot = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ b.getRight() - 3.0f, b.getY() + 3.0f });
            g.setColour (palette (palette.outline));
            g.fillEllipse (dot.expanded (1.5f));
            g.setColour (palette (cherry).brighter (0.2f));
            g.fillEllipse (dot);
        }
    }

    /** Something in the panel is off its neutral value. */
    void setBadge (bool on)
    {
        if (on != badge)
        {
            badge = on;
            setTooltip (gk::tr ("Plus : onde, accord, d\xc3\xa9" "croissance, glide, d\xc3\xa9saccord, plage du bend, drive, clic, bruit, timbre, wobble, taille de la pi\xc3\xa8" "ce, "
                                "r\xc3\xa9injection et largeur de l'\xc3\xa9" "cho, v\xc3\xa9locit\xc3\xa9, suivi du clavier, roulement",
                                "More: wave, tune, decay, glide, detune, bend range, drive, click, noise, tone, wobble, room size, "
                                "echo feedback and width, velocity, key track, roll")
                        + (on ? gk::tr (" (le point : certains sont modifi\xc3\xa9s ; RESET dans le panneau)",
                                        " (the dot: some are changed; RESET in the panel)")
                              : juce::String()));
            repaint();
        }
    }

private:
    const gk::Palette& palette;
    bool badge = false;
};

/** WAV: drag the last hit out as a file (rendered at the moment of the drag,
    with every setting of the moment, its ROOM and ECHO tails included). */
class PewPewEditor::HitChip final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    HitChip (PewPewProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        setTitle ("WAV");
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        updateTooltip();
        startTimerHz (5);
    }

    /** Where the WAVs go (tests, screenshots); created on the first export. */
    juce::File folder = bounce::defaultFolder();

    juce::File exportNow()
    {
        busy = true;
        repaint();
        if (auto* peer = getPeer())
            peer->performAnyPendingRepaintsNow();
        const auto file = bounce::writeHit (proc, folder, bounce::lastHit (proc));
        busy = false;
        failureTicks = file.existsAsFile() ? 0 : 15; // 3 s
        updateTooltip();
        repaint();
        return file;
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.12f));
        g.setColour (palette (gold).withAlpha (0.85f));
        g.drawText ("WAV", b.removeFromTop (13.0f), juce::Justification::centred);
        const auto r = b.withSizeKeepingCentre (b.getWidth(), 21.0f).reduced (1.5f).translated (0.0f, dragging ? 1.0f : 0.0f);
        const float rad = r.getHeight() * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (r.translated (1.5f, 2.5f), rad);
        const bool failed = failureTicks > 0;
        g.setColour (palette (failed ? juce::Colour (0xffc8443c) : cherry).brighter (over && ! failed ? 0.15f : 0.0f));
        g.fillRoundedRectangle (r, rad);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (r.reduced (0.75f), rad, 1.5f);
        g.setColour (palette (palette.text));
        g.setFont (gk::GrooveFonts::font (failed ? 10.0f : 11.5f).withExtraKerningFactor (0.05f));
        if (failed)
            g.drawText (gk::tr ("\xc3\x89" "CHEC", "FAILED"), r, juce::Justification::centred);
        else if (busy)
            g.drawText (juce::String::fromUTF8 ("\xe2\x80\xa2 \xe2\x80\xa2 \xe2\x80\xa2"), r, juce::Justification::centred);
        else
        {
            g.drawText (noteName(), r.withTrimmedRight (12.0f), juce::Justification::centred);
            juce::Path arrow; // out of the plugin
            const float cx = r.getRight() - 12.0f, cy = r.getCentreY();
            arrow.startNewSubPath (cx - 2.5f, cy + 2.5f);
            arrow.lineTo (cx + 2.5f, cy - 2.5f);
            arrow.startNewSubPath (cx - 1.0f, cy - 2.5f);
            arrow.lineTo (cx + 2.5f, cy - 2.5f);
            arrow.lineTo (cx + 2.5f, cy + 1.0f);
            g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (e.mods.isPopupMenu())
            showMenu();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 8)
            return;
        dragging = true;
        const auto file = exportNow();
        if (! file.existsAsFile())
        {
            dragging = false;
            repaint();
            return;
        }
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                     [safe = juce::Component::SafePointer<HitChip> (this)]
                                                                     {
                                                                         if (safe != nullptr)
                                                                         {
                                                                             safe->dragging = false;
                                                                             safe->repaint();
                                                                         }
                                                                     });
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu() && ! dragging && contains (e.getPosition()) && proc.lastHitFile.file.existsAsFile())
            proc.lastHitFile.file.revealToUser();
        dragging = false;
        repaint();
    }

private:
    juce::String noteName() const
    {
        const auto hit = bounce::lastHit (proc);
        return juce::MidiMessage::getMidiNoteName (hit.note, true, true, 3);
    }

    void updateTooltip()
    {
        if (failureTicks > 0)
            setTooltip (gk::tr ("Le WAV n'a pas pu \xc3\xaatre rendu ou \xc3\xa9" "crit (disque plein ? pas d'acc\xc3\xa8s \xc3\xa0 Musique/Pew Pew ?). R\xc3\xa9" "essaie.",
                                "The WAV could not be rendered or written (disk full? no access to Music/Pew Pew?). Try again."));
        else
            setTooltip (gk::tr ("Glisse-moi dans ton set ou dans un sampler : la derni\xc3\xa8re note jou\xc3\xa9" "e (", "Drag me into your set or a sampler: the last note played (")
                        + noteName()
                        + gk::tr (", m\xc3\xaame v\xc3\xa9locit\xc3\xa9) en WAV, avec tous les r\xc3\xa9glages du moment et les queues de la pi\xc3\xa8" "ce et de l'\xc3\xa9" "cho. "
                                  "Clic : montre le dernier fichier. Clic droit : ouvre le dossier.",
                                  ", same velocity) as a WAV, with every setting of the moment and its room and echo tails. "
                                  "Click: show the last file. Right-click: open the folder."));
    }

    void timerCallback() override
    {
        if (failureTicks > 0 && --failureTicks == 0)
        {
            updateTooltip();
            repaint();
        }
        const int note = proc.getPewDsp().getTelemetry().lastNote.load();
        if (note != shownNote)
        {
            shownNote = note;
            updateTooltip();
            repaint();
        }
    }

    void showMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader (gk::tr ("WAV : ", "WAV: ") + noteName() + gk::tr (" (la derni\xc3\xa8re note jou\xc3\xa9" "e)", " (the last note played)"));
        m.addItem (1, gk::tr ("Montrer le dernier fichier", "Show last file"), proc.lastHitFile.file.existsAsFile());
        m.addItem (2, gk::tr ("Ouvrir le dossier", "Open folder"));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<HitChip> (this)] (int result)
                         {
                             if (safe == nullptr)
                                 return;
                             if (result == 1)
                                 safe->proc.lastHitFile.file.revealToUser();
                             else if (result == 2 && safe->folder.createDirectory().wasOk())
                                 safe->folder.startAsProcess();
                         });
    }

    PewPewProcessor& proc;
    const gk::Palette& palette;
    bool over = false, dragging = false, busy = false;
    int failureTicks = 0, shownNote = -2;
};

/** ROLL drawn by hand (the MORE panel, under PLAY): one bar per hit (as many
    as HITS; the first is the note itself). LEVEL: drag up and down (0..100 %);
    PITCH: the switch, or alt-drag (−12..+12 semitones, whole). Double-click:
    that hit back to flat; right-click: shapes and reset. */
class RollEditor final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    RollEditor (PewPewProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
    {
        setTitle ("Roll pattern");
        setTooltip (gk::tr ("ROLL dessin\xc3\xa9 : une barre par coup du roulement (HITS). Glisse pour le niveau de chaque coup ; "
                            "PITCH (ou Alt + glisser) : sa hauteur, \xc2\xb1" "12 demi-tons. Double-clic : le coup revient \xc3\xa0 plat. "
                            "Clic droit : des formes. Les presets n'y touchent pas.",
                            "Drawn ROLL: one bar per hit of the roll (HITS). Drag for each hit's level; "
                            "PITCH (or Alt-drag): its pitch, \xc2\xb1" "12 semitones. Double-click: that hit back to flat. "
                            "Right-click: shapes. Presets leave it as it is."));
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        pattern = proc.getRollPattern();
        shownVersion = proc.getRollPatternVersion();
        shownHits = hits();
        startTimerHz (20);
    }

    /** Screenshots: shows PITCH instead of LEVEL. */
    void setPitchView (bool on)
    {
        pitchView = on;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        // caption row: ROLL, the value under the mouse, LEVEL | PITCH
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.14f));
        g.setColour (palette (gold).withAlpha (0.95f));
        g.drawText ("ROLL", b.withHeight (12.0f).withTrimmedLeft (6.0f), juce::Justification::centredLeft);
        const int shown = dragHit >= 0 ? dragHit : hoverHit;
        if (shown >= 0)
        {
            const auto i = (size_t) shown;
            const juce::String text = "HIT " + juce::String (shown + 1) + "   " + juce::String (juce::roundToInt (pattern.level[i] * 100.0f)) + " %   "
                                      + (pattern.pitch[i] > 0 ? "+" : "") + juce::String (pattern.pitch[i]) + " st";
            g.setColour (palette (cream).withAlpha (0.8f));
            g.drawText (text, b.withHeight (12.0f).withTrimmedLeft (52.0f), juce::Justification::centredLeft);
        }
        const auto sw = switchArea().toFloat();
        g.setColour (palette (palette.outline));
        g.fillRoundedRectangle (sw, sw.getHeight() * 0.5f);
        for (int k = 0; k < 2; ++k)
        {
            const auto seg = sw.reduced (1.5f).withWidth ((sw.getWidth() - 3.0f) * 0.5f).translated ((float) k * (sw.getWidth() - 3.0f) * 0.5f, 0.0f);
            const bool on = (k == 1) == pitchView;
            if (on)
            {
                g.setColour (palette (k == 0 ? gold : cherry));
                g.fillRoundedRectangle (seg, seg.getHeight() * 0.5f);
            }
            g.setFont (gk::GrooveFonts::font (8.5f).withExtraKerningFactor (0.06f));
            g.setColour (palette (on ? (k == 0 ? palette.outline : palette.text) : palette.text).withAlpha (on ? 1.0f : 0.55f));
            g.drawText (k == 0 ? "LEVEL" : "PITCH", seg, juce::Justification::centred);
        }
        g.setColour (palette (cream).withAlpha (0.25f));
        g.fillRect (6.0f, 13.0f, b.getWidth() - 12.0f, 1.0f);

        // the lane
        const auto lane = laneArea().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRoundedRectangle (lane.expanded (2.0f), 5.0f);
        const bool pitchNow = showingPitch();
        const float mid = lane.getCentreY();
        if (pitchNow)
        {
            g.setColour (palette (cream).withAlpha (0.18f)); // 0 st, and +-12 at the edges
            g.fillRect (lane.getX(), mid - 0.5f, lane.getWidth(), 1.0f);
        }
        const int n = shownHits;
        const float w = lane.getWidth() / (float) n;
        for (int k = 0; k < n; ++k)
        {
            const auto i = (size_t) k;
            const auto col = juce::Rectangle<float> (lane.getX() + w * (float) k, lane.getY(), w, lane.getHeight()).reduced (juce::jmin (2.0f, w * 0.12f), 0.0f);
            const bool hot = k == dragHit || (dragHit < 0 && k == hoverHit);
            g.setColour (palette (cream).withAlpha (0.06f));
            g.fillRect (col);
            if (! pitchNow)
            {
                const float h = col.getHeight() * pattern.level[i];
                g.setColour (palette (gold).withMultipliedBrightness (hot ? 1.2f : 1.0f).withAlpha (pattern.level[i] > 0.0f ? 0.95f : 0.0f));
                g.fillRect (col.withTop (col.getBottom() - h));
                if (pattern.pitch[i] != 0) // the other lane, as a dot: this hit is moved in pitch
                {
                    g.setColour (palette (cherry).brighter (0.25f));
                    g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ col.getCentreX(), col.getY() + 4.0f }));
                }
            }
            else
            {
                const float y = mid - (float) pattern.pitch[i] / 12.0f * (col.getHeight() * 0.5f);
                g.setColour (palette (cherry).brighter (0.25f).withMultipliedBrightness (hot ? 1.2f : 1.0f).withAlpha (0.95f));
                g.fillRect (juce::Rectangle<float>::leftTopRightBottom (col.getX(), juce::jmin (y, mid), col.getRight(), juce::jmax (y, mid)));
                g.fillRect (col.getX(), y - 1.0f, col.getWidth(), 2.0f);
                if (pattern.level[i] < 1.0f) // the other lane, faint: this hit's level
                {
                    g.setColour (palette (gold).withAlpha (0.35f));
                    g.fillRect (col.getX(), col.getBottom() - col.getHeight() * pattern.level[i] - 0.5f, col.getWidth(), 1.0f);
                }
            }
        }
        g.setColour (palette (gold).withAlpha (0.5f));
        g.drawRoundedRectangle (lane.expanded (2.0f), 5.0f, 1.0f);
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (hitAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            showMenu();
            return;
        }
        if (switchArea().contains (e.getPosition()))
        {
            pitchView = e.position.x >= (float) switchArea().getCentreX();
            repaint();
            return;
        }
        if (! laneArea().expanded (0, 4).contains (e.getPosition()))
            return;
        dragPitch = pitchView != e.mods.isAltDown(); // alt: the other lane
        last = e.position;
        drawAt (e.position, e.position);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragHit < 0 && ! dragging)
            return;
        drawAt (last, e.position);
        last = e.position;
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        dragging = false;
        dragHit = -1;
        setHover (hitAt (e.position));
        repaint();
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int k = hitAt (e.position);
        if (k < 0 || e.mods.isPopupMenu())
            return;
        auto p = pattern;
        p.resetHit (k);
        apply (p);
    }

private:
    juce::Rectangle<int> switchArea() const { return { getWidth() - 86, 0, 80, 12 }; }
    juce::Rectangle<int> laneArea() const { return getLocalBounds().withTrimmedTop (18).reduced (8, 2); }
    bool showingPitch() const { return dragging ? dragPitch : pitchView; }
    int hits() const { return juce::jlimit (2, RollPattern::maxHits, juce::roundToInt (proc.getKnobParameter (PewPewDsp::hitsKnob).convertFrom0to1 (proc.getKnobParameter (PewPewDsp::hitsKnob).getValue()))); }

    int hitAt (juce::Point<float> pt) const
    {
        const auto lane = laneArea().toFloat();
        if (! lane.expanded (0.0f, 4.0f).contains (pt))
            return -1;
        return juce::jlimit (0, shownHits - 1, (int) ((pt.x - lane.getX()) / lane.getWidth() * (float) shownHits));
    }

    void setHover (int k)
    {
        if (k != hoverHit)
        {
            hoverHit = k;
            repaint();
        }
    }

    /** A stroke from `a` to `b`: every bar it crosses gets the value under it. */
    void drawAt (juce::Point<float> a, juce::Point<float> b)
    {
        const auto lane = laneArea().toFloat();
        const float w = lane.getWidth() / (float) shownHits;
        auto column = [&] (float x) { return juce::jlimit (0, shownHits - 1, (int) ((x - lane.getX()) / w)); };
        const int ka = column (a.x), kb = column (b.x);
        auto p = pattern;
        for (int k = juce::jmin (ka, kb); k <= juce::jmax (ka, kb); ++k)
        {
            const float cx = lane.getX() + w * ((float) k + 0.5f);
            const float t = ka == kb || std::abs (b.x - a.x) < 1.0e-3f ? 1.0f : juce::jlimit (0.0f, 1.0f, (cx - a.x) / (b.x - a.x));
            const float y = ka == kb ? b.y : a.y + (b.y - a.y) * t;
            const float v = juce::jlimit (0.0f, 1.0f, (lane.getBottom() - y) / lane.getHeight()); // 0 bottom .. 1 top
            if (dragPitch)
                p.pitch[(size_t) k] = RollPattern::snapPitch ((v * 2.0f - 1.0f) * 12.0f);
            else
                p.level[(size_t) k] = RollPattern::snapLevel (v);
        }
        dragging = true;
        dragHit = kb;
        apply (p);
    }

    void apply (const RollPattern& p)
    {
        pattern = p;
        proc.setRollPattern (p);
        shownVersion = proc.getRollPatternVersion();
        repaint();
    }

    void showMenu()
    {
        using S = RollPattern::Shape;
        juce::PopupMenu m;
        m.addSectionHeader (gk::tr ("ROLL : formes sur ", "ROLL: shapes over ") + juce::String (shownHits) + gk::tr (" coups", " hits"));
        m.addItem (1, gk::tr ("Plat (niveaux)", "Flat (levels)"));
        m.addItem (2, gk::tr ("Mont\xc3\xa9" "e (fade in)", "Fade in"));
        m.addItem (3, gk::tr ("Descente (fade out)", "Fade out"));
        m.addItem (4, gk::tr ("Accent sur le 1", "Accent 1"));
        m.addSeparator();
        m.addItem (5, gk::tr ("Monte d'une octave (+12)", "Rise +12"));
        m.addItem (6, gk::tr ("Descend d'une octave (\xe2\x88\x92" "12)", "Fall \xe2\x88\x92" "12"));
        m.addSeparator();
        m.addItem (7, gk::tr ("R\xc3\xa9initialiser (100 %, 0 demi-ton)", "Reset (100 %, 0 st)"), ! pattern.isFlat());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<RollEditor> (this)] (int result)
                         {
                             if (safe == nullptr || result <= 0)
                                 return;
                             auto p = safe->pattern;
                             const int n = safe->shownHits;
                             const S shapes[] { S::flat, S::fadeIn, S::fadeOut, S::accent1, S::rise, S::fall };
                             if (result == 7)
                                 p = RollPattern();
                             else if (result <= 4) // the levels; the pitches stay
                                 p.level = RollPattern::make (shapes[result - 1], n).level;
                             else // the pitches; the levels stay
                                 p.pitch = RollPattern::make (shapes[result - 1], n).pitch;
                             if (result == 5 || result == 6)
                                 safe->pitchView = true;
                             else if (result <= 4)
                                 safe->pitchView = false;
                             safe->apply (p);
                         });
    }

    void timerCallback() override
    {
        const int v = proc.getRollPatternVersion(), h = hits();
        if (v != shownVersion && ! dragging)
        {
            shownVersion = v;
            pattern = proc.getRollPattern();
            repaint();
        }
        if (h != shownHits)
        {
            shownHits = h;
            hoverHit = juce::jmin (hoverHit, h - 1);
            repaint();
        }
    }

    PewPewProcessor& proc;
    const gk::Palette& palette;
    RollPattern pattern;
    int shownVersion = 0, shownHits = 5, hoverHit = -1, dragHit = -1;
    bool pitchView = false, dragPitch = false, dragging = false;
    juce::Point<float> last;
};

/** The settings the front panel leaves out: WAVE, then TOM, COLOUR, FX, PLAY. */
class PewPewEditor::SettingsPanel final : public juce::Component
{
public:
    SettingsPanel (PewPewProcessor& p, const gk::Palette& pal) : proc (p), palette (pal), wave (p.getWaveParameter(), pal)
    {
        setTitle ("More settings");
        addAndMakeVisible (wave);
        for (int row = 0; row < 4; ++row)
            for (int id : rows[row])
                if (id >= 0)
                {
                    knobs.push_back (std::make_unique<gk::SmallKnob> (p.getKnobParameter (id), palette, p.getConfig().knobs[(size_t) id].caption,
                                                                      palette (rowColour (row))));
                    addAndMakeVisible (*knobs.back());
                }
        reset.setTooltip (gk::tr ("RESET : tous les r\xc3\xa9glages de ce panneau reviennent au neutre (le preset tel quel, le ROLL dessin\xc3\xa9 \xc3\xa0 plat)",
                                  "RESET: every setting of this panel back to neutral (the preset as it is, the drawn ROLL flat)"));
        reset.onClick = [this] { resetAll(); };
        addAndMakeVisible (reset);
        addAndMakeVisible (roll);
    }

    RollEditor& getRollEditor() noexcept { return roll; }

    void resized() override
    {
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (headerH);
        reset.setBounds (getWidth() - 74, 6, 60, 20);
        wave.setBounds (area.getX() + 6, area.getY(), area.getWidth() - 12, waveH);
        const int top = area.getY() + waveH;
        size_t k = 0;
        for (int row = 0; row < 4; ++row)
        {
            const int count = rowCount (row), slotW = area.getWidth() / count;
            for (int col = 0; col < count; ++col)
                knobs[k++]->setBounds (juce::Rectangle<int> (area.getX() + col * slotW, top + row * rowH + 13, slotW, rowH - 13)
                                           .withSizeKeepingCentre (64, rowH - 13));
        }
        // the drawn ROLL, under PLAY
        roll.setBounds (area.getX(), top + 4 * rowH + 1, area.getWidth(), getHeight() - 8 - (top + 4 * rowH + 1));
    }

    /** Is any setting of the panel off its neutral value? */
    bool anyChanged() const
    {
        if (proc.getWaveParameter().getIndex() != 0 || ! proc.getRollPattern().isFlat())
            return true;
        const auto& specs = proc.getConfig().knobs;
        for (int id = PewPewDsp::tuneKnob; id < PewPewDsp::numKnobs; ++id)
        {
            auto& param = proc.getKnobParameter (id);
            if (std::abs (param.convertFrom0to1 (param.getValue()) - specs[(size_t) id].defaultValue) > 1.0e-4f)
                return true;
        }
        return false;
    }

    /** RESET: every knob of the panel and WAVE to neutral (one undo step each, as the host sees it). */
    void resetAll()
    {
        const auto& specs = proc.getConfig().knobs;
        auto set = [] (juce::RangedAudioParameter& param, float plain)
        {
            const float v = param.convertTo0to1 (plain);
            if (std::abs (param.getValue() - v) < 1.0e-6f)
                return;
            param.beginChangeGesture();
            param.setValueNotifyingHost (v);
            param.endChangeGesture();
        };
        for (int id = PewPewDsp::tuneKnob; id < PewPewDsp::numKnobs; ++id)
            set (proc.getKnobParameter (id), specs[(size_t) id].defaultValue);
        set (proc.getWaveParameter(), 0.0f);
        proc.setRollPattern (RollPattern()); // the drawn ROLL flat
    }

    void setChanged (bool changed) { reset.setLit (changed); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (2.0f, 4.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (palette (indigo), b.getCentreX(), b.getY(), palette (palette.backgroundEdge), b.getCentreX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (palette (gold).withAlpha (0.8f));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, 2.0f);
        g.setColour (palette (cream).withAlpha (0.85f));
        g.setFont (gk::GrooveFonts::font (12.0f).withExtraKerningFactor (0.2f));
        g.drawText ("MORE", b.withHeight ((float) headerH), juce::Justification::centred);
        const auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (headerH + waveH);
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.14f));
        const char* captions[] { "TOM", "COLOUR", "FX", "PLAY" };
        for (int row = 0; row < 4; ++row)
        {
            const auto r = juce::Rectangle<int> (area.getX() + 6, area.getY() + row * rowH, area.getWidth() - 12, 12).toFloat();
            g.setColour (palette (rowColour (row)).withAlpha (0.95f));
            g.drawText (captions[row], r, juce::Justification::centredLeft);
            g.setColour (palette (cream).withAlpha (0.25f));
            g.fillRect (r.getX(), r.getBottom() + 1.0f, r.getWidth(), 1.0f);
        }
    }

private:
    /** RESET, top right of the panel: lit when something is changed. */
    class ResetChip final : public juce::Button
    {
    public:
        explicit ResetChip (const gk::Palette& p) : juce::Button ("Reset"), palette (p) { setWantsKeyboardFocus (true); }
        void setLit (bool on)
        {
            if (on != lit)
            {
                lit = on;
                setEnabled (on);
                repaint();
            }
        }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.5f).translated (0.0f, down ? 1.0f : 0.0f);
            g.setColour (palette (lit ? cherry : palette.surface).withMultipliedBrightness (over && lit ? 1.15f : 1.0f).withMultipliedAlpha (lit ? 1.0f : 0.6f));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            g.setColour (palette (palette.outline));
            g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
            g.setColour (palette (palette.text).withAlpha (lit ? 1.0f : 0.4f));
            g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.1f));
            g.drawText ("RESET", b, juce::Justification::centred);
        }

    private:
        const gk::Palette& palette;
        bool lit = true;
    };

    static juce::Colour rowColour (int row) { return row % 2 == 0 ? gold : cherry.brighter (0.25f); }
    static constexpr int headerH = 28, waveH = 34, rowH = 70; // (+ the drawn ROLL under PLAY)
    // TOM (with BEND, the pitch wheel's range), COLOUR, FX, PLAY (with the roll's HUMAN)
    static constexpr int rows[4][5] { { PewPewDsp::tuneKnob, PewPewDsp::decayKnob, PewPewDsp::glideKnob, PewPewDsp::detuneKnob, PewPewDsp::bendKnob },
                                      { PewPewDsp::driveKnob, PewPewDsp::clickKnob, PewPewDsp::noiseKnob, PewPewDsp::toneKnob, -1 },
                                      { PewPewDsp::wobbleKnob, PewPewDsp::spaceKnob, PewPewDsp::feedbackKnob, PewPewDsp::widthKnob, -1 },
                                      { PewPewDsp::velKnob, PewPewDsp::keyTrackKnob, PewPewDsp::hitsKnob, PewPewDsp::rushKnob, PewPewDsp::humanKnob } };
    static int rowCount (int row)
    {
        int n = 0;
        for (int id : rows[row])
            n += id >= 0 ? 1 : 0;
        return n;
    }
    PewPewProcessor& proc;
    const gk::Palette& palette;
    WaveSwitch wave;
    std::vector<std::unique_ptr<gk::SmallKnob>> knobs;
    ResetChip reset { palette };
    RollEditor roll { proc, palette };
};

PewPewEditor::PewPewEditor (PewPewProcessor& p)
    : OneKnobEditor (p, makePalette(), "Pew Pew",
                     [&p] (gk::AudioFeatures&, const gk::Palette& palette) { return std::make_unique<TomiMascot> (p, palette); }),
      proc (p)
{
    getMascot().setBounds (10, 58, 400, 172); // Tomi and his drum need the whole band
    // SOLO | MULTI bottom right, under SYNC
    mode = std::make_unique<ModeSwitch> (p.getModeParameter(), getPalette());
    addToCanvas (*mode, { 330, 414, 86, 38 });
    // "⋯" left, above ROOM (VOL's place on the right); its panel over Tomi and the knob
    panel = std::make_unique<SettingsPanel> (p, getPalette());
    addToCanvas (*panel, { 4, 50, 412, 418 }); // (wide enough to cover SYNC and MODE)
    panel->setVisible (false);
    more = std::make_unique<MoreButton> (getPalette());
    addToCanvas (*more, closedButton);
    more->onClick = [this] { setPanelOpen (more->getToggleState()); };
    // WAV: drag the last hit out (left, above "⋯")
    hitChip = std::make_unique<HitChip> (p, getPalette());
    addToCanvas (*hitChip, hitChipBounds);
    hitChip->toBehind (panel.get());
}

PewPewEditor::~PewPewEditor() = default;

juce::File PewPewEditor::exportLastHit()
{
    return hitChip->exportNow();
}

void PewPewEditor::setHitFolder (const juce::File& f)
{
    hitChip->folder = f;
}

void PewPewEditor::setPanelOpen (bool open)
{
    more->setToggleState (open, juce::dontSendNotification);
    panel->setVisible (open);
    // open: the button moves into the panel's top-left corner (it closes it
    // from there instead of covering a knob)
    more->setBounds (open ? openButton : closedButton);
}

void PewPewEditor::setRollPitchView (bool on)
{
    panel->getRollEditor().setPitchView (on);
}

void PewPewEditor::setHitOverride (float secondsAgo)
{
    static_cast<TomiMascot&> (getMascot()).setHitOverride (secondsAgo);
}

void PewPewEditor::editorTick (double)
{
    auto& tomi = static_cast<TomiMascot&> (getMascot());
    const float amount = proc.getAmountParameter().getValue();
    // The skin breathes with the pitch of each hit; above 80 % a halo pulses
    getKnob().setSkinLift (tomi.skinLift());
    getKnob().setPulse (amount > 0.8f ? tomi.hitEnvelope() : 0.0f);
    // the "⋯" dot and RESET: is anything in the panel off its neutral value?
    const bool changed = panel->anyChanged();
    more->setBadge (changed);
    panel->setChanged (changed);
}
} // namespace pp
