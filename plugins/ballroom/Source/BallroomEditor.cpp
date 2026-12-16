#include "BallroomEditor.h"
#include "MiraMascot.h"
#include "Sparkles.h"

namespace bl
{
namespace
{
    // Mira's colours: silver facets, the night, champagne, her gold shoes and rim, the navy of her glasses
    const juce::Colour silver (0xffc9ced6), silverDeep (0xff8b93a3), night (0xff14101f), champagne (0xffe8d8b0), gold (0xffd9a928),
        navy (0xff1c2a6b), white (0xffffffff);

    /** The animations at ~30 frames a second (the editor ticks on every
        vblank): true when a frame is due, `dt` then the time since the last one. */
    struct FrameCap
    {
        double owed = 0.0;
        bool due (double& dt)
        {
            owed += dt;
            if (owed < 1.0 / 30.0 - 1.0e-4)
                return false;
            dt = juce::jmin (owed, 0.25);
            owed = 0.0;
            return true;
        }
    };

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

    /** A pill-shaped text button (the ROOM panel's options). */
    class Pill final : public juce::Button
    {
    public:
        Pill (const juce::String& name, const gk::Palette& p) : juce::Button (name), palette (p) {}
        juce::String text;
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool on = getToggleState();
            g.setColour (palette (on ? champagne : palette.surface).withMultipliedBrightness (over ? 1.15f : 1.0f));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            g.setColour (palette (on ? night : champagne.withAlpha (0.85f)));
            g.setFont (gk::GrooveFonts::font (10.0f).withExtraKerningFactor (0.1f));
            g.drawText (text, b, juce::Justification::centred);
        }

    private:
        const gk::Palette& palette;
    };
} // namespace

/** SPACE's face: a mirror ball — facets on a sphere (rows of latitude, the
    columns turning with the knob), each a shade of silver with now and then
    a white flash or a touch of navy, the sphere's shading over them and a
    gold rim. The knob's cap is drawn on top by BigKnob. */
static void paintMirrorFace (juce::Graphics& g, juce::Rectangle<float> body, float value, float angle)
{
    juce::ignoreUnused (value);
    const auto c = body.getCentre();
    const float r = 0.5f * juce::jmin (body.getWidth(), body.getHeight());
    juce::Graphics::ScopedSaveState state (g);
    juce::Path disc;
    disc.addEllipse (body);
    g.reduceClipRegion (disc);
    g.setColour (silverDeep.darker (0.6f));
    g.fillEllipse (body);
    constexpr int rows = 11, cols = 22;
    const float pi = juce::MathConstants<float>::pi;
    auto shade = [] (int i, int j)
    {
        auto x = (std::uint32_t) (i * 73856093) ^ (std::uint32_t) (j * 19349663);
        x ^= x >> 13;
        x *= 0x5bd1e995u;
        x ^= x >> 15;
        const float h = (float) (x & 0xffffu) / 65535.0f;
        if (h > 0.93f)
            return white;
        if (h < 0.06f)
            return navy.interpolatedWith (silver, 0.35f);
        return silverDeep.interpolatedWith (silver, h);
    };
    const float spin = angle; // the facets turn with the knob
    for (int i = 0; i < rows; ++i)
    {
        const float lat0 = -0.5f * pi + pi * (float) i / rows, lat1 = -0.5f * pi + pi * (float) (i + 1) / rows;
        for (int j = 0; j < cols; ++j)
        {
            const float lon0 = 2.0f * pi * (float) j / cols + spin, lon1 = 2.0f * pi * (float) (j + 1) / cols + spin;
            if (std::cos (0.5f * (lon0 + lon1)) < -0.05f)
                continue; // the back of the ball
            auto pt = [&] (float lat, float lon) { return juce::Point<float> (c.x + r * std::cos (lat) * std::sin (lon), c.y - r * std::sin (lat)); };
            juce::Path q;
            q.startNewSubPath (pt (lat0, lon0));
            q.lineTo (pt (lat0, lon1));
            q.lineTo (pt (lat1, lon1));
            q.lineTo (pt (lat1, lon0));
            q.closeSubPath();
            g.setColour (shade (i, j));
            g.fillPath (q);
            g.setColour (night.withAlpha (0.55f));
            g.strokePath (q, juce::PathStrokeType (0.8f));
        }
    }
    // the sphere's light: bright upper left, dark lower right
    juce::ColourGradient light (white.withAlpha (0.35f), c.x - 0.45f * r, c.y - 0.5f * r, night.withAlpha (0.55f), c.x + 0.7f * r, c.y + 0.8f * r, true);
    g.setGradientFill (light);
    g.fillEllipse (body);
    // the gold rim
    g.setColour (gold);
    g.drawEllipse (body.reduced (1.5f), 3.0f);
}

