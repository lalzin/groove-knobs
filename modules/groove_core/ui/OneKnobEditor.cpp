namespace gk
{
//==============================================================================
/** Base-size canvas (420 × 520) scaled by the editor with an AffineTransform,
    so vectors and images are rendered at the physical resolution. */
class OneKnobEditor::Canvas final : public juce::Component
{
public:
    Canvas (const Palette& p, const juce::String& titleText, const juce::String& suite, const juce::String& company, int width)
        : palette (p), title (titleText), suiteName (suite)
    {
        // "made by" credit, top left (balances the On/Off button)
        madeByPath = GrooveFonts::textPath ("made by", 10.5f, 40.0f, 22.0f, 0.08f);
        companyPath = GrooveFonts::textPath (company.toUpperCase(), 15.0f, 40.0f, 38.0f, 0.12f);
        setOpaque (true);
        centreTitle (width);
    }

    /** The title and the suite's name, centred on a canvas `width` wide. */
    void centreTitle (int width)
    {
        titlePath = GrooveFonts::textPath (title.toUpperCase(), 40.0f, (float) width * 0.5f, 56.0f, 0.02f);
        suitePath = GrooveFonts::textPath (suiteName.toUpperCase(), 13.0f, (float) width * 0.5f, 19.0f, 0.3f);
        repaint();
    }

    /** Draw the (static) background from an image rendered once at the
        physical resolution, instead of the vignette and lettering on every
        repaint of a child (the mascot, the knob) — the UI's main cost. */
    bool cacheBackground = false;

    void paint (juce::Graphics& g) override
    {
        if (! cacheBackground)
        {
            paintBackground (g);
            return;
        }
        const float s = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int w = juce::roundToInt ((float) getWidth() * s), h = juce::roundToInt ((float) getHeight() * s);
        if (! cached.isValid() || cached.getWidth() != w || cached.getHeight() != h || ! juce::exactlyEqual (cachedSaturation, palette.saturation))
        {
            cached = juce::Image (juce::Image::RGB, juce::jmax (1, w), juce::jmax (1, h), false);
            juce::Graphics cg (cached);
            cg.addTransform (juce::AffineTransform::scale ((float) w / (float) getWidth(), (float) h / (float) getHeight()));
            paintBackground (cg);
            cachedSaturation = palette.saturation;
        }
        g.drawImage (cached, getLocalBounds().toFloat());
    }

    void paintBackground (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();

        // Background: soft vignette
        juce::ColourGradient bg (palette (palette.background), b.getCentreX(), b.getHeight() * 0.42f, palette (palette.backgroundEdge), 0.0f,
                                 b.getHeight(), true);
        g.setGradientFill (bg);
        g.fillAll();

        // Suite name, small, above the title
        g.setColour (palette (palette.text).withAlpha (0.55f));
        g.fillPath (suitePath);

        // Credit
        g.setColour (palette (palette.text).withAlpha (0.5f));
        g.fillPath (madeByPath);
        g.setColour (palette (palette.outline));
        g.strokePath (companyPath, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (palette (palette.beret));
        g.fillPath (companyPath);

        // Title: cartoon lettering (shadow, thick outline, cream fill)
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillPath (titlePath, juce::AffineTransform::translation (2.5f, 4.0f));
        g.setColour (palette (palette.outline));
        g.strokePath (titlePath, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (palette (palette.text));
        g.fillPath (titlePath);
    }

private:
    const Palette& palette;
    juce::String title, suiteName;
    juce::Path titlePath, suitePath, madeByPath, companyPath;
    juce::Image cached;
    float cachedSaturation = -1.0f;
};

//==============================================================================
/** Invisible link over the "made by" credit: hand cursor, a small underline
    on hover, opens the company's page. */
class OneKnobEditor::CreditLink final : public juce::Component, public juce::SettableTooltipClient
{
public:
    CreditLink (const Palette& p, const juce::String& link) : palette (p), url (link)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip (url.toString (false).fromFirstOccurrenceOf ("://", false, false));
        setTitle ("LALZIN website");
        setWantsKeyboardFocus (true);
    }

    void paint (juce::Graphics& g) override
    {
        if (! over && ! hasKeyboardFocus (false))
            return;
        // underline under the company name
        g.setColour (palette (palette.beret).withAlpha (0.9f));
        g.fillRoundedRectangle (juce::Rectangle<float> ((float) getWidth() - 14.0f, 2.0f).withCentre ({ (float) getWidth() * 0.5f, (float) getHeight() - 3.0f }), 1.0f);
    }

    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    std::function<void()> onMenu; // right-click: the update-check menu

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onMenu)
            onMenu();
        else if (contains (e.getPosition()))
            url.launchInDefaultBrowser();
    }
    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k != juce::KeyPress::returnKey && k != juce::KeyPress::spaceKey)
            return false;
        url.launchInDefaultBrowser();
        return true;
    }
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

