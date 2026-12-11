#include "BackwashEditor.h"
#include "SwellMascot.h"
#include "Studio/StudioPanel.h"
#include "FxStrip.h"
#include "Translations.h"

namespace bw
{
gk::Palette BackwashEditor::makePalette()
{
    gk::Palette p;
    const juce::Colour teal (0xff0f7c8c), aqua (0xff4fd1c5), coral (0xffff7a59), cream (0xfff3e9d2);
    p.background = juce::Colour (0xff36363c); // same charcoal as the rest of the suite
    p.backgroundEdge = juce::Colour (0xff1b1b1f);
    p.surface = juce::Colour (0xff45454d);
    p.outline = juce::Colour (0xff141414);
    p.text = cream;
    p.accent = aqua;
    p.beret = coral; // power button
    p.track = juce::Colours::white.withAlpha (0.12f);
    p.pointer = juce::Colour (0xff1a1a1d);
    p.plaque = juce::Colour (0xffefe6d0);
    p.arcStops = { cream, aqua, coral };
    // Knob disc in Swell's own colours (his blue body), a lighter wavy band of
    // the same blue in the middle for the water — not a three-colour flag
    const juce::Colour swellDeep (0xff1a4682), swellBody (0xff2060a0), swellLight (0xff3478c0);
    juce::ignoreUnused (swellBody);
    p.knobBands = { swellDeep, swellLight, swellDeep };
    p.knobBandWave = 5.0f; // wavy band edges, like waves
    p.pulse = aqua;        // the arc breathes with each swell
    p.arrowLeft = teal;
    p.arrowRight = coral;
    p.frameLeft = teal;
    p.frameRight = coral;
    p.lowLabel = teal;   // CALM
    p.highLabel = coral; // TSUNAMI
    return p;
}

/** LIVE | STUDIO: the two pages of Backwash 2 (the live effect, 420 wide as
    always; the studio, the whole 860). */
class BackwashEditor::PageSwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PageSwitch (const gk::Palette& p) : palette (p)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTitle ("Page");
        setTooltip (bw::lang ("EFFECT : l'effet sur la piste. STUDIO : un mot de ta piste transform\xc3\xa9 en WAV (riser, stutter, \xc3\xa9""cho, swell)."));
    }

    std::function<void (int)> onChange;
    int page = 0;

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float rad = b.getHeight() * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (b.translated (0.0f, 2.0f), rad);
        g.setColour (juce::Colour (0xff2a2a30));
        g.fillRoundedRectangle (b, rad);
        const juce::Colour aqua (0xff4fd1c5), coral (0xffff7a59);
        for (int k = 0; k < 2; ++k)
        {
            auto half = b.withWidth (b.getWidth() * 0.5f).translated ((float) k * b.getWidth() * 0.5f, 0.0f).reduced (2.0f);
            if (k == page)
            {
                g.setColour (k == 0 ? aqua : coral);
                g.fillRoundedRectangle (half, half.getHeight() * 0.5f);
            }
            else if (k == over)
            {
                g.setColour (juce::Colours::white.withAlpha (0.08f));
                g.fillRoundedRectangle (half, half.getHeight() * 0.5f);
            }
            g.setColour (k == page ? juce::Colour (0xff141414) : palette (palette.text).withAlpha (0.8f));
            g.setFont (gk::GrooveFonts::font (13.5f).withExtraKerningFactor (0.08f));
            g.drawText (k == 0 ? "EFFECT" : "STUDIO", half, juce::Justification::centred);
        }
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (b, rad, 1.5f);
    }

    void mouseMove (const juce::MouseEvent& e) override { setOver (e.x < getWidth() / 2 ? 0 : 1); }
    void mouseExit (const juce::MouseEvent&) override { setOver (-1); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()))
            return;
        const int k = e.x < getWidth() / 2 ? 0 : 1;
        if (k != page && onChange)
            onChange (k);
    }

private:
    void setOver (int k)
    {
        if (k != over)
        {
            over = k;
            repaint();
        }
    }
    const gk::Palette& palette;
    int over = -1;
};

