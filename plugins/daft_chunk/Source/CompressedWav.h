#pragma once
// DAFT CHUNK - the WAV files JUCE's reader refuses: the compressed ones (G.711
// mu-law / A-law, IMA and Microsoft ADPCM, MP3 inside a WAV), common in sample
// packs and old drum machines' sounds. macOS decodes them through Core Audio,
// Windows not at all ("Unknown format"): decoded here, the same everywhere.

#include <juce_audio_formats/juce_audio_formats.h>

namespace daftchunk
{
namespace wav
{
    /** Decodes a compressed WAV (at most `maxFrames` frames, the channels as in
        the file). False (with `error`) if it is not one of these or broken. */
    bool decodeCompressed (const juce::File& file, juce::AudioBuffer<float>& out, double& sampleRate, juce::int64 maxFrames,
                           bool& truncated, juce::String& error);

    /** The same from the file's bytes (tests). */
    bool decodeCompressed (const void* data, size_t size, juce::AudioBuffer<float>& out, double& sampleRate, juce::int64 maxFrames,
                           bool& truncated, juce::String& error);
} // namespace wav
} // namespace daftchunk
