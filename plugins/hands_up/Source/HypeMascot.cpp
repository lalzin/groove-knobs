#include "HypeMascot.h"
#include "SoundBank.h"
#if __has_include(<HandsUpArt.h>)
 #include <HandsUpArt.h>
 #define HU_HAS_ART 1
#else
 #define HU_HAS_ART 0
#endif

namespace hu
{
namespace
{
    const juce::Colour yellow (0xfffbc70f), purple (0xff10224f), white (0xffffffff); // the rocket's yellow; "purple" = the night blue
    enum PhaseId { idle, building, pending, gap, tails, down };
} // namespace

HypeMascot::HypeMascot (HandsUpProcessor& p, gk::AudioFeatures& f, const gk::Palette& pal) : MascotComponent (f, pal), proc (p)
{
    lastPreset = proc.getPresetParameter().getIndex();
    for (int i = 0; i < HandsUpDsp::numPads; ++i)
        lastSamples[(size_t) i] = proc.getSampleName (i);
    setFrames (loadFrames());
    showSleepZ = true;
    motion = 0.6f;
}

std::vector<juce::Image> HypeMascot::loadFrames()
{
    std::vector<juce::Image> frames;
#if HU_HAS_ART
    for (int i = 0;; ++i)
    {
        int size = 0;
        const auto name = "hype_" + juce::String (i) + "_png";
        const char* data = HUArt::getNamedResource (name.toRawUTF8(), size);
        if (data == nullptr)
            break;
        if (auto img = juce::ImageCache::getFromMemory (data, size); img.isValid())
            frames.push_back (img);
    }
#endif
    if (frames.empty())
        for (int i = 0; i < numPoses; ++i)
        {
            juce::Image img (juce::Image::ARGB, 300, 340, true);
            juce::Graphics g (img);
            drawMegaphone (g, { 0.0f, 0.0f, 300.0f, 340.0f }, i);
            frames.push_back (img);
        }
    return frames;
}

int HypeMascot::available (int frame) const noexcept
{
    if (frame < numPoses || numFrames() >= numAllFrames)
        return frame;
    switch (frame)
    {
        case countOne: case countTwo: case countThree: case countFour: case fistUp: return pumpHigh;
        case clapOpen: case clapShut: return pumpLow;
        case shoutOne: case shoutTwo: return pumpFast;
        case laughCrouch: return landing;
        case asleep: return relieved;
        case surprised: return jumping;
        default: return standing;
    }
}

int HypeMascot::padReaction()
{
    // the loudest family wins when several pads hit together (C1: all of them)
    const auto& t = proc.getHandsUpDsp().telemetry;
    int best = -1, rank = -1;
    for (int p = 0; p < HandsUpDsp::numPads; ++p)
    {
        const int n = t.padHits[(size_t) p].load();
        if (n == lastPadHits[(size_t) p])
            continue;
        lastPadHits[(size_t) p] = n;
        const int sound = proc.getChoice (HandsUpDsp::firstPadSoundChoice + p).getIndex();
        int f = fistUp, r = 0;                                   // snares, toms
        const auto cat = hu::sounds::info (sound).category;
        if (sound >= hu::sounds::count) { f = pointYou; r = 1; }            // the user's sample
        else if (cat == hu::sounds::fx) { f = shoutOne; r = 3; }           // the crash, the kick: a big cheer
        else if (cat == hu::sounds::clap) { f = clapOpen; r = 2; }         // claps
        if (r > rank)
            best = f, rank = r;
    }
    if (best == clapOpen)
        best = (++padFlip & 1) ? clapOpen : clapShut;            // the hands meet every other clap
    return best;
}

void HypeMascot::react (int frame, double seconds) noexcept
{
    reactPose = frame;
    reactUntil = now + seconds;
}

int HypeMascot::chooseFrame (float macro, float bypass, bool musicOn)
{
    juce::ignoreUnused (macro);
    const auto& t = proc.getHandsUpDsp().telemetry;
    now = getState().time;
    const int hits = t.hits.load(), drops = t.drops.load(), phase = t.phase.load();
    build = t.build.load();
    if (hits != lastHits)
        hitTime = now;
    if (drops != lastDrops)
        dropTime = now;
    if (lastPhase == down && phase != down)
        downEndTime = now;
    lastHits = hits;
    lastDrops = drops;
    lastPhase = phase;
    if (const int r = padReaction(); r >= 0)
        padPose = r, padTime = now;
    // what happens in the editor: a preset, a render, a sample
    if (const int pr = proc.getPresetParameter().getIndex(); pr != lastPreset)
        lastPreset = pr, presetTime = now;
    const bool rendering = proc.isRendering();
    if (wasRendering && ! rendering)
        react (recordShow, 1.6);
    wasRendering = rendering;
    for (int i = 0; i < HandsUpDsp::numPads; ++i)
        if (const auto n = proc.getSampleName (i); n != lastSamples[(size_t) i])
        {
            lastSamples[(size_t) i] = n;
            if (n.isNotEmpty())
                react (thumbsUp, 1.0);
        }

    auto set = [this] (int f) { return pose = available (f); };
    if (bypass >= 0.5f)
        return set (asleep);
    const double bpm = juce::jlimit (40.0, 300.0, (double) t.bpm.load());
    const auto beat = (int) std::floor (now * bpm / 60.0);
    const bool onHit = now - hitTime < 0.06;
    const bool oddDrop = (drops & 1) == 0; // the 2nd, 4th... drop

    if (now - dropTime < 0.45)
        return set (oddDrop ? surprised : jumping);
    if (now - dropTime < 1.6)
        return set (oddDrop ? laughCrouch : landing);
    switch (phase)
    {
        case building:
        {
            // the last 4 bars of a counted build: he counts them down on his fingers
            const float left = t.barsLeft.load();
            if (left > 0.0f && left <= 4.0f)
            {
                static constexpr int fingers[] { countOne, countTwo, countThree, countFour };
                return set (fingers[juce::jlimit (0, 3, (int) std::ceil (left) - 1)]);
            }
            if (build > 0.7f)
                return set (onHit ? pumpFast : shaking);
            if (build > 0.45f)
                return set (onHit ? pumpFast : pumpHigh);
            if (build > 0.2f)
                return set (onHit ? pumpHigh : pumpLow);
            return set (onHit ? pumpLow : kneesBent);
        }
        case pending:
            return set (frozen);
        case gap:
            return set (crouching);
        case down:
            return set ((int) std::floor (now * 4.0) % 2 == 0 ? fanning : sitting);
        default:
            break;
    }
    if (now - downEndTime < 1.2)
        return set (relieved);
    if (now - downEndTime < 2.2)
        return set (thumbsUp);
    if (now - padTime < 0.22)
        return set (padPose);
    if (now - presetTime < 0.3)
        return set (surprised);
    if (now - presetTime < 1.1)
        return set (pointYou);
    if (now < reactUntil && reactPose >= 0)
        return set (reactPose);
    if (rendering)
        return set (recordHug);
    if (! musicOn)
    {
        // no music: he shows off his record, now and then
        static constexpr int calmCycle[] { standing, recordShow, recordShow, recordHug, standing, standing };
        return set (calmCycle[(size_t) ((int) std::floor (now / 1.5) % 6)]);
    }
    static constexpr int idleCycle[] { standing, kneesBent, standing2, hop };
    static constexpr int hypeCycle[] { pointYou, kneesBent, fistUp, hop };
    return set (((beat >> 3) & 1) ? hypeCycle[(size_t) (beat & 3)] : idleCycle[(size_t) (beat & 3)]);
}

void HypeMascot::paintCharacter (juce::Graphics& g, juce::Rectangle<float> figure, const juce::AffineTransform& animation)
{
    // above 0.7 he shakes and puffs up; the roll's hits bounce him
    auto extra = juce::AffineTransform();
    const float c = figure.getCentreX(), feet = figure.getBottom();
    if (pose == shaking || (lastPhase == building && build > 0.7f))
    {
        const float k = juce::jmap (build, 0.7f, 1.0f, 1.0f, 2.6f);
        extra = extra.scaled (1.0f + 0.06f * (build - 0.7f) / 0.3f, 1.0f + 0.05f * (build - 0.7f) / 0.3f, c, feet)
                    .translated ((rng.nextFloat() - 0.5f) * k, (rng.nextFloat() - 0.5f) * k);
    }
    if (lastPhase == building && now - hitTime < 0.08)
        extra = extra.translated (0.0f, -3.0f * build * (float) (1.0 - (now - hitTime) / 0.08));
    if (pose == jumping || pose == surprised)
        extra = extra.translated (0.0f, -figure.getHeight() * 0.12f * (float) std::sin (juce::jlimit (0.0, 1.0, (now - dropTime) / 0.45) * juce::MathConstants<double>::pi));
    drawFrame (g, juce::jlimit (0, numFrames() - 1, pose), figure, extra.followedBy (animation), 1.0f);
}

void HypeMascot::paintBehind (juce::Graphics& g, const State&, juce::Rectangle<float> figure)
{
    // the sound waves out of the horn while building (more, brighter with the build)
    if (lastPhase != building && lastPhase != pending)
        return;
    const auto mouth = juce::Point<float> (figure.getRight() - figure.getWidth() * 0.12f, figure.getY() + figure.getHeight() * 0.36f);
    const int n = 1 + (int) (build * 3.99f);
    const float speed = 0.8f + 2.2f * build;
    for (int i = 0; i < n; ++i)
    {
        const float ph = (float) std::fmod (now * speed + (double) i / (double) n, 1.0);
        const float r = 10.0f + ph * figure.getWidth() * 0.45f;
        juce::Path arc;
        arc.addCentredArc (mouth.x, mouth.y, r, r * 1.15f, 0.0f, 0.35f * juce::MathConstants<float>::pi, 0.75f * juce::MathConstants<float>::pi, true);
        g.setColour (palette (yellow).withAlpha ((1.0f - ph) * (0.35f + 0.6f * build)));
        g.strokePath (arc, juce::PathStrokeType (2.0f + 2.0f * build, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

void HypeMascot::paintOverlay (juce::Graphics& g, const State&, juce::Rectangle<float> figure)
{
    // sweat when the build is high
    if (lastPhase == building && build > 0.6f)
    {
        for (int i = 0; i < 3; ++i)
        {
            const float ph = (float) std::fmod (now * 1.6 + i * 0.33, 1.0);
            const float x = figure.getX() + figure.getWidth() * (0.22f + 0.28f * (float) i);
            const float y = figure.getY() + figure.getHeight() * (0.12f + 0.25f * ph);
            juce::Path drop;
            drop.startNewSubPath (x, y - 5.0f);
            drop.quadraticTo (x + 3.5f, y + 1.0f, x, y + 3.0f);
            drop.quadraticTo (x - 3.5f, y + 1.0f, x, y - 5.0f);
            g.setColour (palette (white).withAlpha ((1.0f - ph) * 0.9f));
            g.fillPath (drop);
        }
    }
    // stars at the drop
    const double sinceDrop = now - dropTime;
    if (sinceDrop >= 0.0 && sinceDrop < 1.4)
    {
        const auto c = figure.getCentre().translated (0.0f, -figure.getHeight() * 0.2f);
        const float k = (float) (sinceDrop / 1.4);
        for (int i = 0; i < 7; ++i)
        {
            const float a = (float) i / 7.0f * juce::MathConstants<float>::twoPi + 0.4f;
            const float r = figure.getWidth() * (0.2f + 0.5f * k);
            juce::Path star;
            star.addStar (c.translated (std::cos (a) * r, std::sin (a) * r * 0.8f), 5, 2.5f, 6.5f, a);
            g.setColour (palette (i % 2 == 0 ? yellow : white).withAlpha (1.0f - k));
            g.fillPath (star);
        }
    }
    // the fan's breeze in the downlifter
    if (lastPhase == down)
    {
        const auto at = juce::Point<float> (figure.getX() + figure.getWidth() * 0.15f, figure.getY() + figure.getHeight() * 0.45f);
        for (int i = 0; i < 3; ++i)
        {
            const float ph = (float) std::fmod (now * 1.2 + i * 0.33, 1.0);
            juce::Path w;
            const float y = at.y + (float) i * 9.0f - 9.0f;
            w.startNewSubPath (at.x - ph * 22.0f, y);
            w.quadraticTo (at.x - ph * 22.0f - 8.0f, y - 4.0f, at.x - ph * 22.0f - 16.0f, y);
            g.setColour (palette (white).withAlpha ((1.0f - ph) * 0.6f));
            g.strokePath (w, juce::PathStrokeType (1.8f));
        }
    }
}

void HypeMascot::drawMegaphone (juce::Graphics& g, juce::Rectangle<float> figure, int p)
{
    const auto t = juce::AffineTransform();
    auto palette = [] (juce::Colour c) { return c; };
    // the stand-in until the sprites: a yellow cone with a face, a purple cap
    // on backwards, white gloves, purple sneakers (thick black outlines)
    const auto f = figure.withSizeKeepingCentre (juce::jmin (figure.getWidth(), figure.getHeight() * 0.9f), figure.getHeight());
    const float w = f.getWidth(), h = f.getHeight(), x0 = f.getX(), y0 = f.getY();
    const bool sit = p == sitting || p == fanning || p == relieved;
    const float bodyY = y0 + h * (sit ? 0.36f : 0.22f);
    const juce::Colour ink (0xff070d22);

    juce::Path cone;
    cone.startNewSubPath (x0 + w * 0.18f, bodyY + h * 0.14f);
    cone.lineTo (x0 + w * 0.70f, bodyY - h * 0.02f);
    cone.lineTo (x0 + w * 0.70f, bodyY + h * 0.46f);
    cone.lineTo (x0 + w * 0.18f, bodyY + h * 0.30f);
    cone.closeSubPath();
    juce::Path bell;
    bell.addEllipse (x0 + w * 0.62f, bodyY - h * 0.04f, w * 0.18f, h * 0.52f);
    const bool armsUp = p == jumping || p == landing || p == pumpHigh || p == pumpFast || p == thumbsUp;
    const float armLift = armsUp ? -h * 0.18f : (p == pumpLow ? -h * 0.06f : h * 0.04f);

    auto stroke = [&] (const juce::Path& path, juce::Colour fill, float width)
    {
        g.setColour (palette (fill));
        g.fillPath (path, t);
        g.setColour (palette (ink));
        g.strokePath (path, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
    };
    // legs and sneakers
    for (int i = 0; i < 2; ++i)
    {
        const float lx = x0 + w * (0.34f + 0.2f * (float) i);
        juce::Path leg;
        leg.startNewSubPath (lx, bodyY + h * 0.36f);
        leg.lineTo (lx + (sit ? w * 0.12f : 0.0f), sit ? bodyY + h * 0.5f : y0 + h * 0.9f);
        g.setColour (palette (ink));
        g.strokePath (leg, juce::PathStrokeType (10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
        juce::Path shoe;
        shoe.addRoundedRectangle (lx - w * 0.06f + (sit ? w * 0.12f : 0.0f), (sit ? bodyY + h * 0.5f : y0 + h * 0.9f) - h * 0.03f, w * 0.15f, h * 0.07f, h * 0.03f);
        stroke (shoe, purple, 2.5f);
    }
    // arms and gloves
    for (int i = 0; i < 2; ++i)
    {
        const float sx = x0 + w * (0.30f + 0.22f * (float) i), sy = bodyY + h * 0.2f;
        const float hx = sx + (i == 0 ? -w * 0.16f : w * 0.16f), hy = sy + armLift;
        juce::Path arm;
        arm.startNewSubPath (sx, sy);
        arm.lineTo (hx, hy);
        g.setColour (palette (ink));
        g.strokePath (arm, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t);
        juce::Path glove;
        glove.addEllipse (hx - w * 0.055f, hy - w * 0.055f, w * 0.11f, w * 0.11f);
        stroke (glove, white, 2.5f);
    }
    stroke (cone, yellow, 3.0f);
    stroke (bell, yellow.darker (0.15f), 3.0f);
    // the face on the side of the horn
    const bool closed = p == relieved || p == frozen;
    for (int i = 0; i < 2; ++i)
    {
        const float ex = x0 + w * (0.36f + 0.14f * (float) i), ey = bodyY + h * 0.12f;
        juce::Path eye;
        if (closed)
        {
            eye.startNewSubPath (ex - 4.0f, ey);
            eye.quadraticTo (ex, ey + 3.0f, ex + 4.0f, ey);
            g.setColour (palette (ink));
            g.strokePath (eye, juce::PathStrokeType (2.0f), t);
        }
        else
        {
            eye.addEllipse (ex - 5.0f, ey - 6.0f, 10.0f, 12.0f);
            stroke (eye, white, 2.0f);
            juce::Path pupil;
            pupil.addEllipse (ex - 2.0f, ey - 2.0f, 4.0f, 5.0f);
            g.setColour (palette (ink));
            g.fillPath (pupil, t);
        }
    }
    juce::Path mouth;
    const float mx = x0 + w * 0.43f, my = bodyY + h * 0.24f;
    if (p == frozen || p == crouching)
        mouth.addEllipse (mx - 4.0f, my - 2.0f, 8.0f, 6.0f);
    else
    {
        const float open = (p == pumpFast || p == jumping || p == landing || p == shaking) ? 12.0f : 6.0f;
        mouth.startNewSubPath (mx - 10.0f, my);
        mouth.quadraticTo (mx, my + open * 1.6f, mx + 10.0f, my);
        mouth.closeSubPath();
    }
    stroke (mouth, juce::Colour (0xff7a1f3d), 2.0f);
    // the cap, on backwards (the peak to the left)
    juce::Path cap;
    cap.addPieSegment (x0 + w * 0.26f, bodyY - h * 0.10f, w * 0.34f, h * 0.2f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, 0.0f);
    juce::Path peak;
    peak.addRoundedRectangle (x0 + w * 0.12f, bodyY - h * 0.005f, w * 0.18f, h * 0.035f, h * 0.015f);
    stroke (peak, purple, 2.5f);
    stroke (cap, purple, 2.5f);
}
} // namespace hu