BackwashEditor::BackwashEditor (BackwashProcessor& p)
    : OneKnobEditor (p, makePalette(), BW_PRODUCT_NAME,
                     [&p] (gk::AudioFeatures&, const gk::Palette& palette) { return std::make_unique<SwellMascot> (p, palette); }),
      proc (p)
{
    getMascot().setBounds (10, 58, 400, 172); // the wave needs the whole band
    if (auto* modes = getSwitchChips())
    {
        modes->setChipTooltip (BackwashDsp::liveSwitch,
                               bw::lang ("LIVE : z\xc3\xa9ro latence. Le swell vient de la mesure pr\xc3\xa9""c\xc3\xa9""dente (id\xc3\xa9""al sur une boucle)"));
        modes->setChipTooltip (BackwashDsp::lockSwitch,
                               bw::lang ("LOCK : fige la m\xc3\xa9moire du mode LIVE (le swell continue m\xc3\xaame si la piste change). M\xc3\xa9moire vide : la premi\xc3\xa8re mesure jou\xc3\xa9""e est enregistr\xc3\xa9""e d'abord"));
    }
    // (one WAV export only: the STUDIO's; the old WAV chip of the bar heard is gone, Alan 10/12/2026)

    // Backwash 2: two pages, LIVE (the effect, 420 wide as always) and STUDIO (860)
    studioPanel = std::make_unique<studio::StudioPanel> (p, getPalette());
    addToCanvas (*studioPanel, { 14, 58, studio::StudioPanel::width, studio::StudioPanel::height });
    // Backwash 2: the FX of the effect, under the preset bar (on the swells, live)
    liveFxStrip = std::make_unique<FxStrip> (p.liveFx.controls(), getPalette(), true);
    addToCanvas (*liveFxStrip, { 8, 526, 404, FxStrip::stripHeight });
    for (auto& [c, text] : liveFxStrip->helpTexts())
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (c))
            tc->setTooltip (text);
    pageSwitch = std::make_unique<PageSwitch> (getPalette());
    pageSwitch->onChange = [this] (int page) { showPage (page); };
    addToCanvas (*pageSwitch, { 14, 62, 150, 28 });
    showPage (proc.editorPage.load());
}

void BackwashEditor::showPage (int page)
{
    page = page == 1 ? 1 : 0;
    proc.editorPage.store (page);
    pageSwitch->page = page;
    pageSwitch->repaint();
    const bool studio = page == 1;
    proc.getBackwashDsp().setStudioMute (studio); // the STUDIO page: the live effect is off
    // (the window first: the host resizes it, the components keep their base coordinates)
    setBaseSize (studio ? 860 : 420, studio ? studioHeight : effectHeight);
    getPresetBar().setBounds (0, 470, 420, 50);
    for (auto* c : getOneKnobControls())
        c->setVisible (! studio);
    liveFxStrip->setVisible (! studio);
    studioPanel->setVisible (studio);
    pageSwitch->toFront (false);
}

BackwashEditor::~BackwashEditor()
{
    proc.getBackwashDsp().setStudioMute (false); // the window closed: the effect plays again
}

void BackwashEditor::setInhaleOverride (float inhale)
{
    inhaleOverride = inhale;
    static_cast<SwellMascot&> (getMascot()).setInhaleOverride (inhale);
}

void BackwashEditor::editorTick (double)
{
    // the EFFECT page's FX are saved with the session: the host is told
    if (const int v = proc.liveFx.getVersion(); v != liveFxVersion)
    {
        if (liveFxVersion >= 0)
            proc.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
        liveFxVersion = v;
        if (liveFxStrip != nullptr)
            liveFxStrip->repaint();
    }
    auto& swell = static_cast<SwellMascot&> (getMascot());
    // The arc breathes during each swell (amount > 0, host playing), and goes
    // dark at once on the hit: you see it before you hear it.
    const bool pulsing = getMascot().getState().playing && proc.getAmountParameter().getValue() > 0.0f;
    // STUDIO: while PLAY plays, Swell breathes in to the drop and lets go on it
    const float studioBreath = studioPanel != nullptr ? studioPanel->previewInhale() : -1.0f;
    swell.setInhaleOverride (inhaleOverride >= 0.0f ? inhaleOverride : studioBreath);
    getKnob().setPulse (inhaleOverride >= 0.0f ? inhaleOverride : (studioBreath >= 0.0f ? studioBreath : (pulsing ? swell.getInhale() : 0.0f)));

    const auto& tel = proc.getBackwashDsp().getTelemetry();
    if (auto* chips = getToggleChips())
        chips->setWarning (BackwashDsp::longToggle, tel.swellClamped.load(), bw::lang ("Tempo trop lent : souffle raccourci"));
    if (auto* modes = getSwitchChips())
    {
        const bool live = proc.getLiveParameter().get();
        modes->setWarning (BackwashDsp::liveSwitch, live && ! tel.liveMemoryReady.load(),
                           bw::lang ("M\xc3\xa9moire vide : lance la lecture, le swell arrive d\xc3\xa8s la 2e mesure"));
        modes->setChipDimmed (BackwashDsp::lockSwitch, ! live && ! proc.getLockParameter().get());
        modes->setWarning (BackwashDsp::lockSwitch, live && proc.getLockParameter().get() && ! tel.liveMemoryComplete.load(),
                           bw::lang ("LOCK : \xc3\xa9""coute la premi\xc3\xa8re mesure compl\xc3\xa8te, puis la fige"));
    }
}
} // namespace bw
