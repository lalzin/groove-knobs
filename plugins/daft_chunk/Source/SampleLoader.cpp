#include "SampleLoader.h"
#include "CompressedWav.h"
#include <groove_core/groove_core.h>
#include <juce_cryptography/juce_cryptography.h>

namespace daftchunk
{
namespace
{
    juce::AudioFormatManager& formats()
    {
        static juce::AudioFormatManager m;
        static const bool registered = [] { m.registerBasicFormats(); return true; }(); // WAV, AIFF, FLAC, Ogg, MP3 (JUCE_USE_MP3AUDIOFORMAT), CoreAudio on macOS
        juce::ignoreUnused (registered);
        return m;
    }
    std::mutex formatsLock; // AudioFormatManager::createReaderFor is not documented thread-safe
} // namespace

juce::File& sampleLibraryOverride()
{
    static juce::File f;
    return f;
}

juce::File sampleLibrary()
{
    auto d = sampleLibraryOverride() != juce::File() ? sampleLibraryOverride()
                                                     : juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Daft Chunk").getChildFile ("Samples");
    d.createDirectory();
    return d;
}

juce::String contentHash (const juce::File& file)
{
    return juce::SHA256 (file).toHexString().substring (0, 16);
}

namespace
{
    /** The copy of `file` in the library (made if not there yet); empty if none can be. */
    constexpr juce::int64 maxKept = (juce::int64) 300 * 1024 * 1024; // (a longer file: only its path, as before)