private:
    const Palette& palette;
    juce::URL url;
    bool over = false;
};

//==============================================================================
/** "NEW 0.2.0": a newer version exists; a click opens its download page. */
class OneKnobEditor::UpdateBadge final : public juce::Button
{
public:
    explicit UpdateBadge (const Palette& p) : juce::Button ("Update"), palette (p)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (true);
    }

    void show (const UpdateCheck::Result& r)
    {
        url = r.url;
        setButtonText ("NEW " + r.latest);
        setTitle ("Update available: " + r.latest);
        setTooltip (gk::tr ("Nouvelle version ", "New version ") + r.latest
                    + (connect::isInstalled() ? gk::tr (" : clique pour la mettre \xc3\xa0 jour dans Groove Knobs Connect", ": click to update it in Groove Knobs Connect")
                                              : gk::tr (" : clique pour obtenir Groove Knobs Connect, qui l'installe", ": click to get Groove Knobs Connect, which installs it")));
        setVisible (true);
        repaint();
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f).translated (0.0f, down ? 1.0f : 0.0f);
        g.setColour (palette (palette.beret).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.5f);
        g.setColour (palette (palette.text));
        g.setFont (GrooveFonts::font (9.5f).withExtraKerningFactor (0.06f));
        g.drawText (getButtonText(), b, juce::Justification::centred);
    }

private:
    const Palette& palette;
    juce::String url;
};

//==============================================================================
/** "?": opens the guide. */
class OneKnobEditor::GuideButton final : public juce::Button
{
public:
    explicit GuideButton (const Palette& p) : juce::Button ("Guide"), palette (p)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setWantsKeyboardFocus (true);
        setTitle ("Guide");
        setTooltip (gk::tr ("Guide : ce que fait chaque r\xc3\xa9glage", "Guide: what every control does"));
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f).translated (0.0f, down ? 1.0f : 0.0f);
        g.setColour (palette (palette.surface).withMultipliedBrightness (over ? 1.35f : 1.15f));
        g.fillEllipse (b);
        g.setColour (palette (palette.outline));
        g.drawEllipse (b, 1.5f);
        g.setColour (palette (palette.text));
        g.setFont (GrooveFonts::font (16.0f));
        g.drawText ("?", b.translated (0.0f, 0.5f), juce::Justification::centred);
    }

private:
    const Palette& palette;
};

//==============================================================================
class OneKnobEditor::PowerButton final : public juce::Button
{
public:
    explicit PowerButton (const Palette& p) : juce::Button ("Bypass"), palette (p)
    {
        setClickingTogglesState (true);
        setTitle ("Bypass");
        setTooltip ("Bypass");
        setWantsKeyboardFocus (true);
    }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f);
        const bool bypassed = getToggleState();
        g.setColour (palette (bypassed ? palette.surface : palette.beret).withMultipliedBrightness (over ? 1.15f : 1.0f));
        g.fillEllipse (b);
        g.setColour (palette (palette.outline));
        g.drawEllipse (b, 2.5f);

        const auto c = b.getCentre();
        const float r = b.getWidth() * 0.26f;
        juce::Path icon;
        icon.addCentredArc (c.x, c.y, r, r, 0.0f, 0.65f, juce::MathConstants<float>::twoPi - 0.65f, true);
        icon.startNewSubPath (c.x, c.y - r * 1.25f);
        icon.lineTo (c.x, c.y - r * 0.15f);
        g.setColour (palette (palette.text).withAlpha (bypassed ? 0.5f : 1.0f));
        g.strokePath (icon, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    const Palette& palette;
};

