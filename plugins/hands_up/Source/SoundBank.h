#pragma once
// HANDS UP - the pads' sounds and the drop impacts: LALZIN's own samples
// (Assets/sounds, see ASSETS.md), snares, claps, toms and two hits. Decoded
// once, resampled to the host's rate, mono, peak-normalised. No voices.

#include <vector>

namespace hu::sounds
{
enum Category { snare, clap, tom, fx };

struct Info
{
    const char* name;
    Category category;
    const char* file; // in Assets/sounds
};

inline constexpr int count = 26;
/** The pads' list: the 26 sounds, then "User sample" (index `count`). */
const Info& info (int index) noexcept;

/** Built-in sound `index` (0..count-1) at `sampleRate`. Deterministic. */
std::vector<float> render (int index, double sampleRate);

enum Impact { impactNone, impactCrash, impactKick, impactReverse, numImpacts };
/** Renders an impact. The reverse swell ENDS at its last sample (it is
    played so that its end falls on the drop). */
std::vector<float> renderImpact (int impact, double sampleRate);
} // namespace hu::sounds
