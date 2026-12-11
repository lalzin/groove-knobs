#include "StudioTake.h"
#include "../Translations.h"

namespace bw::studio
{
std::vector<Span> findWords (const Take& take, int maxWords)
{
    std::vector<Span> words;
    const int n = take.audio.getNumSamples();
    if (n == 0)
        return words;
    const int hop = juce::jmax (1, (int) (0.005 * take.sampleRate));
    const int frames = (n + hop - 1) / hop;
    std::vector<float> env ((size_t) frames, 0.0f);
    float peak = 0.0f;
    for (int f = 0; f < frames; ++f)
    {
        const int a = f * hop, b = juce::jmin (n, a + hop);
        double sum = 0.0;
        for (int ch = 0; ch < take.audio.getNumChannels(); ++ch)
        {
            const float* x = take.audio.getReadPointer (ch);
            for (int i = a; i < b; ++i)
                sum += (double) x[i] * x[i];
        }
        env[(size_t) f] = (float) std::sqrt (sum / juce::jmax (1, (b - a) * take.audio.getNumChannels()));
        peak = juce::jmax (peak, env[(size_t) f]);
    }
    const float threshold = juce::jmax (peak * 0.0316f, 0.001f); // -30 dB under the peak, -60 dBFS
    if (peak < 0.001f)
        return words;
    const int bridge = (int) std::ceil (0.070 * take.sampleRate / hop), shortest = (int) std::ceil (0.040 * take.sampleRate / hop);
    std::vector<std::pair<int, int>> parts; // in frames
    for (int f = 0; f < frames;)
    {
        if (env[(size_t) f] < threshold)
        {
            ++f;
            continue;
        }
        int e = f;
        while (e < frames && env[(size_t) e] >= threshold)
            ++e;
        if (! parts.empty() && f - parts.back().second <= bridge)
            parts.back().second = e;
        else
            parts.emplace_back (f, e);
        f = e;
    }
    const int early = (int) (0.008 * take.sampleRate), late = (int) (0.025 * take.sampleRate);
    for (const auto& [a, b] : parts)
    {
        if (b - a < shortest)
            continue;
        Span s { juce::jmax (0, a * hop - early), juce::jmin (n, b * hop + late) };
        if (! words.empty() && s.start < words.back().end)
            s.start = words.back().end;
        if (s.isEmpty())
            continue;
        words.push_back (s);
        if ((int) words.size() >= maxWords)
            break;
    }
    return words;
}

//==============================================================================
void CaptureRing::prepare (double sr)
{
    sampleRate = sr;
    capacity = (int) std::ceil ((seconds + marginSeconds) * sr);
    for (auto& r : ring)
        r.assign ((size_t) capacity, 0.0f);
    reset();
}

void CaptureRing::reset() noexcept
{
    for (auto& r : ring)
        std::fill (r.begin(), r.end(), 0.0f);
    written.store (0, std::memory_order_release);
    sequence.fetch_add (2, std::memory_order_acq_rel);
    for (auto& b : breaks)
        b.store (0);
    breakCount.store (0);
    playing.store (false);
    expectedBeat = -1.0e9;
    lastBpm = 0.0;
    wasPlaying = false;
}

void CaptureRing::addBreak (std::int64_t at) noexcept
{
    const int k = breakCount.load (std::memory_order_relaxed);
    breaks[(size_t) (k % numBreaks)].store (at, std::memory_order_relaxed);
    breakCount.store (k + 1, std::memory_order_release);
}

void CaptureRing::write (const juce::AudioBuffer<float>& input, int numSamples, const gk::BlockTiming& timing) noexcept
{
    if (capacity <= 0 || numSamples <= 0)
        return;
    const auto start = written.load (std::memory_order_relaxed);
    const int chans = juce::jmin (2, input.getNumChannels());
    if (chans == 0)
        return;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* x = input.getReadPointer (juce::jmin (ch, chans - 1));
        float* r = ring[(size_t) ch].data();
        int pos = (int) (start % capacity);
        for (int i = 0; i < numSamples; ++i)
        {
            r[pos] = x[i];
            if (++pos >= capacity)
                pos = 0;
        }
    }
    // a break in the music: playing starts / stops, a jump (loop, locate), a tempo change
    const bool jumped = std::abs (timing.beatsAtStart - expectedBeat) > 0.01;
    const bool tempoChanged = std::abs (timing.bpm - lastBpm) > 0.01;
    if (timing.isPlaying != wasPlaying || (timing.isPlaying && (jumped || tempoChanged)))
        addBreak (start);
    wasPlaying = timing.isPlaying;
    expectedBeat = timing.beatsAtStart + numSamples * timing.beatsPerSample;
    lastBpm = timing.bpm;
    playing.store (timing.isPlaying, std::memory_order_release);

