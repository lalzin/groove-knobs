#pragma once

#include "../SpotlightProcessor.h"

namespace sp
{
/** A slim vertical peak meter (dBFS, -48 .. 0) with a peak hold and the
    limiter's -1 dBFS ceiling marked. IN reads the engine's input; OUT its
    output plus the OUTPUT knob (the level that leaves the plug-in, the
    crossfade at low SPOTLIGHT aside). Message thread, lock-free reads. */
class LevelMeter final : public juce::Component, public juce::SettableTooltipClient
{
public:
    static constexpr float floorDb = -48.0f, ceilingDb = -1.0f;
    static constexpr float fallDbPerSecond = 24.0f, holdSeconds = 1.5f, peakFallDbPerSecond = 12.0f;

    LevelMeter (SpotlightProcessor& processor, const gk::Palette& palette, bool isOutput);

    /** dt seconds since the last call; bypass 0..1 (the meter falls). */
    void advance (double dt, float bypass);
    /** The current values at once (snapshots). */
    void snap (float bypass);
    void paint (juce::Graphics& g) override;

    float getLevelDb() const noexcept { return levelDb; }
    float getPeakDb() const noexcept { return peakDb; }

private:
    float readDb();

    SpotlightProcessor& proc;
    const gk::Palette& palette;
    const bool output;
    float levelDb = -100.0f, peakDb = -100.0f, peakAge = 0.0f, dim = 0.0f;
};

/** Small stage projectors on a truss, one per stage of the chain: each lights
    up with that stage's gain reduction (brightness and beam length), its name
    under it. They go dark in bypass. */
class StageLights final : public juce::Component
{
public:
    enum class Source { leveler, deesser, comp, autoGain, limiter };

    /** `onLeft`: the truss on the left, beams to the right (towards Lumi). */
    StageLights (SpotlightProcessor& processor, const gk::Palette& palette, bool onLeft, std::vector<Source> lamps);

    void advance (double dt, float bypass);
    void snap (float bypass);
    void paint (juce::Graphics& g) override;

    /** 0..1: how lit lamp `i` is (tests, screenshots). */
    float getGlow (int i) const noexcept { return juce::isPositiveAndBelow (i, (int) lamps.size()) ? lamps[(size_t) i].glow : 0.0f; }
    /** The dB -> light mapping: 0 at 0 dB, 1 at the stage's "full" reduction. */
    static float glowFor (Source s, float db) noexcept;

private:
    struct Lamp
    {
        Source source;
        float glow = 0.0f, db = 0.0f;
    };
    float read (Source s) const noexcept;

    SpotlightProcessor& proc;
    const gk::Palette& palette;
    const bool left;
    std::vector<Lamp> lamps;
    float dark = 0.0f; // bypass
};

/** A / B compare: two slot buttons and COPY (the current slot into the other). */
class ABCompareBar final : public juce::Component
{
public:
    ABCompareBar (SpotlightProcessor& processor, const gk::Palette& palette);
    ~ABCompareBar() override;
    void resized() override;
    /** Follows the processor (a state loaded by the host). */
    void refresh();

private:
    class Pill;
    SpotlightProcessor& proc;
    std::unique_ptr<Pill> a, b, copy;
    int shown = -1;
};
} // namespace sp