gk::Palette BallroomEditor::makePalette()
{
    gk::Palette p;
    p.background = juce::Colour (0xff221b33); // the night, a touch lighter in the middle
    p.backgroundEdge = night;
    p.surface = juce::Colour (0xff302845);
    p.outline = juce::Colour (0xff09070f);
    p.text = champagne;
    p.accent = gold;
    p.beret = gold; // power button, "LALZIN"
    p.track = white.withAlpha (0.12f);
    p.pointer = night;
    p.plaque = champagne;
    p.arcStops = { silver, champagne, gold };
    // SPACE: a mirror ball seen from the front, facets of silver, a gold rim
    p.knobBands = { silver, silverDeep, white.withAlpha (1.0f).interpolatedWith (silver, 0.4f), silverDeep, silver, silverDeep };
    p.knobRings = {};
    p.knobRim = gold;
    p.pulse = champagne;
    p.arrowLeft = silver;
    p.arrowRight = gold;
    p.frameLeft = silver;
    p.frameRight = gold;
    p.lowLabel = silver;  // DRY
    p.highLabel = gold;   // WET
    return p;
}

/** ROOM: opens / closes the panel with every setting. */
class BallroomEditor::RoomButton final : public juce::Button
{
public:
    explicit RoomButton (const gk::Palette& p) : juce::Button ("ROOM"), palette (p)
    {
        setClickingTogglesState (true);
        setTooltip (gk::tr ("ROOM : tous les r\xc3\xa9glages (MAIN, EARLY, LATE), les courbes de d\xc3\xa9" "croissance, le mode et FREEZE",
                            "ROOM: every setting (MAIN, EARLY, LATE), the decay curves, the mode and FREEZE"));
        setWantsKeyboardFocus (true);
    }
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        // (the pill 70 x 28 in the middle; the rest: a bigger hit area)
        const auto b = getLocalBounds().toFloat().withSizeKeepingCentre (70.0f, 28.0f).reduced (2.0f);
        g.setColour (palette (getToggleState() ? gold : palette.surface).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 2.0f);
        g.setColour (palette (getToggleState() ? night : champagne));
        g.setFont (gk::GrooveFonts::font (11.0f).withExtraKerningFactor (0.14f));
        g.drawText ("ROOM", b, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
};

/** CUSTOM: lit when a ROOM setting moved since the preset was loaded; a
    click brings the preset's room back (SPACE, the dry / wet, stays). */
class BallroomEditor::CustomChip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CustomChip (const gk::Palette& p) : palette (p)
    {
        setTitle ("Custom");
        setInterceptsMouseClicks (false, false);
        set (false);
    }
    std::function<void()> onRestore;
    void set (bool on)
    {
        if (on != lit || getTooltip().isEmpty())
        {
            lit = on;
            setInterceptsMouseClicks (lit, false);
            setMouseCursor (lit ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            setTooltip (lit ? gk::tr ("CUSTOM : la salle a \xc3\xa9t\xc3\xa9 modifi\xc3\xa9" "e dans ROOM. Clique pour retrouver la salle du preset (SPACE ne bouge pas).",
                                      "CUSTOM: the room was changed in ROOM. Click to get the preset's room back (SPACE stays).")
                            : gk::tr ("CUSTOM s'allume quand tu modifies la salle dans ROOM ; un clic ram\xc3\xa8ne alors la salle du preset.",
                                      "CUSTOM lights when you change the room in ROOM; a click then brings the preset's room back."));
            repaint();
        }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (lit && getLocalBounds().contains (e.getPosition()) && onRestore)
            onRestore();
    }
    void paint (juce::Graphics& g) override
    {
        // (the chip 74 x 20 in the middle; the rest: a bigger hit area)
        const auto b = getLocalBounds().toFloat().withSizeKeepingCentre (74.0f, 20.0f).reduced (1.0f);
        g.setColour (palette (lit ? champagne : palette.surface).withAlpha (lit ? 0.95f : 0.5f).withMultipliedBrightness (lit && isMouseOver() ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (lit ? night : champagne.withAlpha (0.4f)));
        g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.14f));
        g.drawText ("CUSTOM", b, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
    bool lit = false;
};

/** FREEZE on the face (the same parameter as ROOM > LATE): a click toggles
    it; pressed and held (longer than holdSeconds), it is frozen only while
    held and lets go on release (the momentary freeze). Switched on over
    silence, it waits for a sound (it pulses until then). */
class BallroomEditor::FreezeButton final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr double holdSeconds = 0.35;

    FreezeButton (juce::AudioParameterChoice& p, BallroomDsp::Telemetry& t, const gk::Palette& pal) : param (p), telemetry (t), palette (pal)
    {
        setTitle ("Freeze");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (gk::tr ("FREEZE : la queue de la reverb tient ind\xc3\xa9" "finiment, plus rien n'entre. Clic : marche / arr\xc3\xaat. Clic maintenu : fig\xc3\xa9 seulement tant que tu tiens. "
                            "Activ\xc3\xa9 sur du silence, il attend le prochain son et le fige.",
                            "FREEZE: the tail holds forever, nothing new comes in. Click: on / off. Press and hold: frozen only while you hold it. "
                            "Switched on over silence, it waits for the next sound and holds that."));
        setWantsKeyboardFocus (true);
    }

    bool isOn() const { return param.getIndex() == 1; }

    void mouseDown (const juce::MouseEvent&) override
    {
        pressedAt = juce::Time::currentTimeMillis();
        wasOn = isOn();
        pressed = true;
        param.beginChangeGesture();
        if (! wasOn)
            setOn (true); // (at once: a hold freezes from the press)
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (! pressed)
            return;
        pressed = false;
        const bool held = (double) (juce::Time::currentTimeMillis() - pressedAt) >= 1000.0 * holdSeconds;
        if (wasOn && ! held)
            setOn (false); // a click on a frozen tail lets it go
        else if (! wasOn && held)
            setOn (false); // the momentary freeze: released, it lets go
        param.endChangeGesture();
        repaint();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::spaceKey && k != juce::KeyPress::returnKey)
            return false;
        param.beginChangeGesture();
        setOn (! isOn());
        param.endChangeGesture();
        return true;
    }

