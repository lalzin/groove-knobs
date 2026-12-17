#pragma once

namespace sp
{
/** Audio -> UI: the output's mono signal for the live spectrum behind the EQ
    curve. One writer (the audio thread, in processWet), one reader (the
    editor's timer). Lock-free and allocation-free once constructed: when the
    reader is late (or there is no editor), the samples that do not fit are
    dropped. */
class SpectrumFifo
{
public:
    static constexpr int capacity = 16384; // 0.34 s at 48 kHz, 85 ms at 192 kHz: more than one UI frame

    /** Audio thread. */
    void push (const float* samples, int numSamples) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToWrite (numSamples, s1, n1, s2, n2);
        if (n1 > 0)
            std::copy (samples, samples + n1, buffer.begin() + s1);
        if (n2 > 0)
            std::copy (samples + n1, samples + n1 + n2, buffer.begin() + s2);
        fifo.finishedWrite (n1 + n2);
    }

    /** UI thread: the samples waiting (at most `maxSamples`, oldest first). */
    int pop (float* dest, int maxSamples) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (maxSamples, s1, n1, s2, n2);
        if (n1 > 0)
            std::copy (buffer.begin() + s1, buffer.begin() + s1 + n1, dest);
        if (n2 > 0)
            std::copy (buffer.begin() + s2, buffer.begin() + s2 + n2, dest + n1);
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

    int available() const noexcept { return fifo.getNumReady(); }

    /** The sample rate of what is pushed (set by prepare()). */
    std::atomic<float> sampleRate { 48000.0f };

private:
    juce::AbstractFifo fifo { capacity };
    std::array<float, capacity> buffer {};
};
} // namespace sp
