#pragma once
// Backwash 2, the STUDIO: a phrase captured from the input (or a dropped
// file), its words, and what the modes (RISER, STUTTER...) make of it.
//
//   audio thread ──CaptureRing (the last ~40 s, with the musical position)──┐
//   message thread: GRAB n bars (ending on the last bar line) ──> Take ──────┴─> words, renders

#include <groove_core/groove_core.h>

namespace bw::studio
{
/** A captured phrase: stereo, starting on a bar line, whole bars. */
struct Take
{
    juce::AudioBuffer<float> audio; // 2 channels
    double sampleRate = 48000.0, bpm = 120.0, beatsPerBar = 4.0;
    int bars = 0;
    juce::String source; // "GRAB" or the file's name

    bool isEmpty() const noexcept { return audio.getNumSamples() == 0; }
    double samplesPerBeat() const noexcept { return sampleRate * 60.0 / juce::jmax (1.0, bpm); }
    double samplesPerBar() const noexcept { return samplesPerBeat() * beatsPerBar; }
};

/** A sample range [start, end) in a take. */
struct Span
{
    int start = 0, end = 0;
    int length() const noexcept { return end - start; }
    bool isEmpty() const noexcept { return end <= start; }
    bool operator== (const Span& o) const noexcept { return start == o.start && end == o.end; }
};

/** The words (or hits) of a take: the sounding parts between silences.
    Envelope in 5 ms steps; sounding = above -30 dB under the loudest part
    (and above -60 dBFS); gaps under 70 ms are bridged, parts under 40 ms
    dropped; each word starts 8 ms early (its attack) and ends 25 ms late. */
std::vector<Span> findWords (const Take& take, int maxWords = 64);

/** The audio thread's recorder: always writes the input (stereo) into a
    ring, with the musical position of the latest block. GRAB, on the message
    thread, copies the last whole bars. Nothing allocates after prepare. */
class CaptureRing
{
public:
    static constexpr double seconds = 40.0; // 8 bars at 48 BPM (plus a margin: the audio keeps coming while GRAB copies)
    static constexpr double marginSeconds = 2.5;

    void prepare (double sampleRate);
    void reset() noexcept;

    /** Audio thread: one block of input (1 or 2 channels). */
    void write (const juce::AudioBuffer<float>& input, int numSamples, const gk::BlockTiming& timing) noexcept;

    struct Grabbed
    {
        Take take;
        juce::String error; // empty: ok
    };
    /** Message thread: the last `bars` whole bars, ending on the last bar line
        played. Fails when not enough has been heard, or only silence. */
    Grabbed grab (int bars) const;

    /** Message thread: where the playing is now (REC follows it). */
    struct Now
    {
        bool playing = false;
        double beat = 0.0, beatsPerBar = 4.0, bpm = 120.0; // at the last sample played
        double samplesPerBeat = 24000.0;
        std::int64_t sample = 0; // the last sample played (+1), in the ring's count
    };
    Now now() const;
    /** The first break in the playing (stop, jump, loop, tempo) after `sample`, or -1. */
    std::int64_t breakAfter (std::int64_t sample) const noexcept;
    /** Message thread: [start, end) of the ring as a take of whole bars (the
        last bar padded with silence). Fails when the ring no longer holds it,
        or only silence. */
    Grabbed copy (std::int64_t start, std::int64_t end, const Now& at) const;

    double getSampleRate() const noexcept { return sampleRate; }
    std::int64_t samplesWritten() const noexcept { return written.load (std::memory_order_acquire); }

private:
    struct Position
    {
        std::int64_t sample = 0; // the block's first sample (since prepare)
        double beat = 0.0, beatsPerSample = 0.0, bpm = 120.0, beatsPerBar = 4.0;
        std::int64_t playedUntil = 0; // the end of that block
    };
    double sampleRate = 48000.0;
    int capacity = 0;
    std::array<std::vector<float>, 2> ring;
    std::atomic<std::int64_t> written { 0 };
    // the position of the latest block (a seqlock: the reader retries on a change)
    std::atomic<std::uint32_t> sequence { 0 };
    Position position;
    // where the playing stopped being continuous (start, jump, loop, tempo change, stop): the last few
    static constexpr int numBreaks = 4;
    std::array<std::atomic<std::int64_t>, numBreaks> breaks {};
    std::atomic<int> breakCount { 0 };
    std::atomic<bool> playing { false };
    double expectedBeat = -1.0e9, lastBpm = 0.0; // audio thread
    bool wasPlaying = false;                     // audio thread
    void addBreak (std::int64_t at) noexcept;
    Position readPosition() const noexcept;
};
} // namespace bw::studio
