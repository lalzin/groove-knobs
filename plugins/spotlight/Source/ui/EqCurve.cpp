#include "EqCurve.h"
#include "../MacroMapper.h"
#include <complex>

namespace sp
{
namespace
{
    constexpr float minHz = 20.0f, maxHz = 20000.0f, rangeDb = 12.0f;
    const juce::Colour gold (0xffffc93c), pink (0xffff4fa3), violet (0xff8a4dff), cream (0xfffff1c9), night (0xff120c2a);
    using cplx = std::complex<double>;

    double mag (cplx num, cplx den) { return std::abs (num / den); }

    // the analog prototypes of the SVF filters (Q 0.707 shelves, Q 0.7 bell)
    double lowShelf (double w, double db)
    {
        const double a = std::pow (10.0, db / 40.0), sa = std::sqrt (a) / 0.7071;
        const cplx s (0.0, w);
        return mag (a * (s * s + sa * s + a), a * s * s + sa * s + 1.0);
    }
    double highShelf (double w, double db)
    {
        const double a = std::pow (10.0, db / 40.0), sa = std::sqrt (a) / 0.7071;
        const cplx s (0.0, w);
        return mag (a * (a * s * s + sa * s + 1.0), s * s + sa * s + a);
    }
    double bell (double w, double db, double q)
    {
        const double a = std::pow (10.0, db / 40.0);
        const cplx s (0.0, w);
        return mag (s * s + s * (a / q) + 1.0, s * s + s / (a * q) + 1.0);
    }
    double highPass (double w)
    {
        const cplx s (0.0, w);
        return mag (s * s, s * s + s / 0.7071 + 1.0);
    }
} // namespace

EqCurve::EqCurve (SpotlightProcessor& p, const gk::Palette& pal) : proc (p), palette (pal)
{
    setTitle ("EQ curve");
    setTooltip (gk::tr ("Glisse les points : gauche / droite = fr\xc3\xa9quence, haut / bas = gain. Double-clic : valeur d'origine.",
                        "Drag the points: left / right = frequency, up / down = gain. Double-click: back to the default."));
    startTimerHz (30);
}

EqCurve::~EqCurve() { stopTimer(); }

float EqCurve::responseDb (const ToneEQ::Targets& eq, float hpfHz, float hz, double sampleRate) noexcept
{
    // the digital filters (bilinear, cut-off pre-warped like SvfCoeffs): the
    // analog prototype at w = tan (pi f / fs) / tan (pi fc / fs)
    const double nyq = 0.4999 * sampleRate;
    auto w = [&] (double f, double fc) { return std::tan (juce::MathConstants<double>::pi * juce::jmin (f, nyq) / sampleRate)
                                                / std::tan (juce::MathConstants<double>::pi * juce::jmin (fc, nyq) / sampleRate); };
    const double airHz = juce::jmin ((double) eq.airHz, 0.4 * sampleRate); // as ToneEQ
    double g = lowShelf (w (hz, eq.bodyHz), eq.bodyDb) * bell (w (hz, eq.presenceHz), eq.presenceDb, 0.7) * highShelf (w (hz, airHz), eq.airDb);
    if (hpfHz > 20.5f)
        g *= highPass (w (hz, hpfHz));
    return (float) (20.0 * std::log10 (juce::jmax (1.0e-6, g)));
}

EqCurve::State EqCurve::current() const
{
    auto& p = const_cast<SpotlightProcessor&> (proc);
    std::array<float, params::numKnobs> knobs {};
    for (int k = 0; k < params::numKnobs; ++k)
    {
        auto& kp = p.getKnobParameter (k);
        knobs[(size_t) k] = kp.convertFrom0to1 (kp.getValue());
    }
    auto& amount = p.getAmountParameter();
    const float a = amount.convertFrom0to1 (amount.getValue());
    const int preset = p.hasPresetParameter() ? p.getPresetParameter().getIndex() : 0;
    const float autoCut = p.getTelemetry().autoHpfHz.load (std::memory_order_relaxed); // AUTO: the voice's low cut
    const auto t = mapping::compute (a, p.getSpotlightEngine().getPresetSettings (preset), VoiceProfile {}, knobs.data(), autoCut);
    return { t.eq, t.input.hpfHz };
}

double EqCurve::rate() const
{
    const double r = proc.getSampleRate();
    return r > 0.0 ? r : 48000.0;
}

juce::Rectangle<float> EqCurve::plot() const { return getLocalBounds().toFloat().reduced (8.0f, 6.0f); }

float EqCurve::xOf (float hz) const
{
    const auto r = plot();
    return r.getX() + r.getWidth() * std::log (hz / minHz) / std::log (maxHz / minHz);
}

float EqCurve::hzOf (float x) const
{
    const auto r = plot();
    return minHz * std::pow (maxHz / minHz, juce::jlimit (0.0f, 1.0f, (x - r.getX()) / r.getWidth()));
}

float EqCurve::yOf (float db) const
{
    const auto r = plot();
    return r.getCentreY() - juce::jlimit (-rangeDb, rangeDb, db) / rangeDb * r.getHeight() * 0.5f;
}

juce::Point<float> EqCurve::nodePos (Node n, const State& s) const
{
    // the shelves' points sit a little inside their shelf, where the gain shows
    const float hz = n == lowCut ? s.hpfHz : n == body ? s.eq.bodyHz * 0.7f : n == presence ? s.eq.presenceHz : juce::jmin (maxHz, s.eq.airHz * 1.4f);
    return { xOf (hz), yOf (responseDb (s.eq, s.hpfHz, hz, rate())) };
}

EqCurve::Node EqCurve::hit (juce::Point<float> p) const
{
    const auto s = current();
    Node best = none;
    float bestD = 14.0f;
    for (int n = 0; n < numNodes; ++n)
        if (const float d = nodePos ((Node) n, s).getDistanceFrom (p); d < bestD)
        {
            bestD = d;
            best = (Node) n;
        }
    return best;
}

juce::RangedAudioParameter& EqCurve::freqParam (Node n)
{
    return proc.getKnobParameter (n == lowCut ? params::lowCut : n == body ? params::bodyHz : n == presence ? params::presenceHz : params::airHz);
}

juce::RangedAudioParameter* EqCurve::gainParam (Node n)
{
    if (n == body) return &proc.getKnobParameter (params::bodyDb);
    if (n == presence) return &proc.getKnobParameter (params::presenceDb);
    if (n == air) return &proc.getKnobParameter (params::airDb);
    return nullptr;
}

void EqCurve::mouseMove (const juce::MouseEvent& e)
{
    const auto h = hit (e.position);
    if (h != hover)
    {
        hover = h;
        setMouseCursor (h == none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
}

void EqCurve::mouseExit (const juce::MouseEvent&)
{
    hover = none;
    repaint();
}

void EqCurve::mouseDown (const juce::MouseEvent& e)
{
    dragging = hit (e.position);
    if (dragging == none)
        return;
    freqParam (dragging).beginChangeGesture();
    if (auto* g = gainParam (dragging))
    {
        g->beginChangeGesture();
        dragStartDb = g->convertFrom0to1 (g->getValue());
    }
    dragStartY = e.position.y;
}

void EqCurve::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == none)
        return;
    auto& f = freqParam (dragging);
    // the point is drawn a little off the corner frequency on the shelves
    const float offset = dragging == body ? 0.7f : dragging == air ? 1.4f : 1.0f;
    float hz = hzOf (e.position.x) / offset;
    if (dragging == lowCut && hz < 20.0f)
        hz = 0.0f; // AUTO
    f.setValueNotifyingHost (f.convertTo0to1 (juce::jlimit (f.getNormalisableRange().start, f.getNormalisableRange().end, hz)));
    if (auto* g = gainParam (dragging))
    {
        const float db = dragStartDb - (e.position.y - dragStartY) / (plot().getHeight() * 0.5f) * rangeDb;
        g->setValueNotifyingHost (g->convertTo0to1 (juce::jlimit (-params::eqTrimDb, params::eqTrimDb, db)));
    }
    repaint();
}

void EqCurve::mouseUp (const juce::MouseEvent&)
{
    if (dragging == none)
        return;
    freqParam (dragging).endChangeGesture();
    if (auto* g = gainParam (dragging))
        g->endChangeGesture();
    dragging = none;
}

void EqCurve::mouseDoubleClick (const juce::MouseEvent& e)
{
    const auto n = hit (e.position);
    if (n == none)
        return;
    auto reset = [] (juce::RangedAudioParameter& p)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.getDefaultValue());
        p.endChangeGesture();
    };
    reset (freqParam (n));
    if (auto* g = gainParam (n))
        reset (*g);
    repaint();
}

