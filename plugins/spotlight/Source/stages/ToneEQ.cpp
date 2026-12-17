#include "ToneEQ.h"

namespace sp
{
void ToneEQ::prepare (double sampleRate)
{
    sr = sampleRate;
    reset();
}

void ToneEQ::reset() noexcept
{
    for (auto* s : { &sBody, &sPresence, &sAir })
        for (auto& st : *s)
            st.reset();
    snap = true;
}

void ToneEQ::setTargets (const Targets& t) noexcept
{
    if (snap)
    {
        now = t;
        snap = false;
    }
    else
    {
        // control-rate glide (32 samples a step): ~10 ms
        constexpr float k = 0.15f;
        now.bodyHz += k * (t.bodyHz - now.bodyHz);
        now.presenceHz += k * (t.presenceHz - now.presenceHz);
        now.airHz += k * (t.airHz - now.airHz);
        now.bodyDb += k * (t.bodyDb - now.bodyDb);
        now.presenceDb += k * (t.presenceDb - now.presenceDb);
        now.airDb += k * (t.airDb - now.airDb);
    }
    body = SvfCoeffs::lowShelf (now.bodyHz, sr, 0.7071, now.bodyDb);
    presence = SvfCoeffs::bell (now.presenceHz, sr, 0.7, now.presenceDb);
    air = SvfCoeffs::highShelf (juce::jmin ((double) now.airHz, 0.4 * sr), sr, 0.7071, now.airDb);
}

void ToneEQ::process (float* const* ch, int numChannels, int n) noexcept
{
    for (int c = 0; c < juce::jmin (numChannels, maxChannels); ++c)
    {
        float* x = ch[c];
        auto& a = sBody[(size_t) c];
        auto& b = sPresence[(size_t) c];
        auto& d = sAir[(size_t) c];
        for (int i = 0; i < n; ++i)
            x[i] = d.process (b.process (a.process (x[i], body), presence), air);
    }
}
} // namespace sp