    /** ~30 fps from the editor: repaints only when what it shows changes. */
    void tick (double dt)
    {
        if (! cap.due (dt))
            return;
        const bool armed = isOn() && telemetry.freezeArmed.load (std::memory_order_relaxed);
        const int key = (isOn() ? 1 : 0) + (armed ? 2 : 0) + (pressed ? 4 : 0);
        if (armed)
            pulse = std::fmod (pulse + (float) dt * 1.5f, 1.0f);
        if (key != shown || armed)
        {
            shown = key;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const bool on = isOn();
        const bool armed = (shown & 2) != 0;
        // (the pill 70 x 26 in the middle; the rest: a bigger hit area)
        const auto b = getLocalBounds().toFloat().withSizeKeepingCentre (70.0f, 26.0f).reduced (2.0f);
        const float glow = armed ? 0.55f + 0.45f * std::sin (juce::MathConstants<float>::twoPi * pulse) : 1.0f;
        g.setColour (palette (on ? juce::Colour (0xffdcecff) : palette.surface).withAlpha (on ? glow : 1.0f)
                         .withMultipliedBrightness (isMouseOver() && ! on ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (on ? silver : palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, on ? 1.5f : 2.0f);
        g.setColour (palette (on ? night : champagne));
        g.setFont (gk::GrooveFonts::font (10.5f).withExtraKerningFactor (0.14f));
        g.drawText (pressed && ! wasOn ? "HOLD" : "FREEZE", b, juce::Justification::centred);
        if (hasKeyboardFocus (false))
        {
            g.setColour (palette (gold).withAlpha (0.8f));
            g.drawRoundedRectangle (b.expanded (2.0f), b.getHeight() * 0.5f + 2.0f, 1.0f);
        }
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

private:
    void setOn (bool on) { param.setValueNotifyingHost (param.convertTo0to1 (on ? 1.0f : 0.0f)); }

    juce::AudioParameterChoice& param;
    BallroomDsp::Telemetry& telemetry;
    const gk::Palette& palette;
    juce::int64 pressedAt = 0;
    bool wasOn = false, pressed = false;
    int shown = -1;
    float pulse = 0.0f;
    FrameCap cap;
};

/** The ROOM panel: three tabs of settings over Mira and SPACE. */
class BallroomEditor::RoomPanel final : public juce::Component
{
public:
    RoomPanel (BallroomProcessor& p, const gk::Palette& pal) : palette (pal), decayView (p, pal)
    {
        setTitle ("Room settings");
        const char* tabNames[] { "MAIN", "EARLY", "LATE" };
        for (int t = 0; t < 3; ++t)
        {
            auto b = std::make_unique<TabButton> (tabNames[t], pal);
            b->onClick = [this, t] { setTab (t); };
            addAndMakeVisible (*b);
            tabs.push_back (std::move (b));
        }
        using K = BallroomDsp;
        auto add = [&] (int onTab, K::Knob k, juce::Colour c)
        {
            knobs.push_back ({ onTab, std::make_unique<gk::SmallKnob> (p.getKnob (k), pal, p.getConfig().knobs[(size_t) k].caption, c) });
            addChildComponent (*knobs.back().knob);
        };
        for (auto k : { K::mixKnob, K::predelayKnob, K::decayKnob, K::highCutKnob, K::depthKnob, K::clearKnob })
            add (0, k, k == K::decayKnob || k == K::depthKnob || k == K::clearKnob ? gold : silver);
        // (CLEAR: the tail steps back, band by band, where the dry plays, and blooms in the gaps: Clear.h)
        for (auto k : { K::earlySizeKnob, K::earlyCrossKnob, K::earlyModRateKnob, K::earlyModDepthKnob, K::earlySendKnob, K::diffusionKnob })
            add (1, k, k == K::earlySizeKnob || k == K::earlySendKnob ? gold : silver);
        for (auto k : { K::lateSizeKnob, K::lateCrossKnob, K::lateModRateKnob, K::lateModDepthKnob, K::bassMultKnob, K::bassXoverKnob, K::highMultKnob,
                        K::highXoverKnob })
            add (2, k, k == K::lateSizeKnob || k == K::bassMultKnob || k == K::highMultKnob ? gold : silver);
        mode = std::make_unique<gk::ChoiceSelector> (p.getChoice (K::modeChoice), "MODE", gold, pal);
        mode->setTooltip (gk::tr ("MODE : Studio (une petite pi\xc3\xa8" "ce dense), Club (chaud, premi\xc3\xa8res r\xc3\xa9" "flexions marqu\xc3\xa9" "es), Ballroom (une grande salle), "
                                  "Plate (brillant, sans premi\xc3\xa8res r\xc3\xa9" "flexions), Mirror (m\xc3\xa9tallique, scintillant), Space (immense, tr\xc3\xa8s modul\xc3\xa9), "
                                  "Gate (la reverb coup\xc3\xa9" "e des ann\xc3\xa9" "es 80)",
                                  "MODE: Studio (a small dense room), Club (warm, marked early), Ballroom (a big hall), Plate (bright, no early), "
                                  "Mirror (metallic, shimmering), Space (huge, very modulated), Gate (the 80s gated burst)"));
        addChildComponent (*mode);
        freeze = std::make_unique<gk::ChoiceSelector> (p.getChoice (K::freezeChoice), "FREEZE", champagne, pal);
        freeze->setTooltip (gk::tr ("FREEZE : la queue de la reverb tient ind\xc3\xa9" "finiment, plus rien n'entre (aussi en fa\xc3\xa7" "ade, au-dessus de ROOM)",
                                    "FREEZE: the tail holds forever, nothing new comes in (also on the front, above ROOM)"));
        addChildComponent (*freeze);
        addChildComponent (decayView);
        // the options: PREDELAY synced to the tempo, the tail after a bypass
        sync = std::make_unique<Pill> ("Predelay sync", pal);
        sync->setTooltip (gk::tr ("PREDELAY SYNC : FREE = le potard PREDELAY (ms) ; ou une valeur de note au tempo du morceau (1/64 \xc3\xa0 1/8)",
                                  "PREDELAY SYNC: FREE = the PREDELAY knob (ms); or a note value at the song's tempo (1/64 to 1/8)"));
        sync->onClick = [this, &p]
        {
            juce::PopupMenu m;
            for (int k = 0; k < BallroomDsp::numSyncs; ++k)
                m.addItem (k + 1, k == 0 ? gk::tr ("FREE (le potard)", "FREE (the knob)") : juce::String (BallroomDsp::predelaySyncName (k)), true, p.getPredelaySync() == k);
            juce::Component::SafePointer<RoomPanel> self (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (sync.get()), [self, &p] (int r)
            {
                if (r > 0)
                    p.setPredelaySync (r - 1);
                if (self != nullptr)
                    self->updateOptions();
            });
        };
        addChildComponent (*sync);
        tail = std::make_unique<Pill> ("Tail on bypass", pal);
        tail->setTooltip (gk::tr ("TAIL ON BYPASS : activ\xc3\xa9, le bypass laisse la queue de la reverb s'\xc3\xa9teindre par-dessus le son sec (plus rien n'entre) ; "
                                  "d\xc3\xa9sactiv\xc3\xa9, le bypass rend le son sec tout de suite",
                                  "TAIL ON BYPASS: on, bypassing lets the reverb's tail ring out over the dry (nothing new goes in); off, bypass is the dry at once"));
        tail->onClick = [this, &p]
        {
            p.setTailAfterBypass (! p.getTailAfterBypass());
            updateOptions();
        };
        addChildComponent (*tail);
        procRef = &p;
        updateOptions();
        setTab (0);
    }

    void updateOptions()
    {
        const int s = shownSync = procRef->getPredelaySync();
        sync->text = juce::String ("PREDELAY ") + (s == 0 ? juce::String ("FREE") : juce::String (BallroomDsp::predelaySyncName (s)));
        sync->setToggleState (s != 0, juce::dontSendNotification);
        tail->text = juce::String ("TAIL ON BYPASS ") + (procRef->getTailAfterBypass() ? "ON" : "OFF");
        tail->setToggleState (procRef->getTailAfterBypass(), juce::dontSendNotification);
        sync->repaint();
        tail->repaint();
    }

    void setTab (int t)
    {
        tab = juce::jlimit (0, 2, t);
        for (int i = 0; i < 3; ++i)
            tabs[(size_t) i]->setToggleState (i == tab, juce::dontSendNotification);
        for (auto& k : knobs)
            k.knob->setVisible (k.tab == tab);
        mode->setVisible (tab == 0);
        decayView.setVisible (tab == 0);
        sync->setVisible (tab == 0);
        tail->setVisible (tab == 0);
        freeze->setVisible (tab == 2);
        resized();
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (12, 8);
        area.removeFromTop (24); // the title
        auto tabRow = area.removeFromTop (26);
        const int tw = tabRow.getWidth() / 3;
        for (auto& t : tabs)
            t->setBounds (tabRow.removeFromLeft (tw).reduced (3, 0));
        area.removeFromTop (8);
        const int slot = area.getWidth() / 4, rowH = 84;
        int i = 0;
        for (auto& k : knobs)
            if (k.tab == tab)
            {
                const int col = tab == 0 && i == 5 ? 3 : i % 4; // MAIN: CLEAR right of MODE
                k.knob->setBounds (juce::Rectangle<int> (area.getX() + col * slot, area.getY() + (i / 4) * rowH, slot, rowH).withSizeKeepingCentre (66, 72));
                ++i;
            }
        if (tab == 0)
        {
            // MAIN: MIX PREDELAY DECAY HIGH CUT / DEPTH, MODE, CLEAR / the decay curves
            mode->setBounds (juce::Rectangle<int> (area.getX() + slot, area.getY() + rowH, slot * 2, rowH).withSizeKeepingCentre (slot * 2 - 16, 38));
            auto options = area.withTrimmedTop (2 * rowH + 2).withHeight (24);
            sync->setBounds (options.removeFromLeft (options.getWidth() / 2).reduced (6, 1));
            tail->setBounds (options.reduced (6, 1));
            decayView.setBounds (area.withTrimmedTop (2 * rowH + 30));
        }
        if (tab == 2)
            freeze->setBounds (juce::Rectangle<int> (area.getX(), area.getY() + 2 * rowH + 8, area.getWidth(), 40).withSizeKeepingCentre (130, 38));
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (b.translated (2.0f, 4.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (palette (juce::Colour (0xff2b2240)), b.getCentreX(), b.getY(), palette (night), b.getCentreX(), b.getBottom(), false));
        g.fillRoundedRectangle (b, 12.0f);
        g.setColour (palette (gold).withAlpha (0.8f));
        g.drawRoundedRectangle (b.reduced (1.0f), 12.0f, 2.0f);
        g.setColour (palette (champagne).withAlpha (0.9f));
        g.setFont (gk::GrooveFonts::font (12.0f).withExtraKerningFactor (0.2f));
        g.drawText ("ROOM", b.withHeight (30.0f).translated (0.0f, 4.0f), juce::Justification::centred);
    }

    void tick (double dt)
    {
        decayView.tick (dt);
        if (procRef->getPredelaySync() != shownSync || procRef->getTailAfterBypass() != tail->getToggleState())
            updateOptions(); // (a session loaded with the panel open)
    }

private:
    class TabButton final : public juce::Button
    {
    public:
        TabButton (const juce::String& name, const gk::Palette& p) : juce::Button (name), palette (p) {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool on = getToggleState();
            g.setColour (palette (on ? champagne : palette.surface).withMultipliedBrightness (over && ! on ? 1.2f : 1.0f));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            g.setColour (palette (on ? night : champagne.withAlpha (0.7f)));
            g.setFont (gk::GrooveFonts::font (10.5f).withExtraKerningFactor (0.14f));
            g.drawText (getName(), b, juce::Justification::centred);
        }

    private:
        const gk::Palette& palette;
    };

    /** The decay, drawn: the early reflections (bars over EARLY SIZE, as
        loud as DEPTH leaves them) and the late tail of the lows, mids and
        highs (-60 dB at DECAY x BASS MULT, DECAY, DECAY x HIGH MULT), a light
        running along it; FREEZE: flat lines. */
    class DecayView final : public juce::Component
    {
    public:
        DecayView (BallroomProcessor& p, const gk::Palette& pal) : proc (p), palette (pal) { setInterceptsMouseClicks (false, false); }
        void tick (double dt)
        {
            if (! cap.due (dt))
                return;
            const float decay = value (BallroomDsp::decayKnob);
            const bool frozen = proc.getChoice (BallroomDsp::freezeChoice).getIndex() == 1;
            // what the curves show: repainted when it changes, or for the running light (not frozen)
            float key = frozen ? 1.0f : 0.0f;
            for (auto k : { BallroomDsp::decayKnob, BallroomDsp::bassMultKnob, BallroomDsp::highMultKnob, BallroomDsp::depthKnob,
                            BallroomDsp::earlySizeKnob, BallroomDsp::predelayKnob })
                key = key * 1.618f + proc.getKnob (k).getValue();
            if (! frozen)
                phase = std::fmod (phase + (float) dt / juce::jmax (0.4f, juce::jmin (6.0f, decay)), 1.0f);
            if (! frozen || ! juce::exactlyEqual (key, shownKey))
            {
                shownKey = key;
                repaint();
            }
        }
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat();
            g.setColour (palette (night).withAlpha (0.6f));
            g.fillRoundedRectangle (b, 8.0f);
            const auto plot = b.reduced (10.0f, 8.0f).withTrimmedBottom (12.0f);
            const float decay = value (BallroomDsp::decayKnob), bass = value (BallroomDsp::bassMultKnob), high = value (BallroomDsp::highMultKnob);
            const float depth = value (BallroomDsp::depthKnob), earlyMs = value (BallroomDsp::earlySizeKnob), pre = value (BallroomDsp::predelayKnob);
            const bool frozen = proc.getChoice (BallroomDsp::freezeChoice).getIndex() == 1;
            const float span = juce::jlimit (0.5f, 30.0f, 1.15f * decay * juce::jmax (1.0f, bass)); // seconds shown
            auto x = [&] (float t) { return plot.getX() + plot.getWidth() * juce::jlimit (0.0f, 1.0f, t / span); };
            auto y = [&] (float db) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, -db / 60.0f); };
            // grid: -20 / -40 dB
            g.setColour (palette (white).withAlpha (0.07f));
            for (float db : { -20.0f, -40.0f })
                g.drawHorizontalLine ((int) y (db), plot.getX(), plot.getRight());
            // the early reflections
            const float th = depth * juce::MathConstants<float>::halfPi;
            const float earlyLevel = std::cos (th);
            g.setColour (palette (champagne).withAlpha (0.75f));
            for (int k = 0; k < 10; ++k)
            {
                const float t = (pre + earlyMs * ((float) k + 0.5f) / 10.0f) * 0.001f;
                const float db = 20.0f * std::log10 (juce::jmax (1.0e-3f, earlyLevel * (1.0f - 0.7f * (float) k / 10.0f)));
                g.drawLine (x (t), y (db), x (t), plot.getBottom(), 2.0f);
            }
            // the late tails (the late level from DEPTH)
            const float lateDb = 20.0f * std::log10 (juce::jmax (1.0e-3f, std::sin (th)));
            struct Band { float rt; juce::Colour c; const char* name; };
            const Band bands[] { { decay * bass, silverDeep, "LOW" }, { decay, gold, "MID" }, { decay * high, silver, "HIGH" } };
            for (const auto& band : bands)
            {
                // a straight fall (in dB) until -60 dB: each band its own slope
                juce::Path p;
                const float t0 = pre * 0.001f + earlyMs * 0.0005f;
                p.startNewSubPath (x (t0), y (lateDb));
                if (frozen)
                    p.lineTo (x (span), y (lateDb));
                else
                {
                    const float tEnd = juce::jmin (span, t0 + band.rt * (60.0f + lateDb) / 60.0f);
                    p.lineTo (x (tEnd), y (lateDb - 60.0f * (tEnd - t0) / juce::jmax (0.05f, band.rt)));
                }
                g.setColour (palette (band.c).withAlpha (0.9f));
                g.strokePath (p, juce::PathStrokeType (2.0f));
            }
            // a light running along the mids' tail
            if (! frozen)
            {
                const float t = phase * span;
                const float db = lateDb - 60.0f / juce::jmax (0.05f, decay) * t;
                if (db > -60.0f)
                {
                    g.setColour (palette (white).withAlpha (0.9f));
                    g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x (t), y (db) }));
                }
            }
            g.setFont (gk::GrooveFonts::font (9.0f).withExtraKerningFactor (0.1f));
            g.setColour (palette (champagne).withAlpha (0.7f));
            const auto legend = b.removeFromBottom (14.0f).reduced (10.0f, 0.0f);
            g.drawText (frozen ? juce::String ("FROZEN") : "DECAY " + juce::String (decay, decay < 10.0f ? 2 : 1) + " s", legend, juce::Justification::centredLeft);
            g.drawText ("LOW  MID  HIGH", legend, juce::Justification::centredRight);
        }

