#include "CompressedWav.h"
#include <array>
#include <cstring>

namespace daftchunk
{
namespace wav
{
namespace
{
    constexpr int tagMsAdpcm = 0x0002, tagALaw = 0x0006, tagMuLaw = 0x0007, tagImaAdpcm = 0x0011, tagMp3 = 0x0055, tagExtensible = 0xfffe;

    std::uint16_t u16 (const std::uint8_t* p) noexcept { return (std::uint16_t) (p[0] | (p[1] << 8)); }
    std::int16_t s16 (const std::uint8_t* p) noexcept { return (std::int16_t) u16 (p); }
    std::uint32_t u32 (const std::uint8_t* p) noexcept { return (std::uint32_t) p[0] | ((std::uint32_t) p[1] << 8) | ((std::uint32_t) p[2] << 16) | ((std::uint32_t) p[3] << 24); }

    // G.711 (ITU-T), to 16-bit linear
    int muLaw (std::uint8_t v) noexcept
    {
        v = (std::uint8_t) ~v;
        const int sign = v & 0x80, exponent = (v >> 4) & 7, mantissa = v & 0x0f;
        const int magnitude = (((mantissa << 3) + 0x84) << exponent) - 0x84;
        return sign != 0 ? -magnitude : magnitude;
    }
    int aLaw (std::uint8_t v) noexcept
    {
        v ^= 0x55;
        const int sign = v & 0x80, exponent = (v >> 4) & 7, mantissa = v & 0x0f;
        int magnitude = exponent == 0 ? (mantissa << 4) + 8 : ((mantissa << 4) + 0x108) << (exponent - 1);
        return sign != 0 ? magnitude : -magnitude;
    }

    constexpr int imaIndex[16] { -1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8 };
    constexpr int imaStep[89] { 7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
                                107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
                                876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
                                4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
                                22385, 24623, 27086, 29794, 32767 };

    struct ImaState
    {
        int predictor = 0, index = 0;
        int next (int nibble) noexcept
        {
            const int step = imaStep[index];
            int diff = step >> 3;
            if (nibble & 1) diff += step >> 2;
            if (nibble & 2) diff += step >> 1;
            if (nibble & 4) diff += step;
            predictor = juce::jlimit (-32768, 32767, (nibble & 8) != 0 ? predictor - diff : predictor + diff);
            index = juce::jlimit (0, 88, index + imaIndex[nibble]);
            return predictor;
        }
    };

    constexpr int msAdapt[16] { 230, 230, 230, 230, 307, 409, 512, 614, 768, 614, 512, 409, 307, 230, 230, 230 };
    constexpr int msDefaultCoefs[7][2] { { 256, 0 }, { 512, -256 }, { 0, 0 }, { 192, 64 }, { 240, 0 }, { 460, -208 }, { 392, -232 } };

    struct MsState
    {
        int c1 = 256, c2 = 0, delta = 16, s1 = 0, s2 = 0;
        int next (int nibble) noexcept
        {
            const int signedNibble = nibble >= 8 ? nibble - 16 : nibble;
            const int predicted = juce::jlimit (-32768, 32767, ((s1 * c1 + s2 * c2) >> 8) + signedNibble * delta);
            s2 = s1;
            s1 = predicted;
            delta = juce::jmax (16, (msAdapt[nibble] * delta) >> 8);
            return predicted;
        }
    };

    /** Collects the decoded frames (16-bit scale), stops at maxFrames. */
    struct Sink
    {
        juce::AudioBuffer<float>& out;
        juce::int64 maxFrames, frames = 0;
        int channels;
        bool full() const noexcept { return frames >= maxFrames; }
        void grow (juce::int64 wanted)
        {
            const auto n = (int) juce::jmin (wanted, maxFrames);
            if (n > out.getNumSamples())
                out.setSize (channels, n, true, true, true);
        }
        void put (int channel, juce::int64 frame, int value) noexcept
        {
            if (frame < out.getNumSamples())
                out.setSample (channel, (int) frame, (float) value / 32768.0f);
        }
    };

    bool decodeG711 (const std::uint8_t* d, size_t size, int channels, bool mu, Sink& sink)
    {
        const auto total = (juce::int64) (size / (size_t) channels);
        sink.grow (total);
        for (juce::int64 f = 0; f < total && ! sink.full(); ++f, ++sink.frames)
            for (int c = 0; c < channels; ++c)
            {
                const auto v = d[(size_t) f * (size_t) channels + (size_t) c];
                sink.put (c, f, mu ? muLaw (v) : aLaw (v));
            }
        return sink.frames > 0;
    }

