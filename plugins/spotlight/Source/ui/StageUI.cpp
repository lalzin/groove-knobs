#include "StageUI.h"

namespace sp
{
namespace
{
    const juce::Colour gold (0xffffc93c), copper (0xffc8742a), pink (0xffff4fa3), violet (0xff8a4dff), cream (0xfffff1c9),
        night (0xff120c2a);

    /** Exponential approach: rises at once, falls with time constant `fallSeconds`. */
    float follow (float current, float target, double dt, float fallSeconds) noexcept
    {
        if (target >= current)
            return target;
        return target + (current - target) * (float) std::exp (-dt / (double) fallSeconds);
    }

    juce::String signedDb (float db, bool withPlus)
    {
        return (withPlus && db > 0.0f ? "+" : "") + juce::String (db, 1);
    }
} // namespace

//==============================================================================
LevelMeter::LevelMeter (SpotlightProcessor& p, const gk::Palette& pal, bool isOutput) : proc (p), palette (pal), output (isOutput)
{
    setInterceptsMouseClicks (true, false);
    setTitle (isOutput ? "Output meter" : "Input meter");
    setTooltip (isOutput ? gk::tr ("OUT : cr\xc3\xaate de sortie (dBFS, avec OUTPUT). Trait clair : plafond du limiteur, -1 dBFS",
                                   "OUT: output peak (dBFS, with OUTPUT). Light mark: the limiter's ceiling, -1 dBFS")
                         : gk::tr ("IN : cr\xc3\xaate d'entr\xc3\xa9" "e (dBFS)", "IN: input peak (dBFS)"));
}

float LevelMeter::readDb()
{
    auto& tel = proc.getTelemetry();
    float db = (output ? tel.outputHoldDb : tel.inputHoldDb).exchange (-100.0f, std::memory_order_relaxed);
    if (output && db > -100.0f)
    {
        auto& out = proc.getKnobParameter (params::output);
        db += out.convertFrom0to1 (out.getValue());
    }
    return db;
}

void LevelMeter::advance (double dt, float bypass)
{
    const float in = bypass > 0.5f ? -100.0f : readDb();
    dim = bypass;
    // the bar: at once up, 24 dB/s down
    levelDb = in >= levelDb ? in : juce::jmax (in, levelDb - fallDbPerSecond * (float) dt);
    // the peak: held 1.5 s, then 12 dB/s down
    if (in >= peakDb)
    {
        peakDb = in;
        peakAge = 0.0f;
    }
    else
    {
        peakAge += (float) dt;
        if (peakAge > holdSeconds)
            peakDb = juce::jmax (levelDb, peakDb - peakFallDbPerSecond * (float) dt);
    }
}

void LevelMeter::snap (float bypass)
{
    levelDb = peakDb = bypass > 0.5f ? -100.0f : readDb();
    peakAge = 0.0f;
    dim = bypass;
}

void LevelMeter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const auto bar = juce::Rectangle<float> (b.getCentreX() - 3.5f, b.getY() + 12.0f, 7.0f, b.getHeight() - 26.0f);
    auto yOf = [&] (float db) { return bar.getBottom() - bar.getHeight() * juce::jlimit (0.0f, 1.0f, (db - floorDb) / -floorDb); };

    g.setColour (palette (night).withAlpha (0.75f));
    g.fillRoundedRectangle (bar.expanded (1.5f), 3.5f);
    g.setColour (palette (violet).withAlpha (0.45f));
    g.drawRoundedRectangle (bar.expanded (1.5f), 3.5f, 1.0f);

    // scale: -6, -12, -24, -36 dB
    for (float db : { -6.0f, -12.0f, -24.0f, -36.0f })
    {
        g.setColour (palette (cream).withAlpha (0.22f));
        g.fillRect (bar.getRight() + 2.0f, yOf (db), 3.0f, 1.0f);
        g.fillRect (bar.getX() - 5.0f, yOf (db), 3.0f, 1.0f);
    }