    // the position of the latest block played (odd sequence while writing): GRAB works
    // while playing, and after a stop (the bars before the stop)
    if (timing.isPlaying)
    {
        sequence.fetch_add (1, std::memory_order_acq_rel);
        position = { start, timing.beatsAtStart, timing.beatsPerSample, timing.bpm, timing.beatsPerBar, start + numSamples };
        sequence.fetch_add (1, std::memory_order_acq_rel);
    }
    written.store (start + numSamples, std::memory_order_release);
}

CaptureRing::Position CaptureRing::readPosition() const noexcept
{
    Position p;
    for (int tries = 0; tries < 1000; ++tries)
    {
        const auto s0 = sequence.load (std::memory_order_acquire);
        if ((s0 & 1u) != 0)
            continue;
        p = position;
        std::atomic_thread_fence (std::memory_order_acquire);
        if (sequence.load (std::memory_order_relaxed) == s0)
            break;
    }
    return p;
}

CaptureRing::Now CaptureRing::now() const
{
    Now n;
    n.playing = playing.load (std::memory_order_acquire);
    const auto p = readPosition();
    if (p.beatsPerSample <= 0.0)
    {
        n.playing = false;
        return n;
    }
    n.beatsPerBar = p.beatsPerBar > 0.0 ? p.beatsPerBar : 4.0;
    n.beat = p.beat + (double) (p.playedUntil - p.sample) * p.beatsPerSample;
    n.bpm = p.bpm;
    n.samplesPerBeat = 1.0 / p.beatsPerSample;
    n.sample = p.playedUntil;
    return n;
}

std::int64_t CaptureRing::breakAfter (std::int64_t sample) const noexcept
{
    std::int64_t first = -1;
    const int count = breakCount.load (std::memory_order_acquire);
    for (int k = juce::jmax (0, count - numBreaks); k < count; ++k)
    {
        const auto b = breaks[(size_t) (k % numBreaks)].load (std::memory_order_relaxed);
        if (b > sample && (first < 0 || b < first))
            first = b;
    }
    return first;
}

CaptureRing::Grabbed CaptureRing::copy (std::int64_t start, std::int64_t end, const Now& at) const
{
    Grabbed g;
    const auto heard = written.load (std::memory_order_acquire);
    end = juce::jmin (end, heard);
    const double samplesPerBar = at.samplesPerBeat * at.beatsPerBar;
    if (capacity <= 0 || end <= start || samplesPerBar <= 0.0)
    {
        g.error = bw::tr ("rien d'enregistr\xc3\xa9", "nothing recorded");
        return g;
    }
    if (start < heard - (std::int64_t) capacity + (std::int64_t) (marginSeconds * sampleRate))
    {
        g.error = bw::tr ("trop long \xc3\xa0 ce tempo (40 s au plus)", "too long at this tempo (40 s at most)");
        return g;
    }
    const int bars = juce::jmax (1, (int) std::ceil ((double) (end - start) / samplesPerBar - 0.02));
    const int length = (int) std::llround (bars * samplesPerBar);
    const int have = (int) juce::jmin ((std::int64_t) length, end - start);
    auto& t = g.take;
    t.sampleRate = sampleRate;
    t.bpm = at.bpm;
    t.beatsPerBar = at.beatsPerBar;
    t.bars = bars;
    t.source = "REC";
    t.audio.setSize (2, length);
    t.audio.clear();
    float peak = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* r = ring[(size_t) ch].data();
        float* y = t.audio.getWritePointer (ch);
        int pos = (int) (start % capacity);
        for (int i = 0; i < have; ++i)
        {
            y[i] = r[pos];
            peak = juce::jmax (peak, std::abs (y[i]));
            if (++pos >= capacity)
                pos = 0;
        }
        // a short fade where the recording stopped (no click)
        const int fade = juce::jmin (have, (int) (0.005 * sampleRate));
        for (int i = 0; i < fade; ++i)
            y[have - 1 - i] *= (float) i / (float) fade;
    }
    if (peak < 0.001f)
    {
        g.take = {};
        g.error = bw::tr ("que du silence enregistr\xc3\xa9", "only silence recorded");
    }
    return g;
}

