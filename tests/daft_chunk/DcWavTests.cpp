// DAFT CHUNK - the compressed WAVs JUCE's reader refuses (mu-law, A-law, IMA
// and MS ADPCM, MP3 inside a WAV): "Unknown format" on Windows (a user's WAV
// from Ableton). Fixtures made by ffmpeg from source_s16.wav (0.5 s, 44.1 kHz,
// stereo: 220 Hz + 3 kHz on the left, 1 kHz on the right).

#include "CompressedWav.h"
#include "SampleLoader.h"
#include <catch2/catch_test_macros.hpp>
#include <cmath>

using namespace daftchunk;

namespace
{
juce::File fixture (const char* name) { return juce::File (DC_FIXTURES).getChildFile (name); }

juce::AudioBuffer<float> readPcm (const juce::File& f)
{
    juce::WavAudioFormat wavFormat;
    std::unique_ptr<juce::AudioFormatReader> r (wavFormat.createReaderFor (f.createInputStream().release(), true));
    REQUIRE (r != nullptr);
    juce::AudioBuffer<float> b ((int) r->numChannels, (int) r->lengthInSamples);
    r->read (&b, 0, b.getNumSamples(), 0, true, true);
    return b;
}

/** Signal to error ratio (dB) of `got` against `ref` on a channel, `lag` samples late, over their common length (the first 2 ms skipped: ADPCM's start). */
double snr (const juce::AudioBuffer<float>& ref, const juce::AudioBuffer<float>& got, int channel, int lag = 0)
{
    const int n = juce::jmin (ref.getNumSamples(), got.getNumSamples() - lag);
    double s = 0.0, e = 0.0;
    for (int i = 100; i < n; ++i)
    {
        const double a = ref.getSample (channel, i), d = got.getSample (channel, i + lag) - a;
        s += a * a;
        e += d * d;
    }
    return 10.0 * std::log10 (s / juce::jmax (1.0e-20, e));
}

bool decode (const char* name, juce::AudioBuffer<float>& out, double& rate, bool& cut, juce::String& error, juce::int64 maxFrames = 1 << 30)
{
    return wav::decodeCompressed (fixture (name), out, rate, maxFrames, cut, error);
}
} // namespace

TEST_CASE ("DC W1 JUCE's own WAV reader refuses the compressed WAVs (why Windows said Unknown format)", "[dc][wav]")
{
    juce::WavAudioFormat wavFormat;
    for (const char* name : { "wav_mulaw.wav", "wav_alaw.wav", "wav_ima.wav", "wav_msadpcm.wav", "wav_mp3.wav" })
    {
        INFO (name);
        REQUIRE (fixture (name).existsAsFile());
        std::unique_ptr<juce::AudioFormatReader> r (wavFormat.createReaderFor (fixture (name).createInputStream().release(), true));
        CHECK (r == nullptr);
    }
}

TEST_CASE ("DC W2 mu-law, A-law, IMA and MS ADPCM decoded: the source's length, rate and channels, close to it", "[dc][wav]")
{
    const auto ref = readPcm (fixture ("source_s16.wav"));
    struct Case
    {
        const char* name;
        double minSnr;
    };
    // G.711: ~38 dB on a loud sine; 4-bit ADPCM: ~20-30 dB
    for (const auto& c : { Case { "wav_mulaw.wav", 30.0 }, Case { "wav_alaw.wav", 30.0 }, Case { "wav_ima.wav", 18.0 }, Case { "wav_msadpcm.wav", 18.0 } })
    {
        INFO (c.name);
        juce::AudioBuffer<float> out;
        double rate = 0.0;
        bool cut = true;
        juce::String error;
        REQUIRE (decode (c.name, out, rate, cut, error));
        CHECK (error.isEmpty());
        CHECK (juce::roundToInt (rate) == 44100);
        CHECK (out.getNumChannels() == 2);
        CHECK (! cut);
        // (ADPCM pads its last block: up to a block more)
        CHECK (out.getNumSamples() >= ref.getNumSamples());
        CHECK (out.getNumSamples() <= ref.getNumSamples() + 2048);
        for (int ch = 0; ch < 2; ++ch)
        {
            const double s = snr (ref, out, ch);
            INFO ("channel " << ch << ": " << s << " dB");
            CHECK (s > c.minSnr);
        }
    }
}

