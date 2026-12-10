#include "StudioState.h"

namespace bw::studio
{
namespace
{
    juce::NormalisableRange<float> unit() { return { 0.0f, 1.0f }; }
} // namespace

StudioState::StudioState()
    : mode ({ "stMode", 1 }, "Studio mode", juce::StringArray { "RISER", "STUTTER" }, 0),
      grabBars ({ "stGrab", 1 }, "Grab", juce::StringArray { "1 BAR", "2 BARS", "4 BARS", "8 BARS" }, 1),
      riserLength ({ "rsLength", 1 }, "Riser length", juce::StringArray { "1 BEAT", "2 BEATS", "1 BAR", "2 BARS", "4 BARS", "8 BARS" }, 2),
      riserCurve ({ "rsCurve", 1 }, "Curve", unit(), 0.5f),
      riserTone ({ "rsTone", 1 }, "Tone", unit(), 0.6f),
      riserRewind ({ "rsRewind", 1 }, "Rewind", unit(), 0.0f),
      riserChop ({ "rsChop", 1 }, "Chop", unit(), 0.0f),
      riserWidth ({ "rsWidth", 1 }, "Width", juce::NormalisableRange<float> (0.0f, 1.5f), 1.0f),
      riserLand ({ "rsLand", 1 }, "Land", true),
      stutterRepeats ({ "stRepeats", 1 }, "Repeats", juce::StringArray { "1", "2", "4", "8", "16" }, 3),
      stutterDivision ({ "stDiv", 1 }, "Division", juce::StringArray { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" }, 1),
      stutterAccel ({ "stAccel", 1 }, "Accel", unit(), 0.0f),
      stutterPitch ({ "stPitch", 1 }, "Pitch", juce::NormalisableRange<float> (-12.0f, 12.0f, 1.0f), 0.0f),
      stutterGate ({ "stGate", 1 }, "Gate", juce::NormalisableRange<float> (0.1f, 1.0f), 0.8f),
      stutterFilter ({ "stFilter", 1 }, "Filter", unit(), 0.0f),
      stutterFade ({ "stFade", 1 }, "Fade in", unit(), 0.0f),
      stutterReverse ({ "stReverse", 1 }, "Reverse", false),
      stutterLand ({ "stLand", 1 }, "Land", true),
      fxPitch ({ "fxPitch", 1 }, "Pitch", juce::NormalisableRange<float> (-12.0f, 12.0f, 1.0f), 0.0f),
      fxFilter ({ "fxFilter", 1 }, "Filter", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f),
      fxPhone ({ "fxPhone", 1 }, "Phone", unit(), 0.0f),
      fxDrive ({ "fxDrive", 1 }, "Drive", unit(), 0.0f),
      fxLofi ({ "fxLofi", 1 }, "Lo-fi", unit(), 0.0f),
      fxEcho ({ "fxEcho", 1 }, "Echo", unit(), 0.0f),
      fxReverb ({ "fxReverb", 1 }, "Reverb", unit(), 0.0f),
      fxRamp ({ "fxRamp", 1 }, "Ramp", unit(), 0.0f),
      fxEchoGrid ({ "fxEchoGrid", 1 }, "Echo grid", juce::StringArray { "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2" }, 2),
      fxOnDrop ({ "fxOnDrop", 1 }, "FX on the drop", false)
{
    for (auto* p : parameters())
        p->addListener (&bump);
}

std::vector<juce::RangedAudioParameter*> StudioState::parameters()
{
    return { &mode, &grabBars, &riserLength, &riserCurve, &riserTone, &riserRewind, &riserChop, &riserWidth, &riserLand,
             &stutterRepeats, &stutterDivision, &stutterAccel, &stutterPitch, &stutterGate, &stutterFilter, &stutterFade,
             &stutterReverse, &stutterLand, &fxPitch, &fxFilter, &fxPhone, &fxDrive, &fxLofi, &fxEcho, &fxReverb, &fxRamp, &fxEchoGrid, &fxOnDrop };
}

RiserSettings StudioState::riserSettings() const
{
    RiserSettings s;
    s.lengthIndex = riserLength.getIndex();
    s.curve = riserCurve.get();
    s.tone = riserTone.get();
    s.rewind = riserRewind.get();
    s.chop = riserChop.get();
    s.width = riserWidth.get();
    s.land = riserLand.get();
    return s;
}

StutterSettings StudioState::stutterSettings() const
{
    StutterSettings s;
    s.repeatsIndex = stutterRepeats.getIndex();
    s.divisionIndex = stutterDivision.getIndex();
    s.accel = stutterAccel.get();
    s.pitch = stutterPitch.get();
    s.gate = stutterGate.get();
    s.filter = stutterFilter.get();
    s.fadeIn = stutterFade.get();
    s.reverse = stutterReverse.get();
    s.land = stutterLand.get();
    return s;
}

FxSettings StudioState::fxSettings() const
{
    FxSettings f;
    f.pitch = fxPitch.get();
    f.filter = fxFilter.get();
    f.phone = fxPhone.get();
    f.drive = fxDrive.get();
    f.lofi = fxLofi.get();
    f.echo = fxEcho.get();
    f.echoGridIndex = fxEchoGrid.getIndex();
    f.reverb = fxReverb.get();
    f.ramp = fxRamp.get();
    f.onDrop = fxOnDrop.get();
    return f;
}

void StudioState::setTake (Take t)
{
    take = std::move (t);
    words = findWords (take);
    // the first word is selected (none found: everything)
    selection = words.empty() ? Span { 0, take.audio.getNumSamples() } : words.front();
    ++version;
}

void StudioState::clearTake()
{
    take = {};
    words.clear();
    selection = {};
    ++version;
}

void StudioState::setSelection (Span s)
{
    const int n = take.audio.getNumSamples();
    s.start = juce::jlimit (0, n, s.start);
    s.end = juce::jlimit (s.start, n, s.end);
    if (s.length() < (int) (0.01 * take.sampleRate))
        return; // too short to be anything
    selection = s;
    ++version;
}

juce::String StudioState::loadFile (const juce::File& file, double sampleRate, double bpm, double beatsPerBar)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr)
        return juce::String::fromUTF8 ("fichier illisible");
    const double maxSeconds = CaptureRing::seconds;
    const auto frames = (int) juce::jmin ((juce::int64) (maxSeconds * reader->sampleRate), reader->lengthInSamples);
    if (frames < 16)
        return juce::String::fromUTF8 ("fichier vide");
    juce::AudioBuffer<float> raw (2, frames);
    reader->read (&raw, 0, frames, 0, true, true);
    // to the plug-in's rate (linear interpolation: a few dB at the very top, enough here)
    const double ratio = reader->sampleRate / sampleRate;
    const int outFrames = juce::jmax (1, (int) std::floor ((frames - 1) / ratio));
    Take t;
    t.sampleRate = sampleRate;
    t.bpm = bpm > 1.0 ? bpm : 120.0;
    t.beatsPerBar = beatsPerBar > 0.0 ? beatsPerBar : 4.0;
    t.bars = juce::jmax (1, (int) std::ceil (outFrames / t.samplesPerBar() - 1.0e-6));
    t.audio.setSize (2, (int) std::llround (t.bars * t.samplesPerBar()));
    t.audio.clear();
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* x = raw.getReadPointer (ch);
        float* y = t.audio.getWritePointer (ch);
        for (int i = 0; i < juce::jmin (outFrames, t.audio.getNumSamples()); ++i)
        {
            const double pos = i * ratio;
            const int k = (int) pos;
            const float f = (float) (pos - k);
            y[i] = x[k] + f * (x[juce::jmin (k + 1, frames - 1)] - x[k]);
        }
    }
    t.source = file.getFileNameWithoutExtension();
    setTake (std::move (t));
    return {};
}

