#include "BackwashBounce.h"

namespace bw::bounce
{
namespace
{
    /** Beats per bar in quarter notes -> a time signature: 4 -> 4/4, 3 -> 3/4,
        1.5 -> 3/8, 3.5 -> 7/8, 1.75 -> 7/16, 0.625 -> 5/32. */
    juce::AudioPlayHead::TimeSignature timeSignatureFor (double beatsPerBar)
    {
        for (int denominator : { 4, 8, 16, 32 })
        {
            const double numerator = beatsPerBar * denominator / 4.0;
            if (std::abs (numerator - std::round (numerator)) < 1.0e-6)
                return { juce::jmax (1, juce::roundToInt (numerator)), denominator };
        }
        return { juce::jmax (1, juce::roundToInt (beatsPerBar * 8.0)), 32 };
    }

    /** The host transport, as the offline render sees it: playing from 0 at a
        fixed tempo and time signature. */
    class BouncePlayHead final : public juce::AudioPlayHead
    {
    public:
        double bpm = 120.0, sampleRate = 48000.0, beatsPerBar = 4.0;
        juce::int64 samplePosition = 0;

        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (bpm);
            info.setIsPlaying (true);
            info.setTimeInSamples (samplePosition);
            info.setTimeInSeconds ((double) samplePosition / sampleRate);
            info.setPpqPosition ((double) samplePosition / sampleRate * bpm / 60.0);
            info.setTimeSignature (timeSignatureFor (beatsPerBar));
            info.setPpqPositionOfLastBarStart (std::floor (*info.getPpqPosition() / beatsPerBar) * beatsPerBar);
            return info;
        }
    };

    juce::String clean (const juce::String& s)
    {
        auto t = juce::File::createLegalFileName (s).replaceCharacters (" ", "_");
        return t.isEmpty() ? juce::String ("sound") : t.substring (0, 40);
    }

    juce::String tempoText (double bpm)
    {
        const bool whole = std::abs (bpm - std::round (bpm)) < 0.005;
        return whole ? juce::String (juce::roundToInt (bpm)) : juce::String (bpm, 2).replaceCharacter ('.', '_');
    }

    bool writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double sampleRate)
    {
        f.deleteFile();
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (f);
        if (static_cast<juce::FileOutputStream*> (stream.get())->failedToOpen())
            return false;
        juce::WavAudioFormat wav;
        // 32-bit float: the swells may go over 0 dBFS, nothing is clipped
        auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                                  .withSampleRate (sampleRate)
                                                  .withNumChannels (b.getNumChannels())
                                                  .withBitsPerSample (32)
                                                  .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
        return w != nullptr && w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
} // namespace

juce::File defaultFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Backwash");
}

Request requestFrom (BackwashProcessor& live)
{
    Request r;
    live.getStateInformation (r.state);
    const double bpm = (double) live.getFeatures().bpm.load();
    r.bpm = bpm > 1.0 ? bpm : 120.0;
    const double bpb = live.getBackwashDsp().getBeatsPerBar();
    r.beatsPerBar = bpb > 0.0 ? bpb : 4.0;
    return r;
}

std::unique_ptr<BackwashProcessor> makeRenderer (const Request& request)
{
    auto p = std::make_unique<BackwashProcessor>();
    // The state without the LIVE memory, in the 2 s mode (exact on any sound)
    if (auto xml = juce::AudioProcessor::getXmlFromBinary (request.state.getData(), (int) request.state.getSize()))
    {
        xml->removeAttribute ("liveMemory");
        xml->deleteAllChildElementsWithTagName ("studio"); // (the renderer needs no take)
        xml->removeAttribute ("page"); // (STUDIO page: the live plug-in mutes its swells, the renderer must not)
        xml->setAttribute ("live", 0);
        xml->setAttribute ("lock", 0);
        xml->setAttribute ("bypass", 0);
        juce::MemoryBlock block;
        juce::AudioProcessor::copyXmlToBinary (*xml, block);
        p->setStateInformation (block.getData(), (int) block.getSize());
    }
    auto set = [] (juce::AudioParameterBool& b, bool on)
    {
        if (b.get() != on)
            b.setValueNotifyingHost (on ? 1.0f : 0.0f);
    };
    set (p->getLiveParameter(), false);
    set (p->getLockParameter(), false);
    set (p->getBypassParameterObject(), false);

    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::stereo());
    layout.outputBuses.add (juce::AudioChannelSet::stereo());
    p->setBusesLayout (layout);
    p->setNonRealtime (true);
    p->getBackwashDsp().setOfflineRenderer (true); // (no builder thread)
    return p;
}