    juce::String keepCopy (const juce::File& file, const juce::String& hash)
    {
        const auto library = sampleLibrary();
        if (file.isAChildOf (library))
            return file.getFullPathName(); // already one of ours
        if (hash.isEmpty() || file.getSize() > maxKept)
            return {};
        auto name = juce::File::createLegalFileName (file.getFileNameWithoutExtension()).substring (0, 60).trim();
        const auto copy = library.getChildFile ((name.isEmpty() ? juce::String ("sample") : name) + "_" + hash + file.getFileExtension().toLowerCase());
        if (copy.existsAsFile() && copy.getSize() == file.getSize())
            return copy.getFullPathName();
        // written beside, then renamed: never a half-copied file under the final name
        const auto temp = copy.getSiblingFile (copy.getFileName() + ".part");
        if (! file.copyFileTo (temp) || ! temp.moveFileTo (copy))
        {
            temp.deleteFile();
            return {};
        }
        return copy.getFullPathName();
    }
} // namespace

juce::String acceptedExtensions() { return "*.wav;*.wave;*.aif;*.aiff;*.flac;*.mp3"; }

bool isAcceptedFile (const juce::String& path)
{
    const auto ext = juce::File (path).getFileExtension().toLowerCase();
    return ext == ".wav" || ext == ".wave" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3";
}

std::unique_ptr<LoadedSample> decodeFile (const juce::File& file, juce::String& error, const std::atomic<bool>* cancel)
{
    std::unique_ptr<juce::AudioFormatReader> reader;
    {
        const std::lock_guard<std::mutex> g (formatsLock);
        reader.reset (formats().createReaderFor (file));
    }
    if (reader == nullptr)
    {
        if (! file.existsAsFile())
        {
            error = gk::tr ("Fichier introuvable : ", "File not found: ") + file.getFileName();
            return nullptr;
        }
        // a compressed WAV (mu-law, A-law, ADPCM, MP3 inside): JUCE's reader
        // refuses it, and Windows has nothing else (macOS: Core Audio)
        auto s = std::make_unique<LoadedSample>();
        juce::String why;
        juce::AudioBuffer<float> decoded;
        double rate = 0.0;
        bool cut = false;
        if (! wav::decodeCompressed (file, decoded, rate, (juce::int64) (Analysis::maxSeconds * 192000.0), cut, why) || decoded.getNumSamples() <= 0)
        {
            error = gk::tr ("Format inconnu : ", "Unknown format: ") + file.getFileName();
            return nullptr;
        }
        if (cancel != nullptr && cancel->load())
            return nullptr;
        const auto maxLen = (int) (Analysis::maxSeconds * rate);
        s->truncated = cut || decoded.getNumSamples() > maxLen;
        const int len = juce::jmin (decoded.getNumSamples(), maxLen), chans = juce::jlimit (1, 2, decoded.getNumChannels());
        s->audio.setSize (chans, len);
        for (int c = 0; c < chans; ++c)
            s->audio.copyFrom (c, 0, decoded, c, 0, len);
        s->sampleRate = rate;
        s->name = file.getFileNameWithoutExtension();
        s->path = file.getFullPathName();
        return s;
    }
    if (reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
    {
        error = gk::tr ("Fichier vide : ", "Empty file: ") + file.getFileName();
        return nullptr;
    }
    auto s = std::make_unique<LoadedSample>();
    s->sampleRate = reader->sampleRate;
    s->name = file.getFileNameWithoutExtension();
    s->path = file.getFullPathName();
    const auto maxLen = (juce::int64) (Analysis::maxSeconds * reader->sampleRate);
    s->truncated = reader->lengthInSamples > maxLen;
    const auto len = (int) std::min (reader->lengthInSamples, maxLen);
    const int chans = juce::jlimit (1, 2, (int) reader->numChannels);
    s->audio.setSize (chans, len);
    // in chunks of 1 s, so a cancel is quick
    const int chunk = (int) reader->sampleRate;
    for (int pos = 0; pos < len; pos += chunk)
    {
        if (cancel != nullptr && cancel->load())
            return nullptr;
        reader->read (&s->audio, pos, std::min (chunk, len - pos), pos, true, chans > 1);
    }
    return s;
}

SampleLoader::SampleLoader() : juce::Thread ("Daft Chunk analysis")
{
    done.signal(); // idle
    startThread (juce::Thread::Priority::low);
}

SampleLoader::~SampleLoader()
{
    cancel = true;
    signalThreadShouldExit();
    wake.signal();
    stopThread (5000);
}

void SampleLoader::load (const juce::File& file, const juce::String& displayName)
{
    auto r = std::make_unique<Request>();
    r->file = file;
    r->name = displayName;
    const std::lock_guard<std::mutex> g (lock);
    pending = std::move (r);
    cancel = true;
    busy = true;
    progress = 0.0f;
    done.reset();
    wake.signal();
}

void SampleLoader::load (juce::AudioBuffer<float> audio, double sampleRate, const juce::String& name)
{
    auto r = std::make_unique<Request>();
    r->audio = std::move (audio);
    r->sampleRate = sampleRate;
    r->name = name;
    const std::lock_guard<std::mutex> g (lock);
    pending = std::move (r);
    cancel = true;
    busy = true;
    progress = 0.0f;
    done.reset();
    wake.signal();
}

std::unique_ptr<LoadedSample> SampleLoader::takeResult (juce::String& error)
{
    const std::lock_guard<std::mutex> g (lock);
    if (! hasResult)
        return nullptr;
    hasResult = false;
    error = lastError;
    return std::move (result);
}

void SampleLoader::waitUntilDone()
{
    done.wait (-1);
}

void SampleLoader::cancelAll()
{
    const std::lock_guard<std::mutex> g (lock);
    pending = nullptr;
    cancel = true; // (the job running stops, and its result is dropped: see run)
    result = nullptr;
    hasResult = false;
    lastError = {};
}

void SampleLoader::run()
{
    while (! threadShouldExit())
    {
        wake.wait (-1);
        for (;;)
        {
            std::unique_ptr<Request> r;
            {
                const std::lock_guard<std::mutex> g (lock);
                r = std::move (pending);
                if (r == nullptr)
                {
                    busy = false;
                    done.signal();
                    break;
                }
                cancel = false;
            }
            if (threadShouldExit())
                return;

            juce::String error;
            std::unique_ptr<LoadedSample> s;
            if (r->file != juce::File())
            {
                s = decodeFile (r->file, error, &cancel);
                if (s != nullptr && ! cancel.load())
                {
                    // its content, and Daft Chunk's own copy (what a session reloads)
                    s->hash = r->file.getSize() <= maxKept ? contentHash (r->file) : juce::String();
                    s->keptPath = keepCopy (r->file, s->hash);
                    if (r->name.isNotEmpty())
                        s->name = r->name;
                }
            }
            else
            {
                s = std::make_unique<LoadedSample>();
                s->sampleRate = r->sampleRate;
                s->name = r->name;
                const auto maxLen = (int) (Analysis::maxSeconds * r->sampleRate);
                s->truncated = r->audio.getNumSamples() > maxLen;
                const int len = std::min (r->audio.getNumSamples(), maxLen), chans = juce::jlimit (1, 2, r->audio.getNumChannels());
                s->audio.setSize (chans, len);
                for (int c = 0; c < chans; ++c)
                    s->audio.copyFrom (c, 0, r->audio, c, 0, len);
            }
            if (s != nullptr && ! cancel.load())
            {
                s->analysis = analyse (s->audio.getArrayOfReadPointers(), s->audio.getNumChannels(), s->audio.getNumSamples(), s->sampleRate, &progress, &cancel);
                if (s->analysis.numSamples == 0)
                {
                    if (! cancel.load())
                        error = gk::tr ("Sample vide", "Empty sample");
                    s.reset();
                }
            }
            const std::lock_guard<std::mutex> g (lock);
            if (cancel.load())
                continue; // replaced by a newer request (pending), or cancelAll(): drop this one
            result = std::move (s);
            lastError = result == nullptr ? (error.isEmpty() ? juce::String ("Cancelled") : error) : juce::String();
            hasResult = true;
        }
    }
}
} // namespace daftchunk