//==============================================================================
OneKnobEditor::OneKnobEditor (OneKnobProcessor& p, Palette pal, juce::String t, const MascotFactory& makeMascot)
    : AudioProcessorEditor (p),
      proc (p),
      canvasWidth (juce::jmax (100, p.getConfig().editorWidth)),
      canvasHeight (juce::jmax (100, p.getConfig().editorHeight)),
      palette (std::move (pal)),
      lookAndFeel (palette),
      title (std::move (t)),
      mascot (makeMascot (p.getFeatures(), palette)),
      vblank (this, [this] (double ts) { tick (ts); })
{
    setLookAndFeel (&lookAndFeel);

    canvas = std::make_unique<Canvas> (palette, title, proc.getConfig().suiteName, proc.getConfig().companyName, canvasWidth);
    addAndMakeVisible (*canvas);

    const auto& cfg = proc.getConfig();
    const bool customLabels = cfg.knobLowLabel.isNotEmpty() || cfg.knobHighLabel.isNotEmpty();
    knob = std::make_unique<BigKnob> (proc.getAmountParameter(), palette, cfg.bipolar,
                                      customLabels ? cfg.knobLowLabel : (cfg.bipolar ? cfg.lowSideLabel : juce::String()),
                                      customLabels ? cfg.knobHighLabel : (cfg.bipolar ? cfg.highSideLabel : juce::String()));
    if (proc.hasPresetParameter())
        presetBar = std::make_unique<PresetBar> (proc.getPresetParameter(), palette);
    presetTags = std::make_unique<PresetTags> (palette);
    power = std::make_unique<PowerButton> (palette);
    powerAttachment = std::make_unique<juce::ButtonParameterAttachment> (proc.getBypassParameterObject(), *power);

    canvas->addAndMakeVisible (*mascot);
    canvas->addAndMakeVisible (*knob);
    if (presetBar != nullptr)
        canvas->addAndMakeVisible (*presetBar);
    if (cfg.toggles.empty())
        canvas->addAndMakeVisible (*presetTags);
    else
    {
        // Plugins with toggles show them as clickable chips in the same place
        // (with small knobs, the chips stack under the first one: the ring's
        // opening is too narrow for more than two)
        toggleChips = std::make_unique<ToggleChips> (proc, palette, false, cfg.editorBuildsControls && ! cfg.knobs.empty());
        canvas->addAndMakeVisible (*toggleChips);
    }
    if (! cfg.switches.empty() && cfg.editorBuildsControls)
    {
        switchChips = std::make_unique<ToggleChips> (proc, palette, true);
        canvas->addAndMakeVisible (*switchChips);
    }
    if (cfg.editorBuildsControls && std::any_of (cfg.choices.begin(), cfg.choices.end(), [] (const ChoiceSpec& c) { return ! c.ownControl; }))
    {
        choiceChips = std::make_unique<ChoiceChips> (proc, palette);
        canvas->addAndMakeVisible (*choiceChips);
    }
    for (size_t k = 0; k < (cfg.editorBuildsControls ? cfg.knobs.size() : 0); ++k)
    {
        if (cfg.knobs[k].late)
            continue; // added later: the plugin's editor shows it (e.g. in a "⋯" panel)
        const float along = cfg.knobs.size() > 1 ? juce::jmin (1.0f, (float) k) : 0.5f; // left: start of the arc, right: its end
        smallKnobs.push_back (std::make_unique<SmallKnob> (proc.getKnobParameter ((int) k), palette, cfg.knobs[k].caption, palette.arcColour (along)));
        canvas->addAndMakeVisible (*smallKnobs.back());
    }
    canvas->addAndMakeVisible (*power);
    if (cfg.companyUrl.isNotEmpty())
    {
        creditLink = std::make_unique<CreditLink> (palette, cfg.companyUrl);
        canvas->addAndMakeVisible (*creditLink);
        creditLink->setBounds (2, 10, 76, 40); // over "made by LALZIN"
    }
    if (cfg.version.isNotEmpty() && cfg.updateSlug.isNotEmpty())
    {
        updateBadge = std::make_unique<UpdateBadge> (palette);
        canvas->addChildComponent (*updateBadge);
        updateBadge->setBounds (80, 9, 66, 17); // right of "made by", above the title
        // the update is installed by Groove Knobs Connect (or its download page)
        updateBadge->onClick = [slug = cfg.updateSlug] { connect::open (slug); };
        juce::Component::SafePointer<UpdateBadge> safe (updateBadge.get());
        updateCheck = std::make_unique<UpdateCheck> (cfg.updateSlug, cfg.version, cfg.updateUrl, [safe] (const UpdateCheck::Result& r)
                                                     {
                                                         if (safe != nullptr)
                                                             safe->show (r);
                                                     });
    }
    if (creditLink != nullptr)
        creditLink->onMenu = [this] { showCreditMenu(); };

    // Layout on the base canvas (see spec §8.1)
    canvas->setBounds (0, 0, canvasWidth, canvasHeight);
    mascot->setBounds (60, 60, 300, 170);
    // 262 = 230 (ring diameter) + room for the glow and the excitement dashes
    knob->setBounds (juce::Rectangle<int> (262, 262).withCentre ({ 210, 345 }));
    if (presetBar != nullptr)
        presetBar->setBounds (0, 470, canvasWidth, 50);
    presetTags->setBounds (juce::Rectangle<int> (200, 22).withCentre ({ 210, 448 })); // in the ring's opening
    if (toggleChips != nullptr)
        toggleChips->setBounds (juce::Rectangle<int> (200, 26).withCentre ({ 210, 448 }));
    if (switchChips != nullptr)
        switchChips->setBounds (8, 300, 68, 60); // left of the knob
    if (choiceChips != nullptr)
        choiceChips->setBounds (336, 290, 78, 90); // right of the knob
    if (! smallKnobs.empty())
    {
        // Small knobs: the first left of the big knob, the second right of
        // it (with the choices, if any, underneath)
        smallKnobs[0]->setBounds (10, 296, 64, 68);
        if (smallKnobs.size() > 1)
            smallKnobs[1]->setBounds (346, 296, 64, 68);
        if (smallKnobs.size() > 2)
            smallKnobs[2]->setBounds (346, 226, 64, 68); // a third one above the second (e.g. the volume)
        if (choiceChips != nullptr)
            choiceChips->setBounds (338, 368, 78, 40);
        if (toggleChips != nullptr)
            toggleChips->setBounds (8, 372, 70, 80);
    }
    power->setBounds (canvasWidth - 44, 12, 32, 32);
    if (cfg.guideFr.isNotEmpty() || cfg.guideEn.isNotEmpty())
    {
        guideButton = std::make_unique<GuideButton> (palette);
        guideButton->onClick = [this] { showGuide (true); };
        canvas->addAndMakeVisible (*guideButton);
        guideButton->setBounds (canvasWidth - 78, 14, 28, 28); // left of the power button
    }

    uiAmount.prepare (0.12);
    uiBypass.prepare (0.35);
    updateFromParameters (0.0, true);

    // Read the saved size first: setting the limits triggers resized().
    const float scale = juce::jlimit (minScale, maxScale, proc.editorScale.load());
    setResizable (true, true);
    setResizeLimits (juce::roundToInt ((float) canvasWidth * minScale), juce::roundToInt ((float) canvasHeight * minScale),
                     juce::roundToInt ((float) canvasWidth * maxScale), juce::roundToInt ((float) canvasHeight * maxScale));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) canvasWidth / (double) canvasHeight);

    setSize (juce::roundToInt ((float) canvasWidth * scale), juce::roundToInt ((float) canvasHeight * scale));
}

