#pragma once
// The STUDIO's PLAY: a render played through the plug-in's output, mixed
// over the track. The message thread hands a clip over; the audio thread
// takes it at its next block and hands the old one back to be freed (no
// allocation, no lock on the audio thread).

#include <groove_core/groove_core.h>

namespace bw::studio
{
class PreviewPlayer
{
public:
    ~PreviewPlayer();

    // --- message thread
    void play (juce::AudioBuffer<float> clip);
    void stop() noexcept { stopRequested.store (true); }
    /** Frees the clips the audio thread is done with (call from a timer). */
    void collectGarbage();
    bool isPlaying() const noexcept { return playing.load(); }
    /** A clip handed over that the audio thread has not taken yet (the host is not processing). */
    bool isWaiting() const noexcept { return pending.load() != nullptr; }
    /** 0..1 through the clip playing. */
    float progress() const noexcept;

    // --- audio thread
    void process (juce::AudioBuffer<float>& out, int numSamples) noexcept;

private:
    using Clip = juce::AudioBuffer<float>;
    std::atomic<Clip*> pending { nullptr }, retired { nullptr };
    Clip* current = nullptr; // audio thread
    int position = 0;
    std::atomic<bool> stopRequested { false }, playing { false };
    std::atomic<int> positionShared { 0 }, lengthShared { 1 };
};
} // namespace bw::studio