    private:
        float value (BallroomDsp::Knob k) { auto& p = proc.getKnob (k); return p.convertFrom0to1 (p.getValue()); }
        BallroomProcessor& proc;
        const gk::Palette& palette;
        float phase = 0.0f, shownKey = -1.0f;
        FrameCap cap;
    };

    struct KnobEntry { int tab; std::unique_ptr<gk::SmallKnob> knob; };
    const gk::Palette& palette;
    std::vector<std::unique_ptr<TabButton>> tabs;
    std::vector<KnobEntry> knobs;
    std::unique_ptr<gk::ChoiceSelector> mode, freeze;
    std::unique_ptr<Pill> sync, tail;
    BallroomProcessor* procRef = nullptr;
    int shownSync = -1;
    DecayView decayView;
    int tab = 0;
};

/** Star glints over SPACE's mirror ball (the knob draws the ball; these
    twinkle on top), more with SPACE and the reverb; still when frozen. */
class BallroomEditor::KnobGlints final : public juce::Component
{
public:
    KnobGlints (BallroomProcessor& p, const gk::Palette& pal) : proc (p), palette (pal) { setInterceptsMouseClicks (false, false); }
    void tick (double dt, bool bypassed)
    {
        if (! cap.due (dt))
            return;
        const float space = proc.getAmountParameter().getValue();
        const float lv = proc.getDsp().getTelemetry().wetLevel.load (std::memory_order_relaxed);
        const float level = juce::jlimit (0.0f, 1.0f, (gk::dspmath::gainToDb (lv) + 48.0f) / 40.0f);
        const auto b = getLocalBounds().toFloat();
        const auto ball = b.withSizeKeepingCentre (b.getWidth() * 0.58f, b.getHeight() * 0.58f);
        const bool frozen = proc.getDsp().getTelemetry().frozen.load();
        sparkles.advance (dt, bypassed ? 0.0f : 0.4f + 1.8f * space + 2.5f * level, ball, frozen);
        // repainted while glints move (or the last one just went out); frozen: they hold still
        const bool alive = sparkles.anyAlive();
        if ((alive && ! frozen) || alive != drawn || frozen != drawnFrozen)
            repaint();
        drawn = alive;
        drawnFrozen = frozen;
    }
    void paint (juce::Graphics& g) override { sparkles.paint (g, palette (white), palette (champagne), (float) getWidth() / 150.0f); }

private:
    BallroomProcessor& proc;
    const gk::Palette& palette;
    Sparkles sparkles;
    FrameCap cap;
    bool drawn = false, drawnFrozen = false;
};

