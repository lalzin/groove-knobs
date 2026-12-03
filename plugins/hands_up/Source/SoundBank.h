#pragma once
// HANDS UP - the 30 built-in sounds and the 4 drop impacts, all synthesised
// by the plug-in (no sample from anywhere, see ASSETS.md): snares, claps,
// shouted voices (formant synthesis), disco toms, noise bursts. Rendered
// once per sample rate, mono, peak-normalised.

#include <vector>

namespace hu::sounds
{
enum Category { snare, clap, voice, tom, noise };

struct Info
{
    const char* name;
    Category category;
};

inline constexpr int count = 30;
/** The pads' list: the 30 sounds, then "User sample" (index `count`). */
const Info& info (int index) noexcept;

/** Renders built-in sound `index` (0..29) at `sampleRate`. Deterministic. */
std::vector<float> render (int index, double sampleRate);

enum Impact { impactNone, impactCrash, impactSubKick, impactReverse, impactVocal, numImpacts };
/** Renders an impact. The reverse swell ENDS at its last sample (it is
    played so that its end falls on the drop). */
std::vector<float> renderImpact (int impact, double sampleRate);
} // namespace hu::sounds
