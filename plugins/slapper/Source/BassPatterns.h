#pragma once

#include <array>
#include <cstdint>

namespace slapper
{
/** PATTERN: the bass player's lines (a bass arpeggiator). Each pattern is one
    or two bars of sixteenths; while a key (or a chord) is held, Slapper plays
    it on the lowest held note, at the host tempo.

    A step is a note, a ghost (the muted thump), a rest (the note before is
    let go) or a tie (the note before goes on). A note's interval is in
    semitones from the root, or one of the chord's tones: `third` (minor 3 /
    major 3, from the third held in the chord, minor when there is none) and
    `seventh` (the seventh held in the chord, else the minor seventh: the
    funk's dominant). Its accent scales the held key's velocity; its gate is
    the part of the step it lasts (0: held until the next step that plays or
    rests); `slide` glides to it from the note before (the MONO glide). */
namespace patterns
{
    enum Kind : std::uint8_t { rest, note, ghost, tie };
    constexpr int third = 100, seventh = 101;

    struct Step
    {
        Kind kind = rest;
        int interval = 0;     // semitones from the root, or third / seventh
        float accent = 1.0f;  // x the held key's velocity
        float gate = 0.5f;    // fraction of the step (0: until the next step event)
        bool slide = false;
    };

    struct Pattern
    {
        int length = 16; // steps (16: one bar, 32: two)
        std::array<Step, 32> steps {};
    };

    constexpr int numPatterns = 7; // Off + 6, the PATTERN choice's order
    constexpr int stepsPerBar = 16;
    constexpr double stepBeats = 0.25; // a sixteenth, in quarter notes

    namespace detail
    {
        constexpr Step R (float a, float g = 0.5f) { return { note, 0, a, g, false }; }
        constexpr Step N (int iv, float a, float g = 0.5f, bool s = false) { return { note, iv, a, g, s }; }
        constexpr Step S (int iv, float a, float g = 0.5f) { return { note, iv, a, g, true }; } // slid to
        constexpr Step G() { return { ghost, 0, 1.0f, 0.3f, false }; }
        constexpr Step X() { return { rest, 0, 1.0f, 0.0f, false }; }
        constexpr Step T() { return { tie, 0, 1.0f, 0.0f, false }; }
    } // namespace detail

    /** Pattern `index` (1..6; 0 = Off, empty). */
    inline const Pattern& get (int index) noexcept
    {
        using namespace detail;
        static const std::array<Pattern, numPatterns> all {
            Pattern {}, // OFF
            // OCTAVES: the disco octave pump, root on the beat, octave on the "and", a ghost and a pickup
            Pattern { 16, { R (1.0f, 0.45f), X(), N (12, 0.85f, 0.4f), X(), R (0.95f, 0.45f), X(), N (12, 0.85f, 0.4f), G(),
                            R (1.0f, 0.45f), X(), N (12, 0.85f, 0.4f), X(), R (0.95f, 0.45f), X(), N (12, 0.85f, 0.4f), N (12, 0.7f, 0.35f) } },
            // FUNK: two syncopated bars, ghosts between, a slide up to the octave, a chromatic approach back to the one
            Pattern { 32, { R (1.0f, 0.8f), X(), G(), N (12, 0.8f, 0.35f), X(), R (0.75f, 0.45f), N (seventh, 0.85f, 0.0f), S (12, 0.9f, 0.5f),
                            X(), G(), R (0.9f, 0.4f), X(), N (7, 0.8f, 0.45f), G(), N (seventh, 0.85f, 0.45f), N (-1, 0.75f, 0.0f),
                            R (1.0f, 0.0f), T(), G(), R (0.7f, 0.4f), N (12, 0.9f, 0.35f), X(), G(), N (7, 0.8f, 0.45f),
                            N (seventh, 0.85f, 0.4f), X(), N (12, 0.9f, 0.35f), G(), N (12, 0.85f, 0.0f), S (seventh, 0.8f, 0.45f), N (7, 0.8f, 0.45f), N (-1, 0.75f, 0.45f) } },
            // DISCO: the gallop (an eighth and two sixteenths), octaves and the fifth up high
            Pattern { 32, { R (1.0f, 0.5f), X(), N (12, 0.85f, 0.4f), N (12, 0.7f, 0.35f), R (0.95f, 0.5f), X(), N (12, 0.85f, 0.4f), N (seventh, 0.7f, 0.35f),
                            N (7, 0.95f, 0.5f), X(), N (19, 0.85f, 0.4f), X(), R (0.95f, 0.5f), X(), N (12, 0.85f, 0.4f), N (12, 0.7f, 0.35f),
                            R (1.0f, 0.5f), X(), N (12, 0.85f, 0.4f), N (12, 0.7f, 0.35f), R (0.95f, 0.5f), X(), N (12, 0.85f, 0.4f), N (seventh, 0.7f, 0.35f),
                            N (7, 0.95f, 0.5f), X(), N (19, 0.85f, 0.4f), X(), N (third, 0.85f, 0.5f), X(), N (7, 0.8f, 0.45f), N (-1, 0.75f, 0.4f) } },
            // BOOGIE: the boogie-woogie walk in eighths, up the chord and back down
            Pattern { 16, { R (1.0f, 0.8f), X(), N (third, 0.8f, 0.8f), X(), N (7, 0.95f, 0.8f), X(), N (9, 0.8f, 0.8f), X(),
                            N (seventh, 0.95f, 0.8f), X(), N (9, 0.8f, 0.8f), X(), N (7, 0.9f, 0.8f), X(), N (third, 0.8f, 0.6f), G() } },
            // SLAP: the thumb on the root, the pop on the octave (accented), ghosts all around
            Pattern { 32, { R (1.0f, 0.4f), G(), N (12, 1.15f, 0.3f), X(), G(), R (0.85f, 0.4f), N (12, 1.1f, 0.3f), G(),
                            R (0.95f, 0.4f), G(), N (seventh, 0.9f, 0.0f), S (12, 1.1f, 0.3f), G(), N (7, 0.85f, 0.4f), N (12, 1.1f, 0.3f), G(),
                            R (1.0f, 0.4f), G(), G(), N (12, 1.15f, 0.3f), X(), R (0.9f, 0.4f), G(), N (12, 1.05f, 0.3f),
                            N (7, 0.9f, 0.4f), X(), N (-2, 0.85f, 0.4f), X(), R (0.9f, 0.4f), G(), N (12, 1.15f, 0.3f), G() } },
            // WALK: a walking line in quarters, held, a ghost pickup, a chromatic approach to the next one
            Pattern { 32, { R (1.0f, 0.0f), T(), T(), T(), N (third, 0.85f, 0.0f), T(), T(), T(),
                            N (7, 0.9f, 0.0f), T(), T(), T(), N (9, 0.85f, 0.0f), T(), T(), G(),
                            N (12, 0.95f, 0.0f), T(), T(), T(), N (9, 0.85f, 0.0f), T(), T(), T(),
                            N (7, 0.9f, 0.0f), T(), T(), T(), N (6, 0.85f, 0.0f), T(), T(), N (-1, 0.7f, 0.45f) } },
        };
        return all[(size_t) (index >= 0 && index < numPatterns ? index : 0)];
    }
} // namespace patterns
} // namespace slapper