OneKnobEditor::~OneKnobEditor()
{
    setLookAndFeel (nullptr);
}

void OneKnobEditor::setBaseSize (int newWidth, int newHeight)
{
    newWidth = juce::jmax (100, newWidth);
    newHeight = juce::jmax (100, newHeight);
    if (newWidth == canvasWidth && newHeight == canvasHeight)
        return;
    const float scale = juce::jlimit (minScale, maxScale, (float) getWidth() / (float) canvasWidth);
    canvasWidth = newWidth;
    canvasHeight = newHeight;
    canvas->setBounds (0, 0, canvasWidth, canvasHeight);
    canvas->centreTitle (canvasWidth);
    power->setBounds (canvasWidth - 44, 12, 32, 32);
    if (guideButton != nullptr)
        guideButton->setBounds (canvasWidth - 78, 14, 28, 28); // left of the power button
    if (guide != nullptr)
        guide->setBounds (0, 0, canvasWidth, canvasHeight);
    // the size: the same scale, the new width (the host resizes its window)
    setResizeLimits (juce::roundToInt ((float) canvasWidth * minScale), juce::roundToInt ((float) canvasHeight * minScale),
                     juce::roundToInt ((float) canvasWidth * maxScale), juce::roundToInt ((float) canvasHeight * maxScale));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) canvasWidth / (double) canvasHeight);
    setSize (juce::roundToInt ((float) canvasWidth * scale), juce::roundToInt ((float) canvasHeight * scale));
    resized();
}