    const float alpha = 1.0f - 0.7f * dim;
    if (levelDb > floorDb)
    {
        juce::ColourGradient grad (palette (violet).withAlpha (alpha), 0.0f, bar.getBottom(), palette (gold).withAlpha (alpha), 0.0f, bar.getY(), false);
        grad.addColour (0.62, palette (pink).withAlpha (alpha));
        g.setGradientFill (grad);
        const float top = yOf (levelDb);
        g.fillRoundedRectangle (bar.withTop (top), 2.5f);
    }

    // the limiter's ceiling (-1 dBFS)
    g.setColour (palette (cream).withAlpha (0.85f));
    g.fillRect (bar.getX() - 3.0f, yOf (ceilingDb) - 0.5f, bar.getWidth() + 6.0f, 1.2f);

    // peak hold
    if (peakDb > floorDb)
    {
        g.setColour (palette (peakDb > ceilingDb ? pink : cream).withAlpha (alpha));
        g.fillRect (bar.getX(), yOf (peakDb) - 1.0f, bar.getWidth(), 2.0f);
    }

    g.setFont (gk::GrooveFonts::font (7.0f));
    g.setColour (palette (peakDb > ceilingDb ? pink : cream).withAlpha (0.75f * alpha));
    g.drawText (peakDb > -60.0f ? juce::String (peakDb, peakDb > -10.0f ? 1 : 0) : juce::String ("-"), b.withHeight (10.0f).expanded (6.0f, 0.0f),
                juce::Justification::centred, false);
    g.setFont (gk::GrooveFonts::font (8.5f).withExtraKerningFactor (0.1f));
    g.setColour (palette (gold).withAlpha (0.9f));
    g.drawText (output ? "OUT" : "IN", b.withTop (b.getBottom() - 11.0f).expanded (6.0f, 0.0f), juce::Justification::centred, false);
}

//==============================================================================
StageLights::StageLights (SpotlightProcessor& p, const gk::Palette& pal, bool onLeft, std::vector<Source> sources)
    : proc (p), palette (pal), left (onLeft)
{
    for (auto s : sources)
        lamps.push_back ({ s });
    setInterceptsMouseClicks (false, false);
}

float StageLights::read (Source s) const noexcept
{
    auto& tel = proc.getTelemetry();
    switch (s)
    {
        case Source::leveler: return tel.levelerDb.load (std::memory_order_relaxed);
        case Source::deesser: return tel.deessDb.load (std::memory_order_relaxed);
        case Source::comp: return tel.compDb.load (std::memory_order_relaxed);
        case Source::autoGain: return tel.autoGainDb.load (std::memory_order_relaxed);
        case Source::limiter: return tel.limiterDb.load (std::memory_order_relaxed);
    }
    return 0.0f;
}

float StageLights::glowFor (Source s, float db) noexcept
{
    // the reduction at which a lamp is fully lit: the stage's usual range
    const float full = s == Source::deesser ? 8.0f : s == Source::comp ? 10.0f : 6.0f;
    return std::sqrt (juce::jlimit (0.0f, 1.0f, std::abs (db) / full));
}

void StageLights::advance (double dt, float bypass)
{
    dark = bypass;
    for (auto& l : lamps)
    {
        const float db = bypass > 0.5f ? 0.0f : read (l.source);
        l.glow = follow (l.glow, glowFor (l.source, db), dt, 0.3f);
        l.db = std::abs (db) >= std::abs (l.db) ? db : l.db * (float) std::exp (-dt / 0.3);
    }
}

void StageLights::snap (float bypass)
{
    dark = bypass;
    for (auto& l : lamps)
    {
        l.db = bypass > 0.5f ? 0.0f : read (l.source);
        l.glow = glowFor (l.source, l.db);
    }
}