juce::AudioBuffer<float> renderBuffer (BackwashProcessor& renderer, const Request& request, const juce::AudioBuffer<float>& input,
                                       double sampleRate, int& preRollBars, const std::function<bool (float)>& progress)
{
    constexpr int block = 512;
    renderer.prepareToPlay (sampleRate, block);
    const int latency = renderer.getLatencySamples();

    const double samplesPerBeat = sampleRate * 60.0 / request.bpm;
    const double barSamples = samplesPerBeat * request.beatsPerBar;
    // Room for the swell of a hit at the very start: the lookahead (the
    // longest swell possible), in whole bars
    const int maxBars = juce::jmax (1, (int) std::ceil (BackwashDsp::lookaheadSeconds * sampleRate / barSamples - 1.0e-9));
    const int pre = (int) std::llround (maxBars * barSamples);
    const int n = input.getNumSamples();
    const int total = pre + n + latency;

    juce::AudioBuffer<float> work (2, total);
    work.clear();
    for (int ch = 0; ch < 2; ++ch)
        work.copyFrom (ch, pre, input, juce::jmin (ch, input.getNumChannels() - 1), 0, n);

    BouncePlayHead head;
    head.bpm = request.bpm;
    head.sampleRate = sampleRate;
    head.beatsPerBar = request.beatsPerBar;
    renderer.setPlayHead (&head);
    juce::MidiBuffer midi;
    bool cancelled = false;
    for (int pos = 0; pos < total; pos += block)
    {
        const int len = juce::jmin (block, total - pos);
        head.samplePosition = pos;
        juce::AudioBuffer<float> view (work.getArrayOfWritePointers(), 2, pos, len);
        renderer.processBlock (view, midi);
        if (progress && ! progress ((float) (pos + len) / (float) total))
        {
            cancelled = true;
            break;
        }
    }
    renderer.setPlayHead (nullptr);
    renderer.releaseResources();
    if (cancelled)
        return {};

    // The output, latency removed: [pre bars of room][the file]. Keep the
    // bars that hold a swell (whole bars, so the result stays on the grid).
    int first = pre;
    for (int i = 0; i < pre && first == pre; ++i)
        for (int ch = 0; ch < 2; ++ch)
            if (std::abs (work.getSample (ch, latency + i)) > 1.0e-4f) // -80 dB
            {
                first = i;
                break;
            }
    const int emptyBars = juce::jlimit (0, maxBars, (int) std::floor ((double) first / barSamples + 1.0e-9));
    preRollBars = maxBars - emptyBars;
    const int start = pre - (int) std::llround (preRollBars * barSamples);

    juce::AudioBuffer<float> out (2, pre - start + n);
    for (int ch = 0; ch < 2; ++ch)
        out.copyFrom (ch, 0, work, ch, latency + start, out.getNumSamples());
    return out;
}

juce::AudioBuffer<float> renderLoop (BackwashProcessor& renderer, const Request& request, const std::vector<float>& memory,
                                     double cycleBeats, double sampleRate)
{
    const int len = (int) memory.size();
    if (len <= 0 || cycleBeats <= 0.0)
        return {};
    // The tempo the memory was recorded at: one cycle is exactly `len` samples
    Request r = request;
    r.bpm = cycleBeats * 60.0 * sampleRate / (double) len;
    // The cycle kept, with enough cycles before it for its longest swell (2 s)
    // and one after it: the swell at the end of the bar leads to the next bar's
    // first beat
    const int cycles = (int) std::ceil (BackwashDsp::lookaheadSeconds * sampleRate / (double) len - 1.0e-9) + 2;
    juce::AudioBuffer<float> in (1, cycles * len);
    for (int c = 0; c < cycles; ++c)
        in.copyFrom (0, c * len, memory.data(), len);
    int bars = 0;
    // The engine gives the swells alone: a hot loop (over 0 dBFS) would
    // otherwise reach the output's safety clip with its dry, and the clipped
    // dry, taken away again, would leave ghost transients in the file. Under
    // the knob's first 3 % the processor still mixes some dry in (its
    // transparency zone): that part is known and taken away exactly.
    renderer.getBackwashDsp().setWetOnly (true);
    const auto out = renderBuffer (renderer, r, in, sampleRate, bars);
    renderer.getBackwashDsp().setWetOnly (false);
    if (out.getNumSamples() < 2 * len)
        return {};
    const auto& amount = renderer.getAmountParameter();
    const float macro = renderer.macroFor (amount.getValue());
    const float dryLeft = 1.0f - gk::macro::transparencyWeight (std::abs (macro), renderer.getConfig().transparencyZone);
    const int last = out.getNumSamples() - 2 * len; // the next-to-last cycle (the output ends with the input)
    juce::AudioBuffer<float> wet (2, len);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < len; ++i)
            wet.setSample (ch, i, dryLeft > 0.0f ? out.getSample (ch, last + i) - dryLeft * memory[(size_t) i] : out.getSample (ch, last + i));
    return wet;
}