std::vector<juce::Component*> OneKnobEditor::getOneKnobControls()
{
    std::vector<juce::Component*> list { mascot.get(), knob.get(), presetBar.get(), presetTags.get(), toggleChips.get(), switchChips.get(), choiceChips.get() };
    for (auto& k : smallKnobs)
        list.push_back (k.get());
    list.erase (std::remove (list.begin(), list.end(), nullptr), list.end());
    return list;
}

void OneKnobEditor::resized()
{
    const float scale = juce::jlimit (minScale, maxScale, (float) getWidth() / (float) canvasWidth);
    canvas->setTransform (juce::AffineTransform::scale (scale));
    proc.editorScale.store (scale);
}

void OneKnobEditor::updateFromParameters (double dt, bool snap)
{
    const float amount = proc.getAmountParameter().getValue();
    const float bypass = proc.getBypassParameterObject().get() ? 1.0f : 0.0f;
    if (snap)
    {
        uiAmount.snap (amount);
        uiBypass.snap (bypass);
    }
    else
    {
        // by time: the same speed at any refresh rate
        uiAmount.setTarget (amount);
        uiBypass.setTarget (bypass);
        uiAmount.advance (dt);
        uiBypass.advance (dt);
    }

    // Whole UI desaturates to 40 % when bypassed
    palette.saturation = 1.0f - 0.6f * uiBypass.getCurrent();
    if (std::abs (palette.saturation - lastSaturation) > 0.002f)
    {
        lastSaturation = palette.saturation;
        canvas->repaint();
    }

    // The mascot follows the signed knob position (side + distance from rest)
    const float macro = proc.macroFor (uiAmount.getCurrent());
    if (snap)
        mascot->snap (macro, uiBypass.getCurrent());
    else
        mascot->advance (dt, macro, uiBypass.getCurrent());

    if (snap || knobLimiter.due (dt))
        knob->setBeatPhase (mascot->getState().playing ? mascot->getState().beatPhase : 0.0f);

    // Tags: the active side's signature (bipolar), nothing at the centre
    const int preset = proc.hasPresetParameter() ? proc.getPresetParameter().getIndex() : 0;
    const float target = proc.macroFor (proc.getAmountParameter().getValue());
    const int side = proc.getConfig().bipolar ? (target < 0.0f ? -1 : (target > 0.0f ? 1 : 0)) : 1;
    if (preset != shownPreset || side != shownSide)
    {
        shownPreset = preset;
        shownSide = side;
        const auto& json = proc.getPresets()[preset].json;
        if (! proc.getConfig().bipolar)
            presetTags->setTags (json.getProperty ("tags", {}));
        else if (side == 0)
            presetTags->setTags ({});
        else
            presetTags->setTags (json.getProperty (side < 0 ? "low" : "high", {}).getProperty ("tags", {}));
    }

    editorTick (dt);
}

void OneKnobEditor::tick (double timestampSeconds)
{
    useSoftwareRendererOnWindows();
    const double dt = lastTimestamp < 0.0 ? 1.0 / 60.0 : juce::jmax (0.0, timestampSeconds - lastTimestamp);
    lastTimestamp = timestampSeconds;
    updateFromParameters (dt, false);
}

