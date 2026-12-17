#include "LumiMascot.h"
#include <SpotlightArt.h>

namespace sp
{
namespace
{
    std::vector<juce::Image> loadPrefixed (const char* prefix)
    {
        std::vector<juce::Image> frames;
        for (int i = 0;; ++i)
        {
            int size = 0;
            const auto name = juce::String (prefix) + "_" + juce::String (i) + "_png";
            const char* data = SPArt::getNamedResource (name.toRawUTF8(), size);
            if (data == nullptr)
                break;
            if (auto img = juce::ImageCache::getFromMemory (data, size); img.isValid())
                frames.push_back (img);
        }
        return frames;
    }

    /** Deterministic pseudo-random in [0, 1) (particles: no state, no allocation). */
    float hash01 (std::uint32_t x) noexcept
    {
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
        return (float) (x & 0xffffffu) / 16777216.0f;
    }
} // namespace

std::vector<juce::Image> LumiMascot::loadFrames() { return loadPrefixed ("lumi"); }
std::vector<juce::Image> LumiMascot::loadParticles() { return loadPrefixed ("fx"); }

LumiMascot::LumiMascot (SpotlightProcessor& p, const gk::Palette& pal) : MascotComponent (p.getFeatures(), pal), proc (p)
{
    setFrames (loadFrames());
    particles = loadParticles();
    showSleepZ = false; // his back is turned in bypass: no generic "Zzz"
    motion = 0.35f;     // the poses carry the moves
    repaintEvery = 2;   // 30 fps
}

void LumiMascot::start (Act a) noexcept
{
    if (act != a)
    {
        act = a;
        actSince = getState().time;
    }
}

int LumiMascot::sequence (int first, int count, double fps, bool loop) const noexcept
{
    const int k = (int) std::floor ((getState().time - actSince) * fps);
    return first + (loop ? k % count : juce::jmin (k, count - 1));
}

int LumiMascot::chooseFrame (float macro, float bypass, bool musicOn)
{
    const auto& s = getState();
    const bool snapshot = s.time - lastTime <= 0.0;
    lastTime = s.time;
    auto& tel = proc.getTelemetry();
    auto& feat = getFeatures();
    const float a = juce::jlimit (0.0f, 1.0f, macro);
    beam = snapshot ? a * (1.0f - bypass) : beam + 0.15f * (a * (1.0f - bypass) - beam);

    if (numFrames() < numPoses)
        return 0;
    const double inAct = s.time - actSince;

    // --- the events of the last frame
    const auto sib = tel.sibilants.load (std::memory_order_relaxed);
    const bool newS = started && sib != lastSibilants;
    lastSibilants = sib;
    const auto tr = feat.transientCount.load (std::memory_order_relaxed);
    const bool newHit = started && tr != lastTransients;
    lastTransients = tr;
    const int preset = proc.hasPresetParameter() ? proc.getPresetParameter().getIndex() : 0;
    const bool newPreset = started && lastPreset >= 0 && preset != lastPreset;
    lastPreset = preset;
    const bool bypassed = bypass >= 0.5f;

    if (! started)
    {
        started = true;
        wasBypassed = bypassed;
        wasAsleep = a < 0.02f;
        start (bypassed ? Act::back : (snapshot ? (a < 0.02f ? Act::sleep : Act::lit) : Act::wave));
    }

    // --- bypass: turn away / turn back (they finish before anything else)
    if (bypassed != wasBypassed)
    {
        wasBypassed = bypassed;
        start (bypassed ? Act::turnAway : Act::turnBack);
    }
    if (act == Act::turnAway)
        return inAct < 0.75 ? sequence (backA, 8, 10.0, false) : (start (Act::back), backA + 7);
    if (act == Act::back || bypassed)
        return backA + 7;
    if (act == Act::turnBack && inAct < 0.8)
        return sequence (frontA, 8, 10.0, false);

    // --- one-shot reactions, by priority
    const bool asleep = a < 0.02f;
    if (act == Act::wave && inAct < 1.4)
        return sequence (waveA, 8, 6.0, false);
    if (newPreset && ! asleep)
        start (Act::stars);
    if (act == Act::stars && inAct < 1.0)
        return sequence (starsA, 8, 8.0, false);

    const float limiter = tel.limiterDb.load (std::memory_order_relaxed);
    if (! asleep && limiter > 3.0f)
    {
        start (Act::sweat);
        // the harder it squashes, the redder; he shakes between two poses
        const int base = juce::jlimit (0, 6, (int) ((limiter - 3.0f) / 6.0f * 7.0f));
        return sweatA + base + ((int) std::floor (s.time * 8.0) & 1);
    }

    if (newS && ! asleep)
        squintUntil = s.time + 0.28;
    if (s.time < squintUntil)
    {
        act = Act::squint;
        static const int squint[] { 2, 3, 4, 5 };
        return squintA + squint[(int) std::floor (s.time * 14.0) % 4];
    }

    const float inputDb = tel.inputDb.load (std::memory_order_relaxed);
    if (newHit && ! asleep && inputDb > -4.0f && s.time - lastSurprise > 4.0)
    {
        lastSurprise = s.time;
        start (Act::surprise);
    }
    if (act == Act::surprise && inAct < 0.7)
        return sequence (surpriseA, 8, 12.0, false);

    // --- the knob's travel
    if (asleep)
    {
        start (Act::sleep);
        wasAsleep = true;
        return sequence (sleepA, 8, 3.0, true);
    }
    if (wasAsleep)
    {
        wasAsleep = false;
        start (Act::wake);
    }
    if (act == Act::wake && inAct < 0.45)
        return sequence (wakeA, 3, 7.0, false);

    const bool voice = feat.rms.load (std::memory_order_relaxed) > 0.01f; // ~ -40 dBFS
    const int beatStep = (int) std::floor (feat.beats.load (std::memory_order_relaxed) * 2.0); // two poses a beat
    if (s.playing && a >= 0.75f)
    {
        if (a >= 0.93f)
        {
            start (Act::hype);
            return hypeA + beatStep % 8;
        }
        start (Act::dance);
        return (a >= 0.85f ? pointA : stepA) + beatStep % 8;
    }
    if (voice && musicOn && a >= 0.3f)
    {
        start (Act::sing);
        return sequence (singA, 8, 6.0, true);
    }
    start (Act::lit);
    // brighter and happier as the knob rises; a slow blink between two poses
    const int level = juce::jlimit (0, 4, (int) (a / 0.75f * 5.0f));
    return litA + level;
}

void LumiMascot::paintBehind (juce::Graphics& g, const State& s, juce::Rectangle<float> figure)
{
    // the beam, from above onto Lumi: wider and brighter with the knob
    const float b = juce::jlimit (0.0f, 1.0f, beam);
    if (b <= 0.01f)
        return;
    const auto area = getLocalBounds().toFloat();
    const float cx = figure.getCentreX();
    const float topHalf = 6.0f + 18.0f * b, bottomHalf = figure.getWidth() * (0.35f + 0.45f * b);
    const float floorY = figure.getBottom();
    juce::Path cone;
    cone.startNewSubPath (cx - topHalf, area.getY());
    cone.lineTo (cx + topHalf, area.getY());
    cone.lineTo (cx + bottomHalf, floorY);
    cone.lineTo (cx - bottomHalf, floorY);
    cone.closeSubPath();
    const float flicker = 0.92f + 0.08f * (float) std::sin (s.time * 7.3);
    juce::ColourGradient grad (juce::Colour (0xfffff1c9).withAlpha (0.10f + 0.45f * b * flicker), cx, area.getY(),
                               juce::Colour (0xffff9ad5).withAlpha (0.05f + 0.25f * b), cx, floorY, false);
    g.setGradientFill (grad);
    g.fillPath (cone);
    // the light pool on the floor
    const auto pool = juce::Rectangle<float> (bottomHalf * 2.0f, 10.0f + 8.0f * b).withCentre ({ cx, floorY - 2.0f });
    g.setColour (juce::Colour (0xfffff4d6).withAlpha (0.15f + 0.45f * b));
    g.fillEllipse (pool);
}

void LumiMascot::paintOverlay (juce::Graphics& g, const State& s, juce::Rectangle<float> figure)
{
    // asleep: a few "z" drifting up
    if (act == Act::sleep)
    {
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        for (int k = 0; k < 3; ++k)
        {
            const float ph = (float) std::fmod (s.time * 0.5 + k / 3.0, 1.0);
            g.setColour (juce::Colours::white.withAlpha (0.8f * (1.0f - ph)));
            g.drawText ("z", juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ figure.getRight() - 8.0f + 10.0f * ph + 6.0f * (float) k,
                                                                                figure.getY() + 12.0f - 30.0f * ph }),
                        juce::Justification::centred);
        }
    }

    // above 70 %: particles floating up in the beam
    const float b = juce::jlimit (0.0f, 1.0f, beam);
    const float amountIn = gk::macro::lateOnset (b, 0.7f);
    if (amountIn <= 0.0f || particles.empty())
        return;
    const int count = (int) std::round (10.0f * amountIn);
    const float floorY = figure.getBottom();
    for (int k = 0; k < count; ++k)
    {
        const float speed = 0.12f + 0.12f * hash01 ((std::uint32_t) k * 7u + 1u);
        const double life = s.time * speed + hash01 ((std::uint32_t) k * 13u + 5u);
        const int generation = (int) std::floor (life);
        const float ph = (float) (life - generation);
        const auto seed = (std::uint32_t) (k * 101 + generation * 7919);
        const float x = figure.getCentreX() + (hash01 (seed) - 0.5f) * figure.getWidth() * (0.4f + 0.6f * ph * b);
        const float y = floorY - ph * (floorY - (float) getLocalBounds().getY());
        const auto& img = particles[(size_t) ((seed >> 3) % (std::uint32_t) particles.size())];
        const float size = 9.0f + 7.0f * hash01 (seed + 3u);
        const float alpha = amountIn * std::sin (ph * juce::MathConstants<float>::pi);
        g.setOpacity (alpha);
        g.drawImage (img, juce::Rectangle<float> (size, size).withCentre ({ x, y }), juce::RectanglePlacement::centred);
    }
    g.setOpacity (1.0f);
}
} // namespace sp