studio::Render renderTake (BackwashProcessor& renderer, const Request& request, const studio::Take& take, studio::Span selection, bool original)
{
    studio::Render r;
    r.sampleRate = take.sampleRate;
    r.bpm = take.bpm;
    r.mode = "Swell";
    const int total = take.audio.getNumSamples();
    const studio::Span sel { juce::jlimit (0, total, selection.start), juce::jlimit (0, total, selection.end) };
    if (take.isEmpty() || sel.isEmpty())
        return r;
    Request q = request;
    q.bpm = take.bpm;
    q.beatsPerBar = take.beatsPerBar;
    const double bar = take.samplesPerBar();
    // the selection where it was in its bar, nothing else (the swell of that word only)
    const int base = (int) std::llround (std::floor ((sel.start + 1.0) / bar) * bar);
    const int n = sel.end - base, at = juce::jmax (0, sel.start - base);
    juce::AudioBuffer<float> in (2, n);
    in.clear();
    for (int ch = 0; ch < 2; ++ch)
        in.copyFrom (ch, at, take.audio, juce::jmin (ch, take.audio.getNumChannels() - 1), sel.start, sel.end - sel.start);

    // the swells alone (as renderLoop), the dry taken away exactly under the knob's transparency zone
    renderer.getBackwashDsp().setWetOnly (true);
    int preBars = 0;
    auto out = renderBuffer (renderer, q, in, take.sampleRate, preBars);
    renderer.getBackwashDsp().setWetOnly (false);
    if (out.getNumSamples() < n)
        return r;
    const int pre = out.getNumSamples() - n;
    const float macro = renderer.macroFor (renderer.getAmountParameter().getValue());
    const float dryLeft = 1.0f - gk::macro::transparencyWeight (std::abs (macro), renderer.getConfig().transparencyZone);
    const float dryGain = (original ? 1.0f : 0.0f) - dryLeft;
    for (int ch = 0; ch < 2; ++ch)
        out.addFrom (ch, pre, in, ch, 0, n, dryGain);

    r.downbeat = pre;
    r.bars = juce::jmax (1, (int) std::ceil (((double) out.getNumSamples() - 4.0) / bar));
    r.audio.setSize (2, (int) std::llround (r.bars * bar));
    r.audio.clear();
    for (int ch = 0; ch < 2; ++ch)
        r.audio.copyFrom (ch, 0, out, ch, 0, juce::jmin (out.getNumSamples(), r.audio.getNumSamples()));
    return r;
}

int barsFor (const Options& options, double cycleBeats, double beatsPerBar) noexcept
{
    const double cycleBars = cycleBeats / juce::jmax (0.25, beatsPerBar);
    const int wanted = juce::jmax (1, options.bars);
    if (cycleBars <= 1.0 + 1.0e-6)
        return wanted; // (a cycle of a bar, or of half a bar at very slow tempos: repeated)
    // a two-bar cycle (HITS 1 / 2 BARS): whole cycles
    const int perCycle = juce::jmax (1, juce::roundToInt (cycleBars));
    return juce::jmax (perCycle, (wanted + perCycle - 1) / perCycle * perCycle);
}

