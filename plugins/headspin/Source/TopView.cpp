#include "TopView.h"
#include "KikoMascot.h"

namespace hs
{
namespace
{
    const juce::Colour pink (0xffff2d78), ink (0xff0e1226), white (0xffffffff);
    constexpr float pi = juce::MathConstants<float>::pi;
} // namespace

TopView::TopView (HeadSpinProcessor& p, const gk::Palette& pal) : proc (p), palette (pal), kiko (KikoMascot::loadTopView())
{
    setTitle ("Top view");
    setDescription (gk::tr ("Le chemin du son autour de la t\xc3\xaate, vu de dessus. Fais-le glisser pour l'\xc3\xa9tirer, fais glisser la poign\xc3\xa9" "e ronde sur l'anneau ext\xc3\xa9rieur "
                            "(ou n'importe o\xc3\xb9 hors du chemin, ou avec alt) pour le tourner, double-clic pour r\xc3\xa9initialiser.",
                            "The sound's path around the head, seen from above. Drag it to stretch it, drag the round handle on the outer ring "
                            "(or anywhere outside the path, or with alt) to turn it, double-click to reset."));
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    rebuildPath();
}

float TopView::param (HeadSpinDsp::Knob k)
{
    auto& p = proc.getKnob (k);
    return p.convertFrom0to1 (p.getValue());
}

void TopView::setParam (HeadSpinDsp::Knob k, float plain)
{
    auto& p = proc.getKnob (k);
    p.setValueNotifyingHost (p.convertTo0to1 (plain));
}

juce::Point<float> TopView::toScreen (double x, double y) const noexcept
{
    const auto b = getLocalBounds().toFloat();
    const float s = 0.5f * juce::jmin (b.getWidth(), b.getHeight()) / unitsToEdge;
    return { b.getCentreX() + (float) x * s, b.getCentreY() - (float) y * s };
}

juce::Point<double> TopView::toUnits (juce::Point<float> p) const noexcept
{
    const auto b = getLocalBounds().toFloat();
    const float s = 0.5f * juce::jmin (b.getWidth(), b.getHeight()) / unitsToEdge;
    return { (double) ((p.x - b.getCentreX()) / s), (double) ((b.getCentreY() - p.y) / s) };
}

void TopView::rebuildPath()
{
    const float shape = param (HeadSpinDsp::shapeKnob), w = param (HeadSpinDsp::widthKnob), d = param (HeadSpinDsp::depthKnob),
                rot = param (HeadSpinDsp::rotationKnob);
    if (proc.getCustomVersion() != seenCustomVersion)
    {
        seenCustomVersion = proc.getCustomVersion();
        bank.setCustom (proc.getCustomShape());
        builtShape = -1.0f;
    }
    if (std::abs (shape - builtShape) > 1.0e-4f)
    {
        bank.buildMorph (shape, table); // (message thread, ~1 ms, only when SHAPE moves)
        builtShape = shape;
        pathWidth = -1.0f;
    }
    if (juce::exactlyEqual (w, pathWidth) && juce::exactlyEqual (d, pathDepth) && juce::exactlyEqual (rot, pathRotation))
        return;
    pathWidth = w;
    pathDepth = d;
    pathRotation = rot;
    const double c = std::cos (rot * pi / 180.0), s = std::sin (rot * pi / 180.0);
    path.clear();
    for (int k = 0; k <= 256; ++k)
    {
        const auto p = table.at (k / 256.0);
        const double x = p.x * w, y = p.y * d;
        const juce::Point<float> q ((float) (x * c + y * s), (float) (-x * s + y * c));
        if (k == 0)
            path.startNewSubPath (q);
        else
            path.lineTo (q);
    }
    path.closeSubPath();
}

void TopView::setDrawMode (bool on)
{
    if (on == drawMode)
        return;
    drawMode = on;
    stroke.clear();
    setMouseCursor (on ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::DraggingHandCursor);
    repaint();
    if (onDrawModeChanged)
        onDrawModeChanged();
}

void TopView::tick (double dt)
{
    // ~30 frames a second (the editor ticks on every vblank)
    frameOwed += dt;
    if (frameOwed < 1.0 / 30.0 - 1.0e-4)
        return;
    dt = juce::jmin (frameOwed, 0.25);
    frameOwed = 0.0;
    const float oldW = pathWidth, oldD = pathDepth, oldR = pathRotation;
    const int oldVersion = seenCustomVersion;
    const float oldShape = builtShape;
    rebuildPath();
    bool changed = ! juce::exactlyEqual (oldW, pathWidth) || ! juce::exactlyEqual (oldD, pathDepth) || ! juce::exactlyEqual (oldR, pathRotation)
                   || oldVersion != seenCustomVersion || ! juce::exactlyEqual (oldShape, builtShape);
    time += dt;
    auto& t = proc.getDsp().getTelemetry();
    const juce::Point<float> now { t.x.load (std::memory_order_relaxed), t.y.load (std::memory_order_relaxed) };
    // the trail: a point every 1/60 s (its length in time as before), in between
    // the dots of the frames
    trailOwed += dt * 60.0;
    const int points = juce::jlimit (0, trailLength, (int) trailOwed);
    trailOwed -= points;
    for (int k = 1; k <= points; ++k)
    {
        const float f = (float) k / (float) points;
        const auto q = trailFrom + (now - trailFrom) * f;
        trailHead = (trailHead + 1) % trailLength;
        trail[(size_t) trailHead] = (now.getDistanceFrom (trailFrom) < 0.4f) ? q : now; // (no smear across a jump)
        trailFilled = trailFilled || trailHead == trailLength - 1;
    }
    trailFrom = now;
    changed = changed || now.getDistanceFrom (dot) > 1.0e-4f || points > 0;
    dot = now;

    // the head: turns towards the sound (up to 70°), spins above 4 turns / s,
    // the cap flies off above 10
    const float speed = std::abs (t.turnsPerSecond.load (std::memory_order_relaxed));
    const float az = t.azimuthDeg.load (std::memory_order_relaxed);
    const float k = 1.0f - std::exp (-(float) dt / 0.12f);
    headTurn += (juce::jlimit (-70.0f, 70.0f, std::abs (az) > 110.0f ? 0.0f : az) - headTurn) * k;
    spinAmount += ((speed > 4.0f ? 1.0f : 0.0f) - spinAmount) * (1.0f - std::exp (-(float) dt / 0.3f));
    spinAngle = std::fmod (spinAngle + (float) dt * 360.0f * juce::jmin (speed, 3.0f) * spinAmount, 360.0f);
    const bool bypassed = proc.getBypassParameterObject().get();
    changed = changed || std::abs (headTurn - shownTurn) > 0.05f || std::abs (spinAngle - shownSpin) > 0.05f || bypassed != shownBypass;
    if (changed)
    {
        shownTurn = headTurn;
        shownSpin = spinAngle;
        shownBypass = bypassed;
        repaint();
    }
}

void TopView::snapForSnapshot()
{
    rebuildPath();
    auto& t = proc.getDsp().getTelemetry();
    dot = { t.x.load(), t.y.load() };
    // a trail along the path behind the dot (the direction it comes from)
    const bool l2r = proc.getChoice (HeadSpinDsp::directionChoice).getIndex() == 0;
    const float a0 = std::atan2 (dot.x, dot.y), r = juce::jmax (0.3f, std::hypot (dot.x, dot.y));
    for (int i = 0; i < trailLength; ++i)
    {
        const float a = a0 - (l2r ? 1.0f : -1.0f) * 0.022f * (float) (trailLength - 1 - i);
        trail[(size_t) i] = { r * std::sin (a), r * std::cos (a) };
    }
    trailHead = trailLength - 1;
    trailFilled = true;
    trailFrom = dot;
    headTurn = juce::jlimit (-70.0f, 70.0f, std::abs (t.azimuthDeg.load()) > 110.0f ? 0.0f : t.azimuthDeg.load());
}

void TopView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto centre = b.getCentre();
    const float s = 0.5f * juce::jmin (b.getWidth(), b.getHeight()) / unitsToEdge;
    const float bypass = proc.getBypassParameterObject().get() ? 1.0f : 0.0f;
    const float dim = 1.0f - 0.6f * bypass;