CaptureRing::Grabbed CaptureRing::grab (int bars) const
{
    Grabbed g;
    if (capacity <= 0)
    {
        g.error = bw::lang ("pas encore pr\xc3\xaat");
        return g;
    }
    const Position p = readPosition();
    const auto end = written.load (std::memory_order_acquire);
    if (p.beatsPerSample <= 0.0 || end <= 0)
    {
        g.error = bw::lang ("rien entendu : lance la lecture");
        return g;
    }
    const double bpb = p.beatsPerBar > 0.0 ? p.beatsPerBar : 4.0;
    // the last bar line played (at or before the last sample played)
    const double beatAtEnd = p.beat + (double) (p.playedUntil - p.sample) * p.beatsPerSample;
    const double lastBar = std::floor (beatAtEnd / bpb + 1.0e-9) * bpb;
    const auto endSample = p.sample + (std::int64_t) std::llround ((lastBar - p.beat) / p.beatsPerSample);
    const auto length = (std::int64_t) std::llround (bars * bpb / p.beatsPerSample);
    const auto startSample = endSample - length;
    // (a margin: the audio thread keeps writing while we copy)
    if ((double) length > seconds * sampleRate + 1.0)
    {
        g.error = bw::lang ("trop long \xc3\xa0 ce tempo (40 s au plus) : prends moins de mesures");
        return g;
    }
    // no break inside: the bars were played in one go
    {
        const int count = breakCount.load (std::memory_order_acquire);
        for (int k = juce::jmax (0, count - numBreaks); k < count; ++k)
        {
            const auto b = breaks[(size_t) (k % numBreaks)].load (std::memory_order_relaxed);
            if (b > startSample && b < endSample)
            {
                g.error = bw::tr ("la lecture a saut\xc3\xa9 (boucle, d\xc3\xa9placement, tempo) : laisse jouer ", "playback jumped (loop, move, tempo): let ")
                          + juce::String (bars) + (bars > 1 ? bw::tr (" mesures d'affil\xc3\xa9""e", " bars play through") : bw::tr (" mesure d'affil\xc3\xa9""e", " bar play through"));
                return g;
            }
        }
    }
    if (startSample < 0 || startSample < end - (std::int64_t) capacity + (std::int64_t) (marginSeconds * sampleRate) || length <= 0)
    {
        g.error = bw::tr ("pas assez entendu : joue ", "not enough heard: play ") + juce::String (bars)
                  + (bars > 1 ? bw::tr (" mesures d'abord", " bars first") : bw::tr (" mesure d'abord", " bar first"));
        return g;
    }
    auto& t = g.take;
    t.sampleRate = sampleRate;
    t.bpm = p.bpm;
    t.beatsPerBar = bpb;
    t.bars = bars;
    t.source = "GRAB";
    t.audio.setSize (2, (int) length);
    float peak = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* r = ring[(size_t) ch].data();
        float* y = t.audio.getWritePointer (ch);
        int pos = (int) (startSample % capacity);
        for (int i = 0; i < (int) length; ++i)
        {
            y[i] = r[pos];
            peak = juce::jmax (peak, std::abs (y[i]));
            if (++pos >= capacity)
                pos = 0;
        }
    }
    if (peak < 0.001f)
    {
        g.take = {};
        g.error = bw::tr ("que du silence dans ces mesures", "only silence in these bars");
    }
    return g;
}
} // namespace bw::studio