void StageLights::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float trussX = left ? 6.0f : b.getRight() - 6.0f;

    // the truss: two rails and their bracing
    g.setColour (palette (copper).withAlpha (0.55f));
    g.fillRect (trussX - 3.0f, 2.0f, 1.2f, b.getHeight() - 4.0f);
    g.fillRect (trussX + 1.8f, 2.0f, 1.2f, b.getHeight() - 4.0f);
    juce::Path brace;
    for (float y = 4.0f; y < b.getHeight() - 8.0f; y += 8.0f)
    {
        brace.startNewSubPath (trussX - 2.4f, y);
        brace.lineTo (trussX + 2.4f, y + 4.0f);
        brace.lineTo (trussX - 2.4f, y + 8.0f);
    }
    g.setColour (palette (copper).withAlpha (0.3f));
    g.strokePath (brace, juce::PathStrokeType (0.8f));

    // where the lamps aim: Lumi, centre of the stage (canvas 210, 150)
    const auto target = juce::Point<float> (210.0f, 150.0f) - getPosition().toFloat();
    static const juce::Colour colours[] { violet, pink, gold, cream, pink };
    static const char* const names[] { "LEVEL", "DE-ESS", "COMP", "AUTO", "LIMIT" };
    const float lit = 1.0f - dark;

    const int n = (int) lamps.size();
    for (int i = 0; i < n; ++i)
    {
        const auto& l = lamps[(size_t) i];
        const int si = (int) l.source;
        const auto colour = palette (colours[si]);
        const float glow = l.glow * lit;
        const juce::Point<float> body (left ? trussX + 20.0f : trussX - 20.0f, b.getHeight() * ((float) i + 0.42f) / (float) n);
        const float angle = std::atan2 (target.y - body.y, target.x - body.x);
        const juce::Point<float> dir (std::cos (angle), std::sin (angle));
        const auto lens = body + dir * 8.0f;

        // the beam: longer and brighter with the reduction
        if (glow > 0.01f)
        {
            const float length = 16.0f + 58.0f * glow, spread = 0.28f;
            juce::Path beam;
            const juce::Point<float> side (-dir.y, dir.x);
            beam.startNewSubPath (lens + side * 3.5f);
            beam.lineTo (lens + dir * length + side * (3.5f + length * spread));
            beam.lineTo (lens + dir * length - side * (3.5f + length * spread));
            beam.lineTo (lens - side * 3.5f);
            beam.closeSubPath();
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.5f * glow), lens.x, lens.y, colour.withAlpha (0.0f),
                                                     (lens + dir * length).x, (lens + dir * length).y, false));
            g.fillPath (beam);
        }

        // the yoke (from the truss) and the can
        g.setColour (palette (copper).withAlpha (0.8f));
        g.drawLine (trussX, body.y, body.x, body.y, 1.5f);
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (body));
        juce::Path can;
        can.addRoundedRectangle (-9.0f, -6.0f, 16.0f, 12.0f, 3.0f);
        can.addRectangle (-11.0f, -3.0f, 2.5f, 6.0f); // the back
        const auto place = juce::AffineTransform::rotation (angle).translated (body);
        g.setColour (palette (juce::Colour (0xff2c2160)));
        g.fillPath (can, place);
        g.setColour (palette (copper).withAlpha (0.9f));
        g.strokePath (can, juce::PathStrokeType (1.0f), place);

        // the lens, and its halo when lit
        if (glow > 0.01f)
        {
            g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.7f * glow), lens.x, lens.y, colour.withAlpha (0.0f), lens.x + 6.0f + 10.0f * glow,
                                                     lens.y, true));
            g.fillEllipse (juce::Rectangle<float> (2.0f * (6.0f + 10.0f * glow), 2.0f * (6.0f + 10.0f * glow)).withCentre (lens));
        }
        juce::Path lensShape;
        lensShape.addEllipse (-2.0f, -5.0f, 4.0f, 10.0f);
        const auto lensPlace = juce::AffineTransform::rotation (angle).translated (lens);
        g.setColour (colour.withMultipliedBrightness (0.35f + 0.65f * glow).withAlpha (0.5f + 0.5f * glow));
        g.fillPath (lensShape, lensPlace);
        g.setColour (palette (cream).withAlpha (0.25f + 0.6f * glow));
        g.strokePath (lensShape, juce::PathStrokeType (0.8f), lensPlace);

        // name and amount
        const auto text = juce::Rectangle<float> (52.0f, 9.0f).withCentre ({ body.x, body.y + 14.0f });
        g.setFont (gk::GrooveFonts::font (7.5f).withExtraKerningFactor (0.08f));
        g.setColour (palette (cream).withAlpha (0.5f + 0.45f * glow));
        g.drawText (names[si], text, juce::Justification::centred, false);
        if (std::abs (l.db) >= 0.1f && lit > 0.5f)
        {
            g.setFont (gk::GrooveFonts::font (7.0f));
            g.setColour (colour.withAlpha (0.6f + 0.4f * glow));
            g.drawText (l.source == Source::autoGain ? signedDb (l.db, true) : signedDb (-l.db, false), text.translated (0.0f, 9.0f),
                        juce::Justification::centred, false);
        }
    }
}

