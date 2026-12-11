#include "SoundBank.h"
#include <HandsUpSounds.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

namespace hu::sounds
{
namespace
{
    const Info infos[count + 1] = {
        { "Classic Snare", snare, "classic_snare.flac" }, { "Tight Snare", snare, "tight_snare.flac" },
        { "Huge Snare", snare, "huge_snare.flac" },       { "Disco Snare", snare, "disco_snare.flac" },
        { "Snappy Snare", snare, "snapy_snare.flac" },    { "Rim Snare", snare, "rim_snare.flac" },
        { "Lo-Fi Snare", snare, "lofi_snare.flac" },      { "Noise Snare", snare, "noise_snare.flac" },
        { "Classic Clap", clap, "classic_clap.flac" },    { "Tight Clap", clap, "tight_clap.flac" },
        { "Reverb Clap", clap, "reverb_clap.flac" },      { "Finger Clap", clap, "finger_clap.flac" },
        { "Group Clap", clap, "group_clap.flac" },        { "Low Clap", clap, "low_clap.flac" },
        { "Snap Clap", clap, "snap_clap.flac" },          { "909 Tom", tom, "909_tom.flac" },
        { "High Tom", tom, "hightlitle_tom.flac" },       { "Real Tom", tom, "real_tom.flac" },
        { "Big Tom", tom, "big_tom.flac" },               { "Real Big Tom", tom, "real_big_tom.flac" },
        { "Low Tom", tom, "low_tom.flac" },               { "Lo-Fi Tom", tom, "lofi_tom.flac" },
        { "Tom Break", tom, "tom_break.flac" },           { "Clap Tom", tom, "clap_tom.flac" },
        { "Crash", fx, "classic_crash.flac" },            { "Kick Blow", fx, "kick_blow.flac" },
        { "User Sample", fx, "" },
    };
    constexpr int crashSound = 24, kickSound = 25;

    struct Decoded
    {
        std::vector<float> samples;
        double rate = 48000.0;
    };

    /** The file as it is (decoded once, kept). */
    const Decoded& decoded (int index)
    {
        static std::mutex lock;
        static std::map<int, Decoded> cache;
        const std::lock_guard<std::mutex> g (lock);
        if (auto it = cache.find (index); it != cache.end())
            return it->second;
        auto& d = cache[index];
        const juce::String file (infos[index].file);
        for (int r = 0; r < HUSounds::namedResourceListSize; ++r)
        {
            const char* name = HUSounds::namedResourceList[r];
            if (file != HUSounds::getNamedResourceOriginalFilename (name))
                continue;
            int size = 0;
            const char* data = HUSounds::getNamedResource (name, size);
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatReader> reader (flac.createReaderFor (new juce::MemoryInputStream (data, (size_t) size, false), true));
            if (reader == nullptr)
                break;
            const int n = (int) reader->lengthInSamples;
            juce::AudioBuffer<float> b ((int) reader->numChannels, n);
            reader->read (&b, 0, n, 0, true, true);
            d.rate = reader->sampleRate;
            d.samples.assign ((size_t) n, 0.0f);
            for (int ch = 0; ch < b.getNumChannels(); ++ch)
                for (int i = 0; i < n; ++i)
                    d.samples[(size_t) i] += b.getSample (ch, i) / (float) b.getNumChannels();
            break;
        }
        jassert (! d.samples.empty());
        return d;
    }

    void normalise (std::vector<float>& v, float peak = 0.89f)
    {
        float m = 0.0f;
        for (auto x : v)
            m = std::max (m, std::abs (x));
        if (m > 0.0f)
            for (auto& x : v)
                x *= peak / m;
        // last 10 ms faded (no click at the end)
        const size_t n = v.size(), f = std::min<size_t> (n, 480);
        for (size_t i = 0; i < f; ++i)
            v[n - 1 - i] *= (float) i / (float) f;
    }

    /** Sound `index` at `sr`, normalised to `peak`. */
    std::vector<float> atRate (int index, double sr, float peak)
    {
        const auto& d = decoded (index);
        std::vector<float> out;
        if (d.samples.empty())
            return out;
        if (std::abs (sr - d.rate) < 0.5)
            out = d.samples;
        else
        {
            const double ratio = d.rate / sr;
            const int n = (int) std::floor ((double) d.samples.size() / ratio);
            out.assign ((size_t) n, 0.0f);
            // (padded: the interpolator reads a little past the end)
            std::vector<float> in (d.samples);
            in.resize (in.size() + 64, 0.0f);
            juce::WindowedSincInterpolator interp;
            interp.process (ratio, in.data(), out.data(), n);
        }
        normalise (out, peak);
        return out;
    }
} // namespace

const Info& info (int index) noexcept { return infos[std::clamp (index, 0, count)]; }

std::vector<float> render (int index, double sr)
{
    return atRate (std::clamp (index, 0, count - 1), sr, 0.89f);
}

std::vector<float> renderImpact (int impact, double sr)
{
    switch (impact)
    {
        case impactCrash: return atRate (crashSound, sr, 0.7f);
        case impactKick: return atRate (kickSound, sr, 0.85f);
        case impactReverse:
        {
            // the crash backwards: it swells and stops dead on the drop (its last sample)
            auto out = atRate (crashSound, sr, 0.6f);
            std::reverse (out.begin(), out.end());
            // (the fade-out of `normalise` is now the fade-in; a 1 ms end, no click)
            const size_t n = out.size(), f = std::min<size_t> (n, (size_t) (0.001 * sr));
            for (size_t i = 0; i < f; ++i)
                out[n - 1 - i] *= (float) i / (float) f;
            return out;
        }
        default:
            return {};
    }
}
} // namespace hu::sounds