Render StudioState::render() const
{
    return makeJob().run();
}

StudioState::Job StudioState::makeJob() const
{
    Job j;
    j.take = take;
    j.selection = selection;
    j.mode = mode.getIndex();
    j.riserSettings = riserSettings();
    j.stutterSettings = stutterSettings();
    j.fx = fxSettings();
    return j;
}

Render StudioState::Job::run() const
{
    if (take.isEmpty())
        return {};
    const Take* source = &take;
    Take pitched;
    if (std::abs (fx.pitch) >= 0.01f)
    {
        pitched = take;
        pitchSelection (pitched, selection, fx.pitch);
        source = &pitched;
    }
    auto r = mode == stutter ? renderStutter (*source, selection, stutterSettings) : renderRiser (*source, selection, riserSettings);
    applyFx (r, *source, fx);
    return r;
}

void StudioState::save (juce::ValueTree& state) const
{
    juce::ValueTree st ("studio");
    for (auto* p : const_cast<StudioState*> (this)->parameters())
        st.setProperty (p->getParameterID(), p->getValue(), nullptr);
    if (! take.isEmpty())
    {
        // the take, 16-bit FLAC (a few MB at most)
        juce::MemoryBlock data;
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::MemoryOutputStream> (data, false);
            if (auto w = flac.createWriterFor (os, juce::AudioFormatWriterOptions {}
                                                       .withSampleRate (take.sampleRate)
                                                       .withNumChannels (2)
                                                       .withBitsPerSample (16)))
                w->writeFromAudioSampleBuffer (take.audio, 0, take.audio.getNumSamples());
        }
        st.setProperty ("take", data.toBase64Encoding(), nullptr);
        st.setProperty ("takeRate", take.sampleRate, nullptr);
        st.setProperty ("takeBpm", take.bpm, nullptr);
        st.setProperty ("takeBpb", take.beatsPerBar, nullptr);
        st.setProperty ("takeBars", take.bars, nullptr);
        st.setProperty ("takeSource", take.source, nullptr);
        st.setProperty ("selStart", selection.start, nullptr);
        st.setProperty ("selEnd", selection.end, nullptr);
    }
    state.removeChild (state.getChildWithName ("studio"), nullptr);
    state.appendChild (st, nullptr);
}

