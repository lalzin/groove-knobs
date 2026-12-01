#pragma once

#include "PewPewProcessor.h"

namespace pp
{
/** WAV: one hit, as Pew Pew plays it now (preset, knobs, chips, the "⋯"
    panel, ROOM and ECHO tails at the host tempo), rendered offline at the
    moment of the drag, to drop on a track or into a sampler. */
namespace bounce
{
    struct Hit
    {
        int note = 60;
        float velocity = 0.8f; // 0..1
    };

    /** The hit to export: the last note played, else C3 (60) at 0.8. */
    Hit lastHit (PewPewProcessor& live);

    /** Message thread: renders `hit` through an offline copy of the live
        plugin (its state, its tempo), until the voices and the effects are
        silent (-90 dB for 0.25 s) or `maxSeconds`; silence trimmed at the end
        (a 5 ms fade, no cut). Stereo. */
    juce::AudioBuffer<float> renderHit (PewPewProcessor& live, const Hit& hit, double sampleRate, double maxSeconds = 10.0);

    /** e.g. "PewPew_Laser_Pew_C3_v100". */
    juce::String fileNameFor (PewPewProcessor& live, const Hit& hit);

    /** Message thread: renders `hit` and writes it into `folder` (created
        if needed), 32-bit float WAV, never over an earlier file; the same
        hit with the same settings gives the same file back. Invalid file if
        the render or the write fails. */
    juce::File writeHit (PewPewProcessor& live, const juce::File& folder, const Hit& hit);

    /** ~/Music/Pew Pew (not created: writeHit does it when it writes). */
    juce::File defaultFolder();
} // namespace bounce
} // namespace pp
