#include "PewBounce.h"

namespace pp::bounce
{
namespace
{
    juce::String clean (const juce::String& s)
    {
        auto t = juce::File::createLegalFileName (s).replaceCharacters (" ", "_");
        return t.isEmpty() ? juce::String ("hit") : t.substring (0, 40);
    }

    bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sampleRate)
    {
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (f);
        if (static_cast<juce::FileOutputStream*> (stream.get())->failedToOpen())
            return false;
        juce::WavAudioFormat wav;
        auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                                  .withSampleRate (sampleRate)
                                                  .withNumChannels (b.getNumChannels())
                                                  .withBitsPerSample (32)
                                                  .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
        return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }

    double tempoOf (PewPewProcessor& live)
    {
        const double bpm = (double) live.getFeatures().bpm.load();
        return bpm > 1.0 ? bpm : 120.0;
    }

    double rateOf (PewPewProcessor& live)
    {
        const double sr = live.getSampleRate();
        return sr > 1000.0 ? sr : 48000.0;
    }
} // namespace

juce::File defaultFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Pew Pew");
}

Hit lastHit (PewPewProcessor& live)
{
    const auto& t = live.getPewDsp().getTelemetry();
    Hit h;
    const int note = t.lastNote.load();
    if (note >= 0 && note < 128)
    {
        h.note = note;
        h.velocity = juce::jlimit (0.01f, 1.0f, t.lastNoteVelocity.load());
    }
    return h;
}

juce::AudioBuffer<float> renderHit (PewPewProcessor& live, const Hit& hit, double sampleRate, double maxSeconds)
{
    // An offline copy with the live plugin's settings
    juce::MemoryBlock state;
    live.getStateInformation (state);
    PewPewProcessor p;
    p.setStateInformation (state.getData(), (int) state.getSize());
    if (p.getBypassParameterObject().get())
        p.getBypassParameterObject().setValueNotifyingHost (0.0f);
    juce::AudioProcessor::BusesLayout layout;
    layout.outputBuses.add (juce::AudioChannelSet::stereo());
    if (! p.setBusesLayout (layout))
        return {};
    p.setNonRealtime (true);
    constexpr int block = 512;
    p.prepareToPlay (sampleRate, block);
    p.snapToTargets();

    gk::OfflinePlayHead head; // (the echo is in time with the host's tempo)
    head.bpm = tempoOf (live);
    head.sampleRate = sampleRate;
    head.playing = true;
    p.setPlayHead (&head);

    const int maxLength = (int) (maxSeconds * sampleRate);
    const int quietNeeded = (int) (0.25 * sampleRate);
    juce::AudioBuffer<float> out (2, maxLength);
    out.clear();
    juce::MidiBuffer midi;
    int quietRun = 0, lastSound = 0, pos = 0;
    for (; pos < maxLength; pos += block)
    {
        const int n = juce::jmin (block, maxLength - pos);
        midi.clear();
        if (pos == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, juce::jlimit (0, 127, hit.note), juce::jlimit (0.0f, 1.0f, hit.velocity)), 0);
        head.samplePosition = pos;
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
        p.processBlock (view, midi);
        for (int i = 0; i < n; ++i)
            if (std::abs (view.getSample (0, i)) > 3.0e-5f || std::abs (view.getSample (1, i)) > 3.0e-5f) // -90 dB
            {
                lastSound = pos + i + 1;
                quietRun = -i - 1;
            }
        quietRun += n;
        const bool voicesDone = p.getPewDsp().getTelemetry().activeVoices.load() == 0;
        if (pos > 0 && voicesDone && quietRun >= quietNeeded)
        {
            pos += n;
            break;
        }
    }
    p.setPlayHead (nullptr);
    p.releaseResources();

    // Trimmed after the last sound, with a short fade (no cut)
    const int fade = (int) (0.005 * sampleRate);
    const int length = juce::jlimit (1, maxLength, lastSound + fade);
    juce::AudioBuffer<float> result (2, length);
    for (int ch = 0; ch < 2; ++ch)
        result.copyFrom (ch, 0, out, ch, 0, length);
    result.applyGainRamp (juce::jmax (0, length - fade), juce::jmin (fade, length), 1.0f, 0.0f);
    return result;
}

juce::String fileNameFor (PewPewProcessor& live, const Hit& hit)
{
    const auto preset = clean (live.getConfig().presets[live.getPresetParameter().getIndex()].name);
    const auto note = juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, hit.note), true, true, 3).replaceCharacter ('#', 's');
    return "PewPew_" + preset + "_" + note + "_v" + juce::String (juce::roundToInt (juce::jlimit (0.0f, 1.0f, hit.velocity) * 127.0f));
}

juce::File writeHit (PewPewProcessor& live, const juce::File& folder, const Hit& hit)
{
    const double sr = rateOf (live);
    // What the file is made of: the settings, the hit, the tempo and the rate
    juce::MemoryBlock state;
    live.getStateInformation (state);
    juce::String settings;
    if (auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize()))
    {
        xml->removeAttribute ("editorScale");
        settings = xml->toString (juce::XmlElement::TextFormat().singleLine().withoutHeader());
    }
    const auto key = juce::String (settings.hashCode64()) + "|" + juce::String (hit.note) + "|" + juce::String (hit.velocity, 4) + "|"
                     + juce::String (tempoOf (live), 3) + "|" + juce::String (sr) + "|" + folder.getFullPathName();
    if (live.lastHitFile.key == key && live.lastHitFile.file.existsAsFile())
        return live.lastHitFile.file;

    const auto audio = renderHit (live, hit, sr);
    if (audio.getNumSamples() <= 1)
        return {};
    if (folder.createDirectory().failed())
        return {};
    const auto file = folder.getChildFile (fileNameFor (live, hit) + ".wav").getNonexistentSibling (false);
    if (! writeWav (file, audio, sr))
    {
        file.deleteFile();
        return {};
    }
    live.lastHitFile = { key, file };
    return file;
}
} // namespace pp::bounce