//==============================================================================
class ABCompareBar::Pill final : public juce::Button
{
public:
    Pill (const gk::Palette& p, const juce::String& text) : juce::Button (text), palette (p)
    {
        setWantsKeyboardFocus (true);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f).translated (0.0f, down ? 0.5f : 0.0f);
        const bool on = getToggleState();
        g.setColour (palette (on ? gold : night).withMultipliedBrightness (over ? 1.25f : 1.0f));
        g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (palette (on ? copper : violet).withAlpha (hasKeyboardFocus (false) ? 1.0f : 0.8f));
        g.drawRoundedRectangle (r, r.getHeight() * 0.5f, hasKeyboardFocus (false) ? 2.0f : 1.3f);
        g.setColour (palette (on ? night : cream));
        g.setFont (gk::GrooveFonts::font (9.0f).withExtraKerningFactor (0.08f));
        g.drawText (getButtonText(), r, juce::Justification::centred);
    }

private:
    const gk::Palette& palette;
};

ABCompareBar::ABCompareBar (SpotlightProcessor& p, const gk::Palette& pal) : proc (p)
{
    setTitle ("A/B compare");
    a = std::make_unique<Pill> (pal, "A");
    b = std::make_unique<Pill> (pal, "B");
    copy = std::make_unique<Pill> (pal, "COPY");
    for (auto* pill : { a.get(), b.get(), copy.get() })
        addAndMakeVisible (*pill);
    a->setTitle ("Slot A");
    b->setTitle ("Slot B");
    a->setTooltip (gk::tr ("A : les r\xc3\xa9glages du slot A (compare avec B)", "A: the settings of slot A (compare with B)"));
    b->setTooltip (gk::tr ("B : les r\xc3\xa9glages du slot B (au premier clic, une copie de A)", "B: the settings of slot B (a copy of A on the first click)"));
    a->onClick = [this] { proc.selectSlot (0); refresh(); };
    b->onClick = [this] { proc.selectSlot (1); refresh(); };
    copy->onClick = [this]
    {
        proc.copyToOtherSlot();
        refresh();
    };
    refresh();
}

ABCompareBar::~ABCompareBar() = default;

void ABCompareBar::resized()
{
    a->setBounds (0, 0, 24, getHeight());
    b->setBounds (24, 0, 24, getHeight());
    copy->setBounds (52, 0, getWidth() - 52, getHeight());
}

void ABCompareBar::refresh()
{
    const int s = proc.getActiveSlot();
    if (s == shown)
        return;
    shown = s;
    a->setToggleState (s == 0, juce::dontSendNotification);
    b->setToggleState (s == 1, juce::dontSendNotification);
    copy->setTitle (s == 0 ? "Copy A to B" : "Copy B to A");
    copy->setTooltip (s == 0 ? gk::tr ("COPY : copie A dans B", "COPY: copies A into B") : gk::tr ("COPY : copie B dans A", "COPY: copies B into A"));
}
} // namespace sp