juce::String fileNameFor (BackwashProcessor& p, double bpm, int bars, bool withDry)
{
    static const char* hits[] { "all", "1234", "beat1", "2and4", "last", "1of2bars" };
    static const char* swell[] { "preset", "quarterbeat", "halfbeat", "1beat", "2beats", "1bar" };
    const auto preset = clean (p.getConfig().presets[p.getPresetParameter().getIndex()].name);
    auto name = "Backwash_" + preset + "_" + tempoText (bpm) + "bpm_" + juce::String (bars) + (bars == 1 ? "bar" : "bars");
    name << "_hits-" << hits[juce::jlimit (0, 5, p.getHitsParameter().getIndex())];
    name << "_swell-" << swell[juce::jlimit (0, 5, p.getSwellLengthParameter().getIndex())];
    if (p.getLongParameter().get())
        name << "_long";
    if (p.getShimmerParameter().get())
        name << "_shimmer";
    if (withDry)
        name << "_dry";
    return name;
}

namespace
{
    /** What a WAV is made of: the settings (state without the memory, the
        modes, the window size), the memory itself, the rate and the options. */
    juce::String keyFor (const Request& request, const std::vector<float>& memory, double cycleBeats, double sampleRate,
                         const Options& options, const juce::File& folder)
    {
        std::uint64_t h = 1469598103934665603ull; // FNV-1a
        auto add = [&h] (const void* data, size_t size)
        {
            const auto* b = static_cast<const std::uint8_t*> (data);
            for (size_t i = 0; i < size; ++i)
                h = (h ^ b[i]) * 1099511628211ull;
        };
        juce::String settings;
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (request.state.getData(), (int) request.state.getSize()))
        {
            for (auto* attribute : { "liveMemory", "live", "lock", "editorScale" })
                xml->removeAttribute (attribute);
            settings = xml->toString (juce::XmlElement::TextFormat().singleLine().withoutHeader());
        }
        add (settings.toRawUTF8(), settings.getNumBytesAsUTF8());
        add (memory.data(), memory.size() * sizeof (float));
        for (double d : { cycleBeats, sampleRate, request.beatsPerBar })
            add (&d, sizeof (d));
        const int o[] { options.bars, options.withDry ? 1 : 0 };
        add (o, sizeof (o));
        return juce::String::toHexString ((juce::int64) h) + "|" + folder.getFullPathName();
    }
} // namespace

juce::File writeLoop (BackwashProcessor& live, const juce::File& folder, const Options& options)
{
    const auto memory = live.getBackwashDsp().copyMemory();
    if (memory.empty() || ! live.getBackwashDsp().getTelemetry().liveMemoryComplete.load())
        return {};
    const auto request = requestFrom (live);
    const double cycleBeats = live.getBackwashDsp().getMemoryCycleBeats();
    const double sr = live.getBackwashDsp().getSampleRate();

    // Nothing changed since the last export: the same file (a drag let go
    // anywhere but the DAW, a second drag of the same thing)
    const auto key = keyFor (request, memory, cycleBeats, sr, options, folder);
    if (live.lastBounce.key == key && live.lastBounce.file.existsAsFile())
        return live.lastBounce.file;

    auto renderer = makeRenderer (request);
    const auto wet = renderLoop (*renderer, request, memory, cycleBeats, sr);
    if (wet.getNumSamples() == 0)
        return {};

    // Whole bars: the cycle (one bar; half a bar at very slow tempos; two
    // with HITS 1 / 2 BARS) repeated, the loop being the steady state
    const int bars = barsFor (options, cycleBeats, request.beatsPerBar);
    const int len = wet.getNumSamples();
    const int repeats = juce::jmax (1, juce::roundToInt (bars * juce::jmax (0.25, request.beatsPerBar) / cycleBeats));
    juce::AudioBuffer<float> out (2, repeats * len);
    for (int k = 0; k < repeats; ++k)
        for (int ch = 0; ch < 2; ++ch)
        {
            out.copyFrom (ch, k * len, wet, ch, 0, len);
            if (options.withDry)
                out.addFrom (ch, k * len, memory.data(), len);
        }

    const double bpm = cycleBeats * 60.0 * sr / (double) memory.size();
    const auto name = fileNameFor (*renderer, bpm, bars, options.withDry);
    if (folder.createDirectory().failed())
        return {};
    const auto file = folder.getChildFile (name + ".wav").getNonexistentSibling (false);
    if (! writeWav (file, out, sr))
    {
        file.deleteFile();
        return {};
    }
    live.lastBounce = { key, file };
    return file;
}
} // namespace bw::bounce
