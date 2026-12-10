#pragma once
// The STUDIO's modes: each one turns the selected part of a take into a WAV
// that starts on a bar line and lands on a bar line (the "downbeat"): drop it
// in the DAW one bar (or more) before the drop. Pure functions (allocate,
// message thread or tests).

#include "StudioTake.h"

namespace bw::studio
{
struct Render
{
    juce::AudioBuffer<float> audio; // stereo
    int downbeat = 0;               // the sample where the phrase lands (a bar line)
    int bars = 0;                   // whole bars
    double sampleRate = 48000.0, bpm = 120.0;
    juce::String mode;              // "Riser", "Stutter"
};

/** RISER: a reverse reverb of the selection that swells into the downbeat,
    where the selection then plays (LAND). */
struct RiserSettings
{
    int lengthIndex = 2;  // 1 beat, 2 beats, 1 bar, 2 bars, 4 bars, 8 bars
    float curve = 0.5f;   // 0: a long gentle rise .. 1: everything in the last moment
    float tone = 0.6f;    // the filter opening with the rise (0: none)
    float rewind = 0.0f;  // 0..1: the pitch rises into the downbeat (up to 12 semitones below)
    float chop = 0.0f;    // 0..1: chopped on the grid, faster and faster
    float width = 1.0f;   // 0 mono .. 1.5 extra wide
    bool land = true;     // the selection plays on the downbeat
    static double beatsFor (int lengthIndex, double beatsPerBar) noexcept;
};

/** STUTTER: the selection repeated on the grid into the downbeat. */
struct StutterSettings
{
    int repeatsIndex = 3;   // 1, 2, 4, 8, 16
    int divisionIndex = 1;  // 1/4, 1/8, 1/16, 1/32, 1/8T, 1/16T
    float accel = 0.0f;     // 0..1: the repeats get shorter (a speed-up)
    float pitch = 0.0f;     // semitones per repeat (-12..12)
    float gate = 0.8f;      // how much of each step a repeat plays (0.1..1)
    float filter = 0.0f;    // 0..1: a high-pass rising over the repeats
    float fadeIn = 0.0f;    // 0..1: the first repeats quieter
    bool reverse = false;   // every other repeat backwards
    bool land = true;       // the whole selection plays on the downbeat
    static int repeatsFor (int index) noexcept;
    static double divisionBeats (int index) noexcept;
};

Render renderRiser (const Take& take, Span selection, const RiserSettings& s);
Render renderStutter (const Take& take, Span selection, const StutterSettings& s);

/** Writes a render as a 24-bit WAV. */
bool writeWav (const Render& r, const juce::File& file);
/** Music/Backwash/Backwash_<Mode>_<bpm>bpm_<bars>bars_<n>.wav (a new name each time). */
juce::File nextFile (const juce::File& folder, const Render& r);

/** Linear convolution (FFT), y.size() = x.size() + h.size() - 1. */
std::vector<float> convolve (const std::vector<float>& x, const std::vector<float>& h);
} // namespace bw::studio
