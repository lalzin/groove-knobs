#pragma once
// HANDS UP - offline render of a build (the RENDER button later, the step
// demos now): a note held for N bars at a tempo, then a tail; never on the
// audio thread.

#include "HandsUpProcessor.h"

namespace hu::bounce
{
/** Renders `bars` bars of a held build note (C1) at `bpm`, then `tailBars`
    bars of tail, through `proc` with its current settings. Prepares it. */
juce::AudioBuffer<float> renderBuild (HandsUpProcessor& proc, int bars, double bpm, double sampleRate, double tailBars = 1.0);

/** Length in samples of such a render (bars + tail, 4/4). */
juce::int64 lengthFor (int bars, double bpm, double sampleRate, double tailBars) noexcept;

/** Writes a 24-bit WAV. */
bool writeWav (const juce::AudioBuffer<float>& audio, double sampleRate, const juce::File& file);
} // namespace hu::bounce