BallroomEditor::BallroomEditor (BallroomProcessor& p)
    : OneKnobEditor (p, makePalette(), BL_PRODUCT_NAME,
                     [&p] (gk::AudioFeatures& f, const gk::Palette& palette) { return std::make_unique<MiraMascot> (p, f, palette); }),
      proc (p)
{
    auto& pal = getPalette();
    getMascot().setBounds (60, 52, 300, 182); // Mira is tall (her chain)
    getKnob().setBodyPainter (paintMirrorFace); // SPACE: a mirror ball (Mira's colours)
    glints = std::make_unique<KnobGlints> (p, pal);
    addToCanvas (*glints, juce::Rectangle<int> (262, 262).withCentre ({ 210, 345 })); // over SPACE (the default knob place)
    panel = std::make_unique<RoomPanel> (p, pal);
    addToCanvas (*panel, { 8, 50, 404, 364 }); // (ROOM and CUSTOM stay visible under it)
    panel->setVisible (false);
    room = std::make_unique<RoomButton> (pal);
    addToCanvas (*room, { 336, 414, 82, 40 }); // (the pill 70 x 28 at 342, 420: the rest a bigger hit area)
    room->onClick = [this] { panel->setVisible (room->getToggleState()); freezeButton->setVisible (! room->getToggleState()); }; // (ROOM open: its own FREEZE, LATE)
    customChip = std::make_unique<CustomChip> (pal);
    customChip->onRestore = [this] { proc.restoreRoom(); };
    addToCanvas (*customChip, { 2, 416, 90, 36 }); // (the chip 74 x 20 at 10, 424)
    freezeButton = std::make_unique<FreezeButton> (p.getChoice (BallroomDsp::freezeChoice), p.getDsp().getTelemetry(), pal);
    addToCanvas (*freezeButton, { 336, 378, 82, 36 }); // above ROOM (the pill 70 x 26)
    if (! hasTooltipWindow (*this))
        tooltips = std::make_unique<juce::TooltipWindow> (this, 700);
}

BallroomEditor::~BallroomEditor() = default;

void BallroomEditor::showRoom (int tab)
{
    room->setToggleState (tab >= 0, juce::dontSendNotification);
    panel->setVisible (tab >= 0);
    freezeButton->setVisible (tab < 0);
    if (tab >= 0)
        panel->setTab (tab);
}

void BallroomEditor::warmUp (double seconds)
{
    const float space = proc.getAmountParameter().getValue();
    for (double t = 0.0; t < seconds; t += 1.0 / 30.0)
    {
        getMascot().advance (1.0 / 30.0, space, 0.0f);
        glints->tick (1.0 / 30.0, false);
    }
}

void BallroomEditor::editorTick (double dt)
{
    customChip->set (proc.isCustom());
    freezeButton->tick (dt);
    glints->tick (dt, proc.getBypassParameterObject().get());
    if (panel->isVisible())
        panel->tick (dt);
}
} // namespace bl
