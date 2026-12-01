#include "BounceChip.h"

namespace bw
{
namespace
{
    constexpr int timerHz = 5, failureSeconds = 3;
} // namespace

BounceChip::BounceChip (BackwashProcessor& p, const gk::Palette& pal) : live (p), palette (pal)
{
    setTitle ("WAV");
    lastFile = live.lastBounce.file; // (the editor reopened: the click still shows it)
    updateTooltip();
    startTimerHz (timerHz);
}

void BounceChip::timerCallback()
{
    if (failureTicks > 0 && --failureTicks == 0)
    {
        updateTooltip();
        repaint();
    }
    if (forced)
        return;
    const bool now = live.getBackwashDsp().getTelemetry().liveMemoryComplete.load();
    const bool up = live.getAmountParameter().getValue() > 0.0f;
    if (now != ready || up != knobUp)
    {
        ready = now;
        knobUp = up;
        updateTooltip();
        repaint();
    }
}

void BounceChip::showFailure()
{
    failureTicks = failureSeconds * timerHz;
    updateTooltip();
    repaint();
}

void BounceChip::updateTooltip()
{
    const bool canDrag = ready && knobUp && failureTicks == 0;
    setMouseCursor (canDrag ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    const juce::String more ("Right-click: 1, 2 or 4 bars, swells + dry, listen again, open the folder. "
                             "The circular arrow listens again (records a new bar, even with LOCK on).");
    if (failureTicks > 0)
        setTooltip ("The WAV could not be rendered or written (disk full? no access to Music/Backwash?). Try again.");
    else if (! knobUp)
        setTooltip ("WAV: the knob is at 0, there is no swell to export. Turn it up first.");
    else if (ready)
        setTooltip ("Drag me into your set: the swells of the bar heard, as a WAV, with the current settings. "
                    "Put it on a new track from a bar line and loop it: you can remove Backwash, no latency at all. "
                    "Click: show the last file. " + more);
    else
        setTooltip ("WAV: start playback. As soon as Backwash has heard a whole bar (your clap, your snare...), "
                    "drag its swells from here into your set. " + more);
}

juce::Rectangle<float> BounceChip::relistenArea() const
{
    return getLocalBounds().toFloat().removeFromTop (captionHeight).removeFromRight (14.0f);
}

void BounceChip::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const auto aqua = palette.accent, coral = palette.highLabel;

    g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.12f));
    g.setColour (palette (aqua).withAlpha (0.85f));
    g.drawText ("WAV", b.removeFromTop (captionHeight), juce::Justification::centred);

    // listen again: a small circular arrow at the caption's right
    {
        const auto a = relistenArea().withSizeKeepingCentre (8.0f, 8.0f).translated (-2.0f, 0.5f);
        juce::Path arc;
        arc.addCentredArc (a.getCentreX(), a.getCentreY(), a.getWidth() * 0.5f, a.getHeight() * 0.5f, 0.0f, 0.6f, 5.4f, true);
        g.setColour (palette (aqua).withAlpha (onRelisten ? 1.0f : 0.6f));
        g.strokePath (arc, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const auto tip = arc.getCurrentPosition();
        juce::Path head;
        head.addTriangle (tip.translated (-2.6f, -1.2f), tip.translated (1.2f, -2.6f), tip.translated (0.6f, 1.4f));
        g.fillPath (head);
    }

    const auto r = b.withSizeKeepingCentre (b.getWidth(), chipHeight).reduced (1.5f).translated (0.0f, dragging ? 1.0f : 0.0f);
    const float rad = r.getHeight() * 0.5f;
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (1.5f, 2.5f), rad);

    g.setFont (gk::GrooveFonts::font (11.5f).withExtraKerningFactor (0.05f));
    if (failureTicks > 0)
    {
        // the render or the write failed: said for a few seconds
        g.setColour (palette (juce::Colour (0xffc8443c)));
        g.fillRoundedRectangle (r, rad);
        g.setColour (palette (palette.outline));
        g.drawRoundedRectangle (r.reduced (0.75f), rad, 1.5f);
        g.setColour (palette (palette.text));
        g.setFont (gk::GrooveFonts::font (10.0f).withExtraKerningFactor (0.05f));
        g.drawText ("FAILED", r, juce::Justification::centred);
    }
    else if (ready)
    {
        const float alpha = knobUp ? 1.0f : 0.35f; // knob at 0: nothing to export
        g.setColour (palette (coral).brighter (over && knobUp ? 0.15f : 0.0f).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (r, rad);
        g.setColour (palette (palette.outline).withMultipliedAlpha (knobUp ? 1.0f : 0.6f));
        g.drawRoundedRectangle (r.reduced (0.75f), rad, 1.5f);
        if (busy)
        {
            // rendering (a slow one: 192 kHz, slow tempos)
            g.drawText (juce::String::fromUTF8 ("\xe2\x80\xa2 \xe2\x80\xa2 \xe2\x80\xa2"), r, juce::Justification::centred);
            return;
        }
        g.drawText ("DRAG", r.withTrimmedRight (12.0f), juce::Justification::centred);
        // a small arrow, out of the plugin
        juce::Path arrow;
        const float cx = r.getRight() - 12.0f, cy = r.getCentreY();
        arrow.startNewSubPath (cx - 2.5f, cy + 2.5f);
        arrow.lineTo (cx + 2.5f, cy - 2.5f);
        arrow.startNewSubPath (cx - 1.0f, cy - 2.5f);
        arrow.lineTo (cx + 2.5f, cy - 2.5f);
        arrow.lineTo (cx + 2.5f, cy + 1.0f);
        g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        // waiting for a bar: dashed, dim
        g.setColour (palette (palette.outline).withAlpha (0.9f));
        g.fillRoundedRectangle (r, rad);
        juce::Path outline, dashed;
        outline.addRoundedRectangle (r.reduced (0.75f), rad);
        const float dashes[] = { 4.0f, 3.0f };
        juce::PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);
        g.setColour (palette (aqua).withAlpha (0.55f));
        g.fillPath (dashed);
        g.setColour (palette (palette.text).withAlpha (0.45f));
        g.drawText (juce::String::fromUTF8 ("\xe2\x80\xa2 \xe2\x80\xa2 \xe2\x80\xa2"), r, juce::Justification::centred);
    }
}

