#include "HandsUpBounce.h"

namespace hu::bounce
{
juce::int64 lengthFor (int bars, double bpm, double sampleRate, double tailBars) noexcept
{
    return (juce::int64) std::llround ((bars + tailBars) * 4.0 * 60.0 / bpm * sampleRate);
}

juce::AudioBuffer<float> renderBuild (HandsUpProcessor& proc, int bars, double bpm, double sampleRate, double tailBars)
{
    const auto noteOff = (double) std::llround (bars * 4.0 * 60.0 / bpm * sampleRate);
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::noteOn (1, HandsUpDsp::firstBuildNote, (juce::uint8) 100), 0.0);
    seq.addEvent (juce::MidiMessage::noteOff (1, HandsUpDsp::firstBuildNote), noteOff);
    gk::MidiRenderer::Options opt;
    opt.bpm = bpm;
    return gk::MidiRenderer::render (proc, seq, (int) lengthFor (bars, bpm, sampleRate, tailBars), sampleRate, opt);
}

bool writeWav (const juce::AudioBuffer<float>& audio, double sampleRate, const juce::File& file)
{
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream().release());
    if (stream == nullptr)
        return false;
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream,
                                       juce::AudioFormatWriterOptions()
                                           .withSampleRate (sampleRate)
                                           .withNumChannels (audio.getNumChannels())
                                           .withBitsPerSample (24));
    if (writer == nullptr)
        return false;
    return writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
}
} // namespace hu::bounce
