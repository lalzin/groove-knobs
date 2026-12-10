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
    bool original = true; // false (FX ONLY): the same file without the selection itself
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
    bool original = true;   // false (FX ONLY): the same file without the landed selection
    static int repeatsFor (int index) noexcept;
    static double divisionBeats (int index) noexcept;
};

/** FX: after the mode (PITCH: on the selection, before it). */
struct FxSettings
{
    float pitch = 0.0f;   // semitones (-12..12), the selection's pitch, its length kept
    float filter = 0.0f;  // -1 (low-pass, dark) .. 0 (off) .. 1 (high-pass, thin)
    float phone = 0.0f;   // 0..1 telephone: mono, 400 Hz - 3 kHz, a little grit (mixed in)
    float drive = 0.0f;   // 0..1 saturation
    float lofi = 0.0f;    // 0..1 fewer bits, lower rate
    float echo = 0.0f;    // 0..1 ping-pong echo on the grid (level and feedback)
    int echoGridIndex = 1; // 1/16, 1/8, 1/8D, 1/4, 1/4D, 1/2
    float reverb = 0.0f;  // 0..1
    enum ReverbType { room, hall, plate, shimmer, dark };
    int reverbType = hall;
    enum EchoType { pingPong, straight, tape };
    int echoType = pingPong;
    enum DriveType { warm, fuzz, tapeDrive };
    int driveType = warm;
    float ramp = 0.0f;    // 0..1 the level rises from silence to the downbeat
    bool onDrop = false;  // the FX go on after the downbeat (else they stop there, the landing is clean)
    static double echoBeats (int index) noexcept;
    bool isNeutral() const noexcept;
};

/** The selection's pitch moved by `semitones`, its length kept (in a copy of the take). */
void pitchSelection (Take& take, Span selection, float semitones);
/** FX on a render (then under 0 dBFS again). */
void applyFx (Render& r, const Take& take, const FxSettings& fx);

/** THROW: the selection where it was in its bar, then its echoes or a frozen reverb. */
struct ThrowSettings
{
    enum Type { echo, freeze };
    int type = echo;
    int lengthIndex = 1;   // the tail: 1, 2, 4, 8 bars
    int gridIndex = 2;     // 1/16, 1/8, 1/8D, 1/4, 1/4D, 1/2, 1/8T
    float feedback = 0.6f; // echo: each repeat's level; freeze: how long it holds
    float tone = 0.4f;     // darker and darker
    float drift = 0.0f;    // the pitch slides down (tape)
    float width = 0.8f;    // ping-pong / stereo
    float mix = 0.8f;      // the tail's level
    bool dry = true;       // the selection is in the file
    static int barsFor (int index) noexcept;
    static double gridBeats (int index) noexcept;
};

Render renderRiser (const Take& take, Span selection, const RiserSettings& s);
Render renderThrow (const Take& take, Span selection, const ThrowSettings& s);
Render renderStutter (const Take& take, Span selection, const StutterSettings& s);

/** Writes a render as a 24-bit WAV. */
bool writeWav (const Render& r, const juce::File& file);
/** Music/Backwash/Backwash_<Mode>_<bpm>bpm_<bars>bars_<n>.wav (a new name each time). */
juce::File nextFile (const juce::File& folder, const Render& r);

/** Linear convolution (FFT), y.size() = x.size() + h.size() - 1. */
std::vector<float> convolve (const std::vector<float>& x, const std::vector<float>& h);
} // namespace bw::studio
