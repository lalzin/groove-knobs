#pragma once

#include <juce_core/juce_core.h>
#include <array>
#include <atomic>

namespace pp
{
/** ROLL drawn by hand (the MORE panel's step editor): for each hit of a roll
    (0 = the note itself, then the repeats) a LEVEL (0..1, a velocity
    multiplier on top of the roll's own ×0.72 per hit) and a PITCH offset
    (−12..+12 semitones, whole semitones). Flat (100 %, 0 st) = the roll as it
    always was, sample for sample. Not a host parameter: kept in the plugin
    state (like Head Spin's custom shape); presets leave it alone. */
struct RollPattern
{
    static constexpr int maxHits = 16, minPitch = -12, maxPitch = 12;
    std::array<float, maxHits> level;
    std::array<int, maxHits> pitch;

    RollPattern() noexcept
    {
        level.fill (1.0f);
        pitch.fill (0);
    }

    bool operator== (const RollPattern& o) const noexcept { return level == o.level && pitch == o.pitch; }
    bool operator!= (const RollPattern& o) const noexcept { return ! (*this == o); }
    bool isFlat() const noexcept { return *this == RollPattern(); }

    /** A level as the editor sets it: 0..1 in whole percents (100 % = 1.0f exactly). */
    static float snapLevel (float v) noexcept { return (float) juce::jlimit (0, 100, juce::roundToInt (v * 100.0f)) / 100.0f; }
    static int snapPitch (float st) noexcept { return juce::jlimit (minPitch, maxPitch, juce::roundToInt (st)); }

    void resetHit (int i) noexcept
    {
        if (juce::isPositiveAndBelow (i, maxHits))
        {
            level[(size_t) i] = 1.0f;
            pitch[(size_t) i] = 0;
        }
    }

    /** The right-click menu's shapes, drawn over `hits` hits (the hits after
        them keep the last one's values: more HITS continues the shape). */
    enum class Shape { flat, fadeIn, fadeOut, accent1, rise, fall };
    static RollPattern make (Shape s, int hits) noexcept
    {
        RollPattern p;
        const int n = juce::jlimit (2, maxHits, hits);
        for (int i = 0; i < maxHits; ++i)
        {
            const int k = juce::jmin (i, n - 1);
            const float t = (float) k / (float) (n - 1); // 0 .. 1 over the hits
            switch (s)
            {
                case Shape::flat: break;
                case Shape::fadeIn: p.level[(size_t) i] = snapLevel (0.15f + 0.85f * t); break;
                case Shape::fadeOut: p.level[(size_t) i] = snapLevel (1.0f - 0.85f * t); break;
                case Shape::accent1: p.level[(size_t) i] = k == 0 ? 1.0f : 0.45f; break;
                case Shape::rise: p.pitch[(size_t) i] = snapPitch (12.0f * t); break;
                case Shape::fall: p.pitch[(size_t) i] = snapPitch (-12.0f * t); break;
            }
        }
        return p;
    }

    /** "level%:pitch" per hit, ';' between hits (the state). */
    juce::String toString() const
    {
        juce::String s;
        for (int i = 0; i < maxHits; ++i)
            s << juce::roundToInt (level[(size_t) i] * 100.0f) << ":" << pitch[(size_t) i] << ";";
        return s;
    }

    /** Anything missing or unreadable: that hit flat. */
    static RollPattern fromString (const juce::String& text)
    {
        RollPattern p;
        const auto hits = juce::StringArray::fromTokens (text, ";", "");
        for (int i = 0; i < juce::jmin (hits.size(), (int) maxHits); ++i)
        {
            const auto parts = juce::StringArray::fromTokens (hits[i], ":", "");
            if (parts.size() != 2 || ! parts[0].trim().containsOnly ("0123456789") || ! parts[1].trim().containsOnly ("-0123456789"))
                continue;
            p.level[(size_t) i] = snapLevel ((float) parts[0].getIntValue() / 100.0f);
            p.pitch[(size_t) i] = snapPitch ((float) parts[1].getIntValue());
        }
        return p;
    }
};

/** The pattern from the message thread to the audio thread, lock-free and
    without allocation: a sequence lock over atomics. One writer at a time
    (the processor serialises them); the reader never waits — if a write is
    under way it keeps the pattern it had (the next block gets the new one). */
class RollPatternShare
{
public:
    RollPatternShare() noexcept { write (RollPattern()); }

    void write (const RollPattern& p) noexcept
    {
        const auto s = seq.load (std::memory_order_relaxed);
        seq.store (s + 1, std::memory_order_relaxed); // odd: writing
        std::atomic_thread_fence (std::memory_order_release);
        for (size_t i = 0; i < (size_t) RollPattern::maxHits; ++i)
        {
            level[i].store (p.level[i], std::memory_order_relaxed);
            pitch[i].store (p.pitch[i], std::memory_order_relaxed);
        }
        seq.store (s + 2, std::memory_order_release);
    }

    /** Copies the pattern into `out` if it changed since `lastSeq` and no
        write is under way (true: copied). Audio thread. */
    bool readIfChanged (RollPattern& out, std::uint32_t& lastSeq) const noexcept
    {
        const auto s1 = seq.load (std::memory_order_acquire);
        if ((s1 & 1u) != 0 || s1 == lastSeq)
            return false;
        RollPattern p;
        for (size_t i = 0; i < (size_t) RollPattern::maxHits; ++i)
        {
            p.level[i] = level[i].load (std::memory_order_relaxed);
            p.pitch[i] = pitch[i].load (std::memory_order_relaxed);
        }
        std::atomic_thread_fence (std::memory_order_acquire);
        if (seq.load (std::memory_order_relaxed) != s1)
            return false;
        out = p;
        lastSeq = s1;
        return true;
    }

private:
    std::array<std::atomic<float>, RollPattern::maxHits> level;
    std::array<std::atomic<int>, RollPattern::maxHits> pitch;
    std::atomic<std::uint32_t> seq { 0 };
};
} // namespace pp