    bool decodeIma (const std::uint8_t* d, size_t size, int channels, int blockAlign, Sink& sink)
    {
        const int header = 4 * channels;
        if (blockAlign <= header || (blockAlign - header) % (4 * channels) != 0)
            return false;
        const int perBlock = (blockAlign - header) * 2 / channels + 1;
        const auto blocks = (juce::int64) ((size + (size_t) blockAlign - 1) / (size_t) blockAlign);
        sink.grow (blocks * perBlock);
        std::vector<ImaState> st ((size_t) channels);
        for (size_t at = 0; at + (size_t) header <= size && ! sink.full(); at += (size_t) blockAlign)
        {
            const auto* b = d + at;
            const auto avail = juce::jmin ((size_t) blockAlign, size - at);
            const auto start = sink.frames;
            for (int c = 0; c < channels; ++c)
            {
                st[(size_t) c].predictor = s16 (b + 4 * c);
                st[(size_t) c].index = juce::jlimit (0, 88, (int) b[4 * c + 2]);
                sink.put (c, start, st[(size_t) c].predictor);
            }
            // then, for each channel in turn, 4 bytes = 8 samples (low nibble first)
            juce::int64 written = 1;
            for (size_t p = (size_t) header; p + 4 * (size_t) channels <= avail; p += 4 * (size_t) channels)
            {
                for (int c = 0; c < channels; ++c)
                    for (int k = 0; k < 8; ++k)
                    {
                        const auto byte = b[p + 4 * (size_t) c + (size_t) (k / 2)];
                        sink.put (c, start + written + k, st[(size_t) c].next ((k & 1) == 0 ? (byte & 0x0f) : (byte >> 4)));
                    }
                written += 8;
            }
            sink.frames = juce::jmin (sink.maxFrames, start + written);
        }
        return sink.frames > 0;
    }

    bool decodeMs (const std::uint8_t* d, size_t size, int channels, int blockAlign, const std::vector<std::array<int, 2>>& coefs, Sink& sink)
    {
        const int header = 7 * channels;
        if (blockAlign <= header || coefs.empty())
            return false;
        const int perBlock = (blockAlign - header) * 2 / channels + 2;
        const auto blocks = (juce::int64) ((size + (size_t) blockAlign - 1) / (size_t) blockAlign);
        sink.grow (blocks * perBlock);
        std::vector<MsState> st ((size_t) channels);
        for (size_t at = 0; at + (size_t) header <= size && ! sink.full(); at += (size_t) blockAlign)
        {
            const auto* b = d + at;
            const auto avail = juce::jmin ((size_t) blockAlign, size - at);
            const auto start = sink.frames;
            for (int c = 0; c < channels; ++c)
            {
                auto& s = st[(size_t) c];
                const auto& co = coefs[(size_t) juce::jlimit (0, (int) coefs.size() - 1, (int) b[c])];
                s.c1 = co[0];
                s.c2 = co[1];
                s.delta = s16 (b + channels + 2 * c);
                s.s1 = s16 (b + 3 * channels + 2 * c);
                s.s2 = s16 (b + 5 * channels + 2 * c);
                sink.put (c, start, s.s2); // the older sample first
                sink.put (c, start + 1, s.s1);
            }
            // nibbles, high first, the channels interleaved
            juce::int64 n = 0;
            for (size_t p = (size_t) header; p < avail; ++p)
                for (int half = 0; half < 2; ++half, ++n)
                {
                    const int nibble = half == 0 ? (b[p] >> 4) : (b[p] & 0x0f);
                    const int c = (int) (n % channels);
                    sink.put (c, start + 2 + n / channels, st[(size_t) c].next (nibble));
                }
            sink.frames = juce::jmin (sink.maxFrames, start + 2 + n / channels);
        }
        return sink.frames > 0;
    }