void OneKnobEditor::useSoftwareRendererOnWindows()
{
   #if JUCE_WINDOWS
    // JUCE's software renderer (GDI) rather than Direct2D, its default: users
    // saw the window flicker with Direct2D (Daft Chunk's waveform). Checked
    // every frame (cheap): the host may recreate the window, and a new
    // window starts on the default engine.
    if (auto* peer = getPeer())
    {
        if (peer != rendererPeer)
        {
            rendererPeer = peer;
            softwareRenderer = peer->getAvailableRenderingEngines().indexOf ("Software Renderer");
        }
        if (softwareRenderer >= 0 && peer->getCurrentRenderingEngine() != softwareRenderer)
            peer->setCurrentRenderingEngine (softwareRenderer);
    }
   #endif
}

void OneKnobEditor::showCreditMenu()
{
    // Right-click on "made by LALZIN": the suite's settings (shared by every
    // Groove Knobs plug-in)
    const auto& cfg = proc.getConfig();
    juce::PopupMenu m;
    m.addSectionHeader (cfg.productName + (cfg.version.isNotEmpty() ? " " + cfg.version : juce::String()));
    if (updateCheck != nullptr)
    {
        m.addItem (gk::tr ("Chercher les mises \xc3\xa0 jour (une fois par semaine)", "Check for updates (once a week)"), true, UpdateCheck::isEnabled(), [] { UpdateCheck::setEnabled (! UpdateCheck::isEnabled()); });
        m.addItem (gk::tr ("Chercher maintenant", "Check now"), UpdateCheck::isEnabled(), false, [this] { if (updateCheck != nullptr) updateCheck->checkNow(); });
    }
    m.addItem (gk::tr ("R\xc3\xa9" "duire les animations", "Reduce animations"), true, SuiteSettings::reduceAnimations(),
               [] { SuiteSettings::setReduceAnimations (! SuiteSettings::reduceAnimations()); });
    m.addSeparator();
    m.addItem (gk::tr ("Groove Knobs Connect (mises \xc3\xa0 jour, autres plug-ins)", "Groove Knobs Connect (updates, other plug-ins)"), [this] { connect::open (proc.getConfig().updateSlug); });
    m.addItem ("lalzin.com", [this] { juce::URL (proc.getConfig().companyUrl).launchInDefaultBrowser(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (creditLink.get()));
}

void OneKnobEditor::snapForSnapshot()
{
    updateFromParameters (0.0, true);
    lastSaturation = palette.saturation;
    canvas->repaint();
}
} // namespace gk

namespace gk
{
void OneKnobEditor::addToCanvas (juce::Component& c, juce::Rectangle<int> bounds)
{
    canvas->addAndMakeVisible (c);
    c.setBounds (bounds);
}
} // namespace gk

namespace gk
{
void OneKnobEditor::setBackgroundCached (bool cached)
{
    canvas->cacheBackground = cached;
    canvas->repaint();
}
} // namespace gk

namespace gk
{
void OneKnobEditor::placeMascotAndKnob (juce::Rectangle<int> mascotBounds, juce::Rectangle<int> knobBounds)
{
    mascot->setBounds (mascotBounds);
    knob->setBounds (knobBounds);
    presetTags->setVisible (false);
}
} // namespace gk

namespace gk
{
void OneKnobEditor::showGuide (bool show)
{
    const auto& cfg = proc.getConfig();
    if (guide == nullptr)
    {
        if (! show)
            return;
        const bool french = GuideOverlay::useFrench();
        const auto& text = (french && cfg.guideFr.isNotEmpty()) || cfg.guideEn.isEmpty() ? cfg.guideFr : cfg.guideEn;
        guide = std::make_unique<GuideOverlay> (palette, cfg.productName, text, cfg.updateSlug);
        canvas->addChildComponent (*guide);
        guide->setBounds (0, 0, canvasWidth, canvasHeight);
    }
    guide->setVisible (show);
    if (show)
    {
        guide->toFront (true);
        guide->grabKeyboardFocus();
    }
}
} // namespace gk