    // The floor: rings at r = 0.5, 1 (the ears' circle), 1.5, and the axes
    g.setColour (palette (white).withAlpha (0.05f));
    g.fillEllipse (juce::Rectangle<float> (2.0f * 1.55f * s, 2.0f * 1.55f * s).withCentre (centre));
    for (float r : { 0.5f, 1.0f, 1.5f })
    {
        g.setColour (palette (white).withAlpha (r == 1.0f ? 0.16f : 0.08f));
        g.drawEllipse (juce::Rectangle<float> (2.0f * r * s, 2.0f * r * s).withCentre (centre), 1.0f);
    }
    g.setColour (palette (white).withAlpha (0.07f));
    g.drawLine (centre.x - 1.55f * s, centre.y, centre.x + 1.55f * s, centre.y, 1.0f);
    g.drawLine (centre.x, centre.y - 1.55f * s, centre.x, centre.y + 1.55f * s, 1.0f);
    g.setFont (gk::GrooveFonts::font (9.0f).withExtraKerningFactor (0.15f));
    g.setColour (palette (white).withAlpha (0.35f));
    g.drawText ("FRONT", juce::Rectangle<float> (60.0f, 12.0f).withCentre ({ centre.x, centre.y - 1.55f * s + 8.0f }), juce::Justification::centred);
    g.drawText ("L", juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ centre.x - 1.55f * s + 9.0f, centre.y }), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ centre.x + 1.55f * s - 9.0f, centre.y }), juce::Justification::centred);

    // The path: a neon line (glow, then the line)
    const auto toView = juce::AffineTransform::scale (s, -s).translated (centre);
    juce::Path p (path);
    p.applyTransform (toView);
    const float pathAlpha = drawMode ? 0.3f : 1.0f;
    g.setColour (palette (pink).withAlpha (0.18f * dim * pathAlpha));
    g.strokePath (p, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (palette (pink).withAlpha (0.85f * dim * pathAlpha));
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (drawMode)
    {
        // the stroke being drawn, and how to do it
        if (stroke.size() > 1)
        {
            juce::Path sp;
            sp.startNewSubPath (toScreen (stroke[0].x, stroke[0].y));
            for (size_t i = 1; i < stroke.size(); ++i)
                sp.lineTo (toScreen (stroke[i].x, stroke[i].y));
            g.setColour (palette (white).withAlpha (0.25f));
            g.strokePath (sp, juce::PathStrokeType (8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (palette (white));
            g.strokePath (sp, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setFont (gk::GrooveFonts::font (10.5f).withExtraKerningFactor (0.06f));
        g.setColour (palette (white).withAlpha (0.85f));
        g.drawText (gk::tr ("TRACE LE CHEMIN AUTOUR DE KIKO, D'UN SEUL TRAIT", "DRAW THE PATH ROUND KIKO, IN ONE STROKE"), b.withHeight (18.0f).translated (0.0f, b.getHeight() - 20.0f), juce::Justification::centred);
    }

    // The turn handle (ROTATION), on the outer ring
    if (! drawMode)
    {
        const auto h = handlePosition();
        const auto hc = toScreen (h.x, h.y);
        const float hr = 8.0f;
        const float a = (float) std::atan2 (h.x, h.y);
        g.setColour (palette (ink).withAlpha (0.85f));
        g.fillEllipse (juce::Rectangle<float> (2.0f * hr, 2.0f * hr).withCentre (hc));
        g.setColour (palette (hoverTurn || drag == Drag::rotate ? white : white.withAlpha (0.7f)).withAlpha (dim));
        g.drawEllipse (juce::Rectangle<float> (2.0f * hr, 2.0f * hr).withCentre (hc), 1.6f);
        // two little arrows along the ring, either side
        for (float side : { -1.0f, 1.0f })
        {
            juce::Path arc;
            const float r1 = handleRadius * s;
            const float a0 = a + side * 0.07f, a1 = a + side * 0.17f;
            arc.addCentredArc (centre.x, centre.y, r1, r1, 0.0f, a0, a1, true);
            g.strokePath (arc, juce::PathStrokeType (1.6f));
            const juce::Point<float> tip (centre.x + r1 * std::sin (a1), centre.y - r1 * std::cos (a1));
            juce::Path head;
            head.addTriangle (0.0f, -3.5f, 3.0f, 2.5f, -3.0f, 2.5f);
            g.fillPath (head, juce::AffineTransform::rotation (a1 + side * 0.5f * pi).translated (tip));
        }
        if (hoverTurn && drag == Drag::none)
        {
            g.setFont (gk::GrooveFonts::font (9.5f).withExtraKerningFactor (0.08f));
            g.setColour (palette (white).withAlpha (0.8f));
            g.drawText (gk::tr ("GLISSE POUR TOURNER LE CHEMIN", "DRAG TO TURN THE PATH"), b.withHeight (16.0f).translated (0.0f, b.getHeight() - 18.0f), juce::Justification::centred);
        }
    }

    // Kiko, from above
    paintKiko (g, centre, s);

    // The trail (oldest faint and thin), then the dot
    const int count = trailFilled ? trailLength : trailHead + 1;
    for (int i = 1; i < count; ++i)
    {
        const int a = (trailHead - i + 1 + trailLength) % trailLength, c = (trailHead - i + trailLength) % trailLength;
        const float f = 1.0f - (float) i / (float) count;
        g.setColour (palette (pink).withAlpha (0.75f * f * dim));
        const auto p1 = toScreen (trail[(size_t) a].x, trail[(size_t) a].y), p2 = toScreen (trail[(size_t) c].x, trail[(size_t) c].y);
        if (p1.getDistanceFrom (p2) < 0.4f * s) // (no line across a jump)
            g.drawLine ({ p1, p2 }, 1.0f + 6.0f * f);
    }
    const auto d = toScreen (dot.x, dot.y);
    juce::ColourGradient glow (palette (pink).withAlpha (0.55f * dim), d, palette (pink).withAlpha (0.0f), d.translated (22.0f, 0.0f), true);
    g.setGradientFill (glow);
    g.fillEllipse (juce::Rectangle<float> (44.0f, 44.0f).withCentre (d));
    g.setColour (palette (white).withAlpha (dim));
    g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (d));
    g.setColour (palette (pink));
    g.drawEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (d), 2.0f);
}

void TopView::paintKiko (juce::Graphics& g, juce::Point<float> c, float unit)
{
    // turned towards the sound (headTurn) and spinning (spinAngle); the
    // drawing has his face down: +180° puts it to the front (up)
    const float angle = (180.0f + headTurn + spinAngle) * pi / 180.0f;
    // speed lines while spinning, round him
    if (spinAmount > 0.05f)
    {
        g.setColour (palette (white).withAlpha (0.5f * spinAmount));
        for (int k = 0; k < 3; ++k)
        {
            juce::Path arc;
            const float a0 = (float) k * 2.0f * pi / 3.0f - spinAngle * pi / 180.0f;
            arc.addCentredArc (c.x, c.y, 0.62f * unit, 0.62f * unit, 0.0f, a0, a0 + 1.0f, true);
            g.strokePath (arc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    if (! kiko.isValid())
        return;
    // 1.1 of the ears' radius tall; the turn pivots on his head (42 % down the drawing)
    const float h = 1.1f * unit, w = h * (float) kiko.getWidth() / (float) kiko.getHeight();
    const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    const int px = juce::roundToInt (h * scale);
    if (! kikoScaled.isValid() || kikoScaled.getHeight() != px)
        kikoScaled = kiko.rescaled (juce::roundToInt (w * scale), px, juce::Graphics::highResamplingQuality);
    const juce::Point<float> pivot (0.5f * w, 0.42f * h);
    g.setOpacity (1.0f);
    g.drawImageTransformed (kikoScaled, juce::AffineTransform::scale (w / (float) kikoScaled.getWidth(), h / (float) kikoScaled.getHeight())
                                            .translated (-pivot.x, -pivot.y)
                                            .rotated (angle)
                                            .translated (c));
}

juce::Point<double> TopView::handlePosition()
{
    const double a = param (HeadSpinDsp::rotationKnob) * pi / 180.0; // (clockwise from the front, as the path turns)
    return { handleRadius * std::sin (a), handleRadius * std::cos (a) };
}

bool TopView::onHandle (juce::Point<double> u)
{
    const auto h = handlePosition();
    return std::hypot (u.x - h.x, u.y - h.y) < 0.16;
}

bool TopView::turnsAt (juce::Point<double> u, const juce::ModifierKeys& mods)
{
    return mods.isAltDown() || mods.isPopupMenu() || onHandle (u) || std::hypot (u.x, u.y) > 1.5;
}

void TopView::mouseMove (const juce::MouseEvent& e)
{
    if (drawMode)
        return;
    const auto u = toUnits (e.position);
    const bool turn = turnsAt (u, e.mods);
    setMouseCursor (turn ? juce::MouseCursor::UpDownLeftRightResizeCursor : juce::MouseCursor::DraggingHandCursor);
    if (turn != hoverTurn)
    {
        hoverTurn = turn;
        repaint();
    }
}

void TopView::mouseExit (const juce::MouseEvent&)
{
    if (hoverTurn)
    {
        hoverTurn = false;
        repaint();
    }
}

void TopView::mouseDown (const juce::MouseEvent& e)
{
    const auto u = toUnits (e.position);
    if (drawMode)
    {
        drag = Drag::draw;
        stroke.clear();
        stroke.push_back ({ u.x, u.y });
        repaint();
        return;
    }
    startWidth = param (HeadSpinDsp::widthKnob);
    startDepth = param (HeadSpinDsp::depthKnob);
    startRotation = param (HeadSpinDsp::rotationKnob);
    startAngle = std::atan2 (u.x, u.y);
    const bool rotate = turnsAt (u, e.mods);
    drag = rotate ? Drag::rotate : Drag::stretch;
    if (drag == Drag::rotate)
        proc.getKnob (HeadSpinDsp::rotationKnob).beginChangeGesture();
    else
    {
        // the grabbed point in the shape's frame (rotation undone, stretch kept)
        const double a = startRotation * pi / 180.0, c = std::cos (a), s = std::sin (a);
        grabLocal = { u.x * c - u.y * s, u.x * s + u.y * c };
        proc.getKnob (HeadSpinDsp::widthKnob).beginChangeGesture();
        proc.getKnob (HeadSpinDsp::depthKnob).beginChangeGesture();
    }
    repaint();
}

void TopView::mouseDrag (const juce::MouseEvent& e)
{
    const auto u = toUnits (e.position);
    if (drag == Drag::draw)
    {
        const auto& last = stroke.back();
        if (std::hypot (u.x - last.x, u.y - last.y) > 0.015)
        {
            stroke.push_back ({ u.x, u.y });
            repaint();
        }
        return;
    }
    if (drag == Drag::rotate)
    {
        double deg = startRotation + (std::atan2 (u.x, u.y) - startAngle) * 180.0 / pi;
        deg -= 360.0 * std::floor ((deg + 180.0) / 360.0);
        setParam (HeadSpinDsp::rotationKnob, (float) deg);
        repaint(); // (the handle follows)
    }
    else if (drag == Drag::stretch)
    {
        // the grabbed point follows the mouse: each axis scales by the ratio
        // (an axis barely grabbed is left alone)
        const double a = startRotation * pi / 180.0, c = std::cos (a), s = std::sin (a);
        const juce::Point<double> now { u.x * c - u.y * s, u.x * s + u.y * c };
        if (std::abs (grabLocal.x) > 0.15)
            setParam (HeadSpinDsp::widthKnob, juce::jlimit (0.2f, 1.0f, (float) (startWidth * std::abs (now.x) / std::abs (grabLocal.x))));
        if (std::abs (grabLocal.y) > 0.15)
            setParam (HeadSpinDsp::depthKnob, juce::jlimit (0.2f, 1.0f, (float) (startDepth * std::abs (now.y) / std::abs (grabLocal.y))));
    }
}

void TopView::mouseUp (const juce::MouseEvent&)
{
    if (drag == Drag::draw)
    {
        drag = Drag::none;
        double length = 0.0;
        for (size_t i = 1; i < stroke.size(); ++i)
            length += std::hypot (stroke[i].x - stroke[i - 1].x, stroke[i].y - stroke[i - 1].y);
        if (stroke.size() < 12 || length < 1.0)
        {
            stroke.clear(); // too short: draw again
            repaint();
            return;
        }
        // the drawing becomes the custom shape, and SHAPE goes to it
        proc.setCustomShape (stroke);
        auto& shape = proc.getKnob (HeadSpinDsp::shapeKnob);
        shape.beginChangeGesture();
        shape.setValueNotifyingHost (shape.convertTo0to1 ((float) headspin::shapes::custom));
        shape.endChangeGesture();
        setDrawMode (false);
        return;
    }
    if (drag == Drag::rotate)
        proc.getKnob (HeadSpinDsp::rotationKnob).endChangeGesture();
    else if (drag == Drag::stretch)
    {
        proc.getKnob (HeadSpinDsp::widthKnob).endChangeGesture();
        proc.getKnob (HeadSpinDsp::depthKnob).endChangeGesture();
    }
    drag = Drag::none;
    repaint();
}

void TopView::mouseDoubleClick (const juce::MouseEvent&)
{
    if (drawMode)
        return;
    for (auto k : { HeadSpinDsp::widthKnob, HeadSpinDsp::depthKnob, HeadSpinDsp::rotationKnob })
    {
        auto& p = proc.getKnob (k);
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.getDefaultValue());
        p.endChangeGesture();
    }
}
} // namespace hs