juce::File BounceChip::exportNow()
{
    // A slow render (192 kHz, slow tempos: up to about a second) shows "• • •"
    // first: the drag waits for the file
    busy = true;
    repaint();
    if (auto* peer = getPeer())
        peer->performAnyPendingRepaintsNow();
    bounce::Options options;
    options.bars = live.wavBars.load();
    options.withDry = live.wavWithDry.load();
    const auto file = bounce::writeLoop (live, folder, options);
    busy = false;
    if (file.existsAsFile())
        lastFile = file;
    else
        showFailure();
    repaint();
    return file;
}

void BounceChip::relisten()
{
    live.getBackwashDsp().requestRelisten();
    if (! forced)
        ready = false; // (the telemetry follows within a block)
    updateTooltip();
    repaint();
}

void BounceChip::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    onRelisten = relistenArea().contains (e.position);
    if (e.mods.isPopupMenu())
    {
        onRelisten = false;
        showMenu();
    }
    repaint();
}

void BounceChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || onRelisten || e.mods.isPopupMenu() || ! ready || ! knobUp || e.getDistanceFromDragStart() < dragThreshold)
        return;
    dragging = true;
    // Rendered now, with the settings of this moment (a fraction of a second)
    const auto file = exportNow();
    if (! file.existsAsFile())
    {
        dragging = false;
        repaint();
        return;
    }
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this,
                                                                 [safe = juce::Component::SafePointer<BounceChip> (this)]
                                                                 {
                                                                     if (safe != nullptr)
                                                                     {
                                                                         safe->dragging = false;
                                                                         safe->repaint();
                                                                     }
                                                                 });
}

void BounceChip::mouseUp (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    if (onRelisten)
    {
        if (relistenArea().contains (e.position))
            relisten();
    }
    else if (! dragging && contains (e.getPosition()) && lastFile.existsAsFile())
        lastFile.revealToUser();
    onRelisten = false;
    dragging = false;
    repaint();
}

void BounceChip::showMenu()
{
    juce::PopupMenu m;
    const int bars = live.wavBars.load();
    const bool dry = live.wavWithDry.load();
    m.addSectionHeader ("WAV export");
    m.addItem (1, "1 bar", true, bars == 1);
    m.addItem (2, "2 bars", true, bars == 2);
    m.addItem (4, "4 bars", true, bars == 4);
    m.addSeparator();
    m.addItem (10, "Swells only", true, ! dry);
    m.addItem (11, "Swells + dry (the bar heard, mono)", true, dry);
    m.addSeparator();
    m.addItem (20, "Listen again (record a new bar)");
    m.addItem (21, "Show last file", lastFile.existsAsFile());
    m.addItem (22, "Open folder");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                     [safe = juce::Component::SafePointer<BounceChip> (this)] (int result)
                     {
                         if (safe == nullptr || result == 0)
                             return;
                         auto& chip = *safe;
                         if (result == 1 || result == 2 || result == 4)
                             chip.live.wavBars.store (result);
                         else if (result == 10 || result == 11)
                             chip.live.wavWithDry.store (result == 11);
                         else if (result == 20)
                             chip.relisten();
                         else if (result == 21)
                             chip.lastFile.revealToUser();
                         else if (result == 22)
                         {
                             // (created here if no export was made yet: there is something to open)
                             if (chip.folder.createDirectory().wasOk())
                                 chip.folder.startAsProcess();
                         }
                     });
}
} // namespace bw