    bool decodeMp3 (const std::uint8_t* d, size_t size, juce::AudioBuffer<float>& out, double& sampleRate, juce::int64 maxFrames, bool& truncated)
    {
       #if JUCE_USE_MP3AUDIOFORMAT
        juce::MP3AudioFormat mp3;
        std::unique_ptr<juce::AudioFormatReader> reader (mp3.createReaderFor (new juce::MemoryInputStream (d, size, true), true));
        if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
            return false;
        sampleRate = reader->sampleRate;
        truncated = reader->lengthInSamples > maxFrames;
        const auto len = (int) juce::jmin (reader->lengthInSamples, maxFrames);
        const int chans = juce::jlimit (1, 2, (int) reader->numChannels);
        out.setSize (chans, len);
        reader->read (&out, 0, len, 0, true, chans > 1);
        return true;
       #else
        juce::ignoreUnused (d, size, out, sampleRate, maxFrames, truncated);
        return false;
       #endif
    }
} // namespace

bool decodeCompressed (const void* data, size_t size, juce::AudioBuffer<float>& out, double& sampleRate, juce::int64 maxFrames, bool& truncated,
                       juce::String& error)
{
    const auto* bytes = static_cast<const std::uint8_t*> (data);
    truncated = false;
    if (size < 12 || std::memcmp (bytes, "RIFF", 4) != 0 || std::memcmp (bytes + 8, "WAVE", 4) != 0)
    {
        error = "not a WAV file";
        return false;
    }
    int tag = -1, channels = 0, blockAlign = 0;
    std::uint32_t rate = 0;
    std::vector<std::array<int, 2>> coefs;
    const std::uint8_t* pcm = nullptr;
    size_t pcmSize = 0;
    for (size_t at = 12; at + 8 <= size;)
    {
        const auto len = (size_t) u32 (bytes + at + 4);
        const auto* body = bytes + at + 8;
        const auto avail = juce::jmin (len, size - at - 8); // (a data chunk cut short: what is there)
        if (std::memcmp (bytes + at, "fmt ", 4) == 0 && avail >= 16)
        {
            tag = u16 (body);
            channels = u16 (body + 2);
            rate = u32 (body + 4);
            blockAlign = u16 (body + 12);
            const int extra = avail >= 18 ? u16 (body + 16) : 0;
            if (tag == tagExtensible && avail >= 40 && extra >= 22)
                tag = u16 (body + 24); // the sub-format GUID's first two bytes: the format tag
            if (tag == tagMsAdpcm && avail >= 22)
            {
                const int numCoef = u16 (body + 20);
                for (int k = 0; k < numCoef && (size_t) (22 + 4 * k + 4) <= avail; ++k)
                    coefs.push_back ({ s16 (body + 22 + 4 * k), s16 (body + 24 + 4 * k) });
                if (coefs.empty())
                    for (const auto& c : msDefaultCoefs)
                        coefs.push_back ({ c[0], c[1] });
            }
        }
        else if (std::memcmp (bytes + at, "data", 4) == 0)
        {
            pcm = body;
            pcmSize = avail;
        }
        at += 8 + len + (len & 1);
    }
    if (pcm == nullptr || tag < 0 || channels <= 0 || channels > 8 || rate == 0)
    {
        error = "broken WAV file";
        return false;
    }
    sampleRate = (double) rate;
    if (tag == tagMp3)
    {
        if (decodeMp3 (pcm, pcmSize, out, sampleRate, maxFrames, truncated))
            return true;
        error = "broken MP3 in WAV";
        return false;
    }

    out.setSize (channels, 0);
    Sink sink { out, maxFrames, 0, channels };
    bool ok = false;
    if (tag == tagMuLaw || tag == tagALaw)
        ok = decodeG711 (pcm, pcmSize, channels, tag == tagMuLaw, sink);
    else if (tag == tagImaAdpcm)
        ok = decodeIma (pcm, pcmSize, channels, blockAlign, sink);
    else if (tag == tagMsAdpcm)
        ok = decodeMs (pcm, pcmSize, channels, blockAlign, coefs, sink);
    else
    {
        error = "WAV encoding 0x" + juce::String::toHexString (tag) + " not supported";
        return false;
    }
    if (! ok)
    {
        error = "broken WAV file";
        return false;
    }
    truncated = sink.full();
    out.setSize (channels, (int) sink.frames, true, false, true);
    return true;
}

bool decodeCompressed (const juce::File& file, juce::AudioBuffer<float>& out, double& sampleRate, juce::int64 maxFrames, bool& truncated,
                       juce::String& error)
{
    if (file.getSize() > (juce::int64) 512 * 1024 * 1024)
    {
        error = "file too big";
        return false;
    }
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data))
    {
        error = "file not readable";
        return false;
    }
    return decodeCompressed (data.getData(), data.getSize(), out, sampleRate, maxFrames, truncated, error);
}
} // namespace wav
} // namespace daftchunk
