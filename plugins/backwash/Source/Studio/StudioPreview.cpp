#include "StudioPreview.h"

namespace bw::studio
{
PreviewPlayer::~PreviewPlayer()
{
    delete pending.exchange (nullptr);
    delete retired.exchange (nullptr);
    delete current;
}

void PreviewPlayer::play (juce::AudioBuffer<float> clip)
{
    collectGarbage();
    stopRequested.store (false);
    delete pending.exchange (new Clip (std::move (clip)));
}

void PreviewPlayer::collectGarbage()
{
    delete retired.exchange (nullptr);
}

float PreviewPlayer::progress() const noexcept
{
    return playing.load() ? (float) positionShared.load() / (float) juce::jmax (1, lengthShared.load()) : 0.0f;
}

void PreviewPlayer::process (juce::AudioBuffer<float>& out, int numSamples) noexcept
{
    // a new clip: the old one goes back (when the slot is free; else next block)
    if (pending.load (std::memory_order_acquire) != nullptr && retired.load (std::memory_order_acquire) == nullptr)
    {
        retired.store (current, std::memory_order_release);
        current = pending.exchange (nullptr, std::memory_order_acq_rel);
        position = 0;
        lengthShared.store (current != nullptr ? current->getNumSamples() : 1);
    }
    if (stopRequested.exchange (false) && current != nullptr)
        position = current->getNumSamples();
    if (current == nullptr || position >= current->getNumSamples())
    {
        playing.store (false);
        return;
    }
    playing.store (true);
    const int n = juce::jmin (numSamples, current->getNumSamples() - position);
    for (int ch = 0; ch < out.getNumChannels(); ++ch)
        out.addFrom (ch, 0, *current, juce::jmin (ch, current->getNumChannels() - 1), position, n);
    position += n;
    positionShared.store (position);
}
} // namespace bw::studio