TEST_CASE ("DC W3 mono 22.05 kHz IMA ADPCM; MP3 inside a WAV", "[dc][wav]")
{
    juce::AudioBuffer<float> out;
    double rate = 0.0;
    bool cut = true;
    juce::String error;
    REQUIRE (decode ("wav_ima_mono22k.wav", out, rate, cut, error));
    CHECK (juce::roundToInt (rate) == 22050);
    CHECK (out.getNumChannels() == 1);
    CHECK (out.getNumSamples() >= 11025);
    // a 220 Hz sine at 0.5: its RMS
    CHECK (std::abs (out.getRMSLevel (0, 2000, 8000) - 0.5f / std::sqrt (2.0f)) < 0.02f);

    REQUIRE (decode ("wav_mp3.wav", out, rate, cut, error));
    CHECK (juce::roundToInt (rate) == 44100);
    CHECK (out.getNumChannels() == 2);
    CHECK (std::abs (out.getNumSamples() - 22050) < 3000); // (the encoder's padding)
    CHECK (out.getRMSLevel (1, 4000, 10000) > 0.2f); // the 1 kHz at 0.4 (RMS 0.28)
}

TEST_CASE ("DC W4 not decoded here: plain PCM (JUCE's job), garbage, a cut-off file; and the 60 s limit", "[dc][wav]")
{
    juce::AudioBuffer<float> out;
    double rate = 0.0;
    bool cut = false;
    juce::String error;
    CHECK (! decode ("source_s16.wav", out, rate, cut, error));
    CHECK (error.contains ("not supported"));

    const char junk[] = "this is not a wav file at all, just some text";
    CHECK (! wav::decodeCompressed (junk, sizeof (junk), out, rate, 1 << 30, cut, error));

    // a file cut in the middle of its data: what is there, no crash
    juce::MemoryBlock data;
    REQUIRE (fixture ("wav_msadpcm.wav").loadFileAsData (data));
    for (size_t keep : { (size_t) 60, (size_t) 100, data.getSize() / 2, data.getSize() - 7 })
    {
        INFO ("kept " << keep << " bytes");
        juce::AudioBuffer<float> part;
        const bool ok = wav::decodeCompressed (data.getData(), keep, part, rate, 1 << 30, cut, error);
        if (ok)
            CHECK (part.getNumSamples() < 23000);
    }

    // the frame limit (Daft Chunk keeps 60 s): stops there, says it was cut
    REQUIRE (decode ("wav_ima.wav", out, rate, cut, error, 1000));
    CHECK (out.getNumSamples() == 1000);
    CHECK (cut);
}

TEST_CASE ("DC W5 Daft Chunk loads them (decodeFile)", "[dc][wav]")
{
    for (const char* name : { "wav_mulaw.wav", "wav_alaw.wav", "wav_ima.wav", "wav_msadpcm.wav", "wav_mp3.wav" })
    {
        INFO (name);
        juce::String error;
        const auto s = decodeFile (fixture (name), error);
        REQUIRE (s != nullptr);
        CHECK (error.isEmpty());
        CHECK (juce::roundToInt (s->sampleRate) == 44100);
        CHECK (s->audio.getNumChannels() == 2);
        CHECK (s->audio.getNumSamples() > 20000);
        CHECK (s->name == fixture (name).getFileNameWithoutExtension());
    }
}

TEST_CASE ("diag: a compressed WAV against a reference decoding (GK_DC_WAV, GK_DC_REF: 16-bit PCM WAV, e.g. ffmpeg's)", "[.dcwavref]")
{
    const auto in = juce::SystemStats::getEnvironmentVariable ("GK_DC_WAV", {}), refPath = juce::SystemStats::getEnvironmentVariable ("GK_DC_REF", {});
    REQUIRE (in.isNotEmpty());
    REQUIRE (refPath.isNotEmpty());
    juce::AudioBuffer<float> out;
    double rate = 0.0;
    bool cut = false;
    juce::String error;
    REQUIRE (wav::decodeCompressed (juce::File (in), out, rate, 1 << 30, cut, error));
    const auto ref = readPcm (juce::File (refPath));
    int worst = 0, n = juce::jmin (ref.getNumSamples(), out.getNumSamples());
    for (int c = 0; c < juce::jmin (ref.getNumChannels(), out.getNumChannels()); ++c)
        for (int i = 0; i < n; ++i)
            worst = juce::jmax (worst, std::abs (juce::roundToInt (32768.0f * (out.getSample (c, i) - ref.getSample (c, i)))));
    WARN (in << ": " << out.getNumSamples() << " frames (reference " << ref.getNumSamples() << "), worst difference " << worst << " LSB");
}