void StudioState::load (const juce::ValueTree& state)
{
    const auto st = state.getChildWithName ("studio");
    for (auto* p : parameters())
        p->setValueNotifyingHost (st.isValid() && st.hasProperty (p->getParameterID()) ? (float) st.getProperty (p->getParameterID())
                                                                                        : p->getDefaultValue());
    if (! st.isValid() || ! st.hasProperty ("take"))
    {
        clearTake();
        return;
    }
    juce::MemoryBlock block;
    if (! block.fromBase64Encoding (st.getProperty ("take").toString()))
        return;
    juce::FlacAudioFormat flac;
    std::unique_ptr<juce::AudioFormatReader> reader (flac.createReaderFor (new juce::MemoryInputStream (block, false), true));
    if (reader == nullptr)
        return;
    Take t;
    t.sampleRate = (double) st.getProperty ("takeRate", reader->sampleRate);
    t.bpm = (double) st.getProperty ("takeBpm", 120.0);
    t.beatsPerBar = (double) st.getProperty ("takeBpb", 4.0);
    t.bars = (int) st.getProperty ("takeBars", 1);
    t.source = st.getProperty ("takeSource").toString();
    t.audio.setSize (2, (int) reader->lengthInSamples);
    reader->read (&t.audio, 0, (int) reader->lengthInSamples, 0, true, true);
    setTake (std::move (t));
    setSelection ({ (int) st.getProperty ("selStart", 0), (int) st.getProperty ("selEnd", 0) });
}
} // namespace bw::studio