void EqCurve::timerCallback()
{
    auto& tel = proc.getTelemetry();
    const float hz = tel.deessHz.load (std::memory_order_relaxed), db = tel.deessDb.load (std::memory_order_relaxed);
    sHz += 0.3f * (hz - sHz);
    sDb = db > sDb ? db : sDb * 0.85f;
    for (size_t b = 0; b < rHz.size(); ++b)
    {
        rHz[b] += 0.3f * (tel.resoHz[b].load (std::memory_order_relaxed) - rHz[b]);
        rDb[b] += 0.3f * (tel.resoDb[b].load (std::memory_order_relaxed) - rDb[b]);
    }
    repaint();
}

void EqCurve::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto r = plot();
    g.setColour (palette (night).withAlpha (0.8f));
    g.fillRoundedRectangle (b, 8.0f);

    // grid: decades and 0 / +-6 dB
    g.setFont (gk::GrooveFonts::font (7.5f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xOf (hz);
        g.setColour (palette (cream).withAlpha (0.07f));
        g.fillRect (x, r.getY(), 1.0f, r.getHeight());
        g.setColour (palette (cream).withAlpha (0.35f));
        g.drawText (hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz), juce::Rectangle<float> (x - 12.0f, r.getBottom() - 10.0f, 24.0f, 10.0f),
                    juce::Justification::centred);
    }
    for (float db : { -6.0f, 0.0f, 6.0f })
    {
        g.setColour (palette (cream).withAlpha (db == 0.0f ? 0.18f : 0.07f));
        g.fillRect (r.getX(), yOf (db), r.getWidth(), 1.0f);
    }

    const auto s = current();

    // the de-esser: a pink notch where it cuts, deeper as it cuts more
    if (sDb > 0.3f)
    {
        const float x = xOf (sHz), depth = juce::jmin (1.0f, sDb / 10.0f);
        juce::ColourGradient grad (palette (pink).withAlpha (0.55f * depth), x, yOf (0.0f), palette (pink).withAlpha (0.0f), x - 16.0f, yOf (0.0f), true);
        g.setGradientFill (grad);
        g.fillRect (juce::Rectangle<float> (x - 16.0f, r.getY(), 32.0f, r.getHeight()));
        g.setColour (palette (pink));
        g.setFont (gk::GrooveFonts::font (8.0f));
        g.drawText ("S", juce::Rectangle<float> (x - 8.0f, r.getY(), 16.0f, 10.0f), juce::Justification::centred);
    }

    // the resonance suppressor: a small violet tick per band, down to its cut
    for (size_t band = 0; band < rHz.size(); ++band)
        if (rDb[band] < -0.3f && rHz[band] > minHz && rHz[band] < maxHz)
        {
            const float rx = xOf (rHz[band]), y0 = yOf (0.0f), y1 = yOf (rDb[band]);
            g.setColour (palette (violet).withAlpha (0.8f));
            g.fillRect (rx - 0.75f, y0, 1.5f, y1 - y0);
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ rx, y1 }));
        }

    // the curve, filled to 0 dB
    juce::Path curve, fill;
    const int steps = juce::jmax (32, (int) r.getWidth());
    for (int i = 0; i <= steps; ++i)
    {
        const float x = r.getX() + r.getWidth() * (float) i / (float) steps;
        const float y = yOf (responseDb (s.eq, s.hpfHz, juce::jmin (hzOf (x), (float) (0.499 * rate())), rate()));
        if (i == 0)
        {
            curve.startNewSubPath (x, y);
            fill.startNewSubPath (x, yOf (0.0f));
        }
        else
            curve.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (r.getRight(), yOf (0.0f));
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (palette (violet).withAlpha (0.35f), r.getX(), r.getY(), palette (gold).withAlpha (0.35f), r.getRight(), r.getY(), false));
    g.fillPath (fill);
    g.setGradientFill (juce::ColourGradient (palette (violet), r.getX(), r.getY(), palette (gold), r.getRight(), r.getY(), false));
    g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // the points
    static const char* const names[] { "LOW CUT", "BODY", "PRESENCE", "AIR" };
    const juce::Colour colours[] { cream, violet, pink, gold };
    for (int n = 0; n < numNodes; ++n)
    {
        const auto pos = nodePos ((Node) n, s);
        const bool lit = n == hover || n == dragging;
        const float rad = lit ? 6.5f : 5.0f;
        g.setColour (palette (colours[n]));
        g.fillEllipse (juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (pos));
        g.setColour (palette (night));
        g.drawEllipse (juce::Rectangle<float> (rad * 2.0f, rad * 2.0f).withCentre (pos), 1.5f);
        if (lit)
        {
            // name and value
            auto& f = freqParam ((Node) n);
            juce::String text = juce::String (names[n]) + "  " + f.getCurrentValueAsText();
            if (auto* gp = gainParam ((Node) n))
                text << "  " << gp->getCurrentValueAsText();
            g.setFont (gk::GrooveFonts::font (8.5f));
            const float w = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), text) + 10.0f;
            auto label = juce::Rectangle<float> (w, 14.0f).withCentre (pos.translated (0.0f, pos.y > r.getCentreY() ? -16.0f : 16.0f));
            label = label.constrainedWithin (r);
            g.setColour (palette (night).withAlpha (0.9f));
            g.fillRoundedRectangle (label, 4.0f);
            g.setColour (palette (colours[n]));
            g.drawText (text, label, juce::Justification::centred);
        }
    }
}
} // namespace sp
