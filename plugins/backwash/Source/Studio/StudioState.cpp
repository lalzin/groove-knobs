#include "StudioState.h"
#include "../Lang.h"

namespace bw::studio
{
namespace
{
    juce::NormalisableRange<float> unit() { return { 0.0f, 1.0f }; }
} // namespace

StudioState::StudioState()
    : mode ({ "stMode", 1 }, "Studio mode", juce::StringArray { "RISER", "STUTTER", "THROW", "SWELL" }, 0),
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
      throwType ({ "thType", 1 }, "Throw type", juce::StringArray { "ECHO", "FREEZE" }, 0),
      throwLength ({ "thLength", 1 }, "Throw tail", juce::StringArray { "1 BAR", "2 BARS", "4 BARS", "8 BARS" }, 1),
      throwGrid ({ "thGrid", 1 }, "Throw grid", juce::StringArray { "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2", "1/8T" }, 2),
      throwFeedback ({ "thFeedback", 1 }, "Feedback", unit(), 0.6f),
      throwTone ({ "thTone", 1 }, "Tone", unit(), 0.4f),
      throwDrift ({ "thDrift", 1 }, "Drift", unit(), 0.0f),
      throwWidth ({ "thWidth", 1 }, "Width", unit(), 0.8f),
      throwMix ({ "thMix", 1 }, "Mix", unit(), 1.0f), // (100 % by default: Alan)
      output ({ "outMode", 1 }, "Export", juce::StringArray { "ALL", "FX ONLY" }, 0),
      fxPitch ({ "fxPitch", 1 }, "Pitch", juce::NormalisableRange<float> (-12.0f, 12.0f, 1.0f), 0.0f),
      fxFilter ({ "fxFilter", 1 }, "Filter", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f),
      fxPhone ({ "fxPhone", 1 }, "Phone", unit(), 0.0f),
      fxDrive ({ "fxDrive", 1 }, "Drive", unit(), 0.0f),
      fxLofi ({ "fxLofi", 1 }, "Lo-fi", unit(), 0.0f),
      fxEcho ({ "fxEcho", 1 }, "Echo", unit(), 0.0f),
      fxReverb ({ "fxReverb", 1 }, "Reverb", unit(), 0.0f),
      fxRamp ({ "fxRamp", 1 }, "Ramp", unit(), 0.0f),
      fxEchoGrid ({ "fxEchoGrid", 1 }, "Echo grid", juce::StringArray { "1/16", "1/8", "1/8D", "1/4", "1/4D", "1/2" }, 2),
      fxReverbType ({ "fxRevType", 1 }, "Reverb type", juce::StringArray { "HALL", "ROOM", "PLATE", "SHIMMER", "DARK" }, 0),
      fxEchoType ({ "fxEchoType", 1 }, "Echo type", juce::StringArray { "PING", "MONO", "TAPE" }, 0),
      fxDriveType ({ "fxDriveType", 1 }, "Drive type", juce::StringArray { "WARM", "FUZZ", "TAPE" }, 0),
      fxOnDrop ({ "fxOnDrop", 1 }, "FX on the drop", false)
{
    for (auto* p : parameters())
        p->addListener (&bump);
}

std::vector<juce::RangedAudioParameter*> StudioState::parameters()
{
    return { &mode, &grabBars, &riserLength, &riserCurve, &riserTone, &riserRewind, &riserChop, &riserWidth, &riserLand,
             &stutterRepeats, &stutterDivision, &stutterAccel, &stutterPitch, &stutterGate, &stutterFilter, &stutterFade,
             &stutterReverse, &stutterLand, &throwType, &throwLength, &throwGrid, &throwFeedback, &throwTone, &throwDrift,
             &throwWidth, &throwMix, &output, &fxPitch, &fxFilter, &fxPhone, &fxDrive, &fxLofi, &fxEcho, &fxReverb, &fxRamp, &fxEchoGrid, &fxOnDrop, &fxReverbType, &fxEchoType, &fxDriveType };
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

ThrowSettings StudioState::throwSettings() const
{
    ThrowSettings t;
    t.type = throwType.getIndex();
    t.lengthIndex = throwLength.getIndex();
    t.gridIndex = throwGrid.getIndex();
    t.feedback = throwFeedback.get();
    t.tone = throwTone.get();
    t.drift = throwDrift.get();
    t.width = throwWidth.get();
    t.mix = throwMix.get();
    t.dry = output.getIndex() == 0;
    return t;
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
    // (the menu shows HALL first)
    const int revTypes[] { FxSettings::hall, FxSettings::room, FxSettings::plate, FxSettings::shimmer, FxSettings::dark };
    f.reverbType = revTypes[juce::jlimit (0, 4, fxReverbType.getIndex())];
    f.echoType = fxEchoType.getIndex();
    f.driveType = fxDriveType.getIndex();
    return f;
}

bw::FxControls StudioState::fxControls()
{
    return { &fxPitch, &fxFilter, &fxPhone, &fxDrive, &fxLofi, &fxEcho, &fxReverb, &fxRamp, &fxEchoGrid, &fxReverbType, &fxEchoType, &fxDriveType, &fxOnDrop,
             [this] { resetFx(); } };
}

void StudioState::resetFx()
{
    for (auto* p : parameters())
        if (p->getParameterID().startsWith ("fx") && ! p->getParameterID().endsWith ("Type") && p->getParameterID() != "fxEchoGrid")
            p->setValueNotifyingHost (p->getDefaultValue()); // (the types and the grid stay)
}

const std::vector<StudioState::Preset>& StudioState::presets()
{
    static const std::vector<Preset> list {
        // RISER (rsLength: 0 1 beat, 1 2 beats, 2 1 bar, 3 2 bars, 4 4 bars, 5 8 bars)
        { "Vocal Rise", riser, { { "rsLength", 2 }, { "rsCurve", 0.5f }, { "rsTone", 0.6f } } },
        { "Long Wash", riser, { { "rsLength", 4 }, { "rsCurve", 0.3f }, { "rsTone", 0.8f }, { "rsWidth", 1.3f }, { "fxReverb", 0.3f } } },
        { "Tape Rewind", riser, { { "rsLength", 3 }, { "rsRewind", 1.0f }, { "rsTone", 0.4f }, { "rsCurve", 0.6f } } },
        { "Chopped Build", riser, { { "rsLength", 3 }, { "rsChop", 1.0f }, { "rsCurve", 0.4f }, { "fxRamp", 0.5f } } },
        { "Snap Suck", riser, { { "rsLength", 0 }, { "rsCurve", 1.0f }, { "rsTone", 0.2f } } },
        { "Phone Rise", riser, { { "rsLength", 2 }, { "rsTone", 0.3f }, { "fxPhone", 0.85f }, { "fxDrive", 0.3f } } },
        { "Dark Swell", riser, { { "rsLength", 4 }, { "rsTone", 1.0f }, { "rsCurve", 0.2f }, { "fxFilter", -0.4f } } },
        // STUTTER (stRepeats: 1 2 4 8 16; stDiv: 1/4 1/8 1/16 1/32 1/8T 1/16T)
        { "Classic 1/16", stutter, { { "stRepeats", 3 }, { "stDiv", 2 }, { "stGate", 0.8f } } },
        { "Accel Roll", stutter, { { "stRepeats", 4 }, { "stDiv", 2 }, { "stAccel", 1.0f }, { "stGate", 0.7f }, { "stFilter", 0.5f } } },
        { "Pitch Climb", stutter, { { "stRepeats", 3 }, { "stDiv", 1 }, { "stPitch", 1.0f }, { "stGate", 0.6f } } },
        { "Gated Reverse", stutter, { { "stRepeats", 3 }, { "stDiv", 1 }, { "stReverse", 1.0f }, { "stGate", 0.4f } } },
        { "Triplet Bounce", stutter, { { "stRepeats", 3 }, { "stDiv", 4 }, { "stGate", 0.5f } } },
        { "Phone Glitch", stutter, { { "stRepeats", 4 }, { "stDiv", 3 }, { "stGate", 0.9f }, { "fxPhone", 1.0f }, { "fxLofi", 0.4f } } },
        { "Slow Down", stutter, { { "stRepeats", 2 }, { "stDiv", 0 }, { "stPitch", -2.0f }, { "stFade", 0.6f }, { "fxEcho", 0.3f } } },
        // THROW (thLength: 1 2 4 8 bars; thGrid: 1/16 1/8 1/8D 1/4 1/4D 1/2 1/8T)
        { "Dub Echo", throwMode, { { "thGrid", 2 }, { "thFeedback", 0.7f }, { "thTone", 0.6f }, { "thDrift", 0.3f }, { "thLength", 2 } } },
        { "Quarter Throw", throwMode, { { "thGrid", 3 }, { "thFeedback", 0.5f }, { "thTone", 0.3f }, { "thLength", 1 } } },
        { "Ping Pong 1/8", throwMode, { { "thGrid", 1 }, { "thFeedback", 0.6f }, { "thWidth", 1.0f }, { "thTone", 0.2f } } },
        { "Freeze Pad", throwMode, { { "thType", 1 }, { "thFeedback", 0.9f }, { "thTone", 0.5f }, { "thLength", 2 } } },
        { "Tape Fall", throwMode, { { "thType", 1 }, { "thFeedback", 0.7f }, { "thDrift", 1.0f }, { "thTone", 0.6f }, { "thLength", 1 } } },
        { "Phone Echo", throwMode, { { "thGrid", 3 }, { "thFeedback", 0.6f }, { "fxPhone", 0.8f } } },
    };
    return list;
}

void StudioState::applyPreset (const Preset& preset)
{
    // that mode's settings and the FX back to their defaults, then the preset's
    auto ofMode = [&preset] (const juce::String& id)
    {
        if (id.startsWith ("fx"))
            return true;
        const bool rs = id.startsWith ("rs"), st = id.startsWith ("st") && id != "stMode" && id != "stGrab", th = id.startsWith ("th");
        switch (preset.mode)
        {
            case riser: return rs;
            case stutter: return st;
            case throwMode: return th;
            default: return false;
        }
    };
    for (auto* p : parameters())
        if (ofMode (p->getParameterID()))
            p->setValueNotifyingHost (p->getDefaultValue());
    for (const auto& [id, value] : preset.values)
        for (auto* p : parameters())
            if (p->getParameterID() == id)
                p->setValueNotifyingHost (p->convertTo0to1 (value));
    mode.setValueNotifyingHost (mode.convertTo0to1 ((float) preset.mode));
}

void StudioState::setTake (Take t)
{
    const juce::ScopedLock sl (lock);
    encodedTake = {}; // (encoded again at the next save)
    take = std::move (t);
    words = findWords (take);
    // the first word is selected (none found: everything)
    selection = words.empty() ? Span { 0, take.audio.getNumSamples() } : words.front();
    ++version;
}

void StudioState::clearTake()
{
    const juce::ScopedLock sl (lock);
    encodedTake = {};
    take = {};
    words.clear();
    selection = {};
    ++version;
}

void StudioState::setSelection (Span s)
{
    const juce::ScopedLock sl (lock);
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
        return bw::tr ("fichier illisible", "unreadable file");
    const double maxSeconds = CaptureRing::seconds;
    const auto frames = (int) juce::jmin ((juce::int64) (maxSeconds * reader->sampleRate), reader->lengthInSamples);
    if (frames < 16)
        return bw::tr ("fichier vide", "empty file");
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
    const juce::ScopedLock sl (lock);
    Job j;
    j.take = take;
    j.selection = selection;
    j.mode = mode.getIndex();
    j.riserSettings = riserSettings();
    j.stutterSettings = stutterSettings();
    j.riserSettings.original = j.stutterSettings.original = output.getIndex() == 0;
    if (j.mode == swell && makeSwellRenderer)
        j.swellRender = makeSwellRenderer();
    j.throwSettings = throwSettings();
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
    auto r = mode == swell       ? (swellRender ? swellRender (*source, selection, riserSettings.original) : Render {})
             : mode == stutter   ? renderStutter (*source, selection, stutterSettings)
             : mode == throwMode ? renderThrow (*source, selection, throwSettings)
                                 : renderRiser (*source, selection, riserSettings);
    if (! riserSettings.original)
        r.mode << "-FXonly"; // (the file name says it)
    applyFx (r, *source, fx);
    return r;
}

void StudioState::save (juce::ValueTree& state) const
{
    juce::ValueTree st ("studio");
    for (auto* p : const_cast<StudioState*> (this)->parameters())
        st.setProperty (p->getParameterID(), p->convertFrom0to1 (p->getValue()), nullptr); // (plain: a choice may get more options)
    const juce::ScopedLock sl (lock);
    if (! take.isEmpty())
    {
        // the take, 16-bit FLAC (a few MB at most), encoded once per take
        if (encodedTake.isEmpty())
        {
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
            encodedTake = data.toBase64Encoding();
        }
        st.setProperty ("take", encodedTake, nullptr);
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
        p->setValueNotifyingHost (st.isValid() && st.hasProperty (p->getParameterID())
                                      ? p->convertTo0to1 ((float) st.getProperty (p->getParameterID()))
                                      : p->getDefaultValue());
    if (! st.isValid() || ! st.hasProperty ("take"))
    {
        clearTake();
        versionAfterLoad = version.load();
        return;
    }
    juce::MemoryBlock block;
    std::unique_ptr<juce::AudioFormatReader> reader;
    juce::FlacAudioFormat flac;
    if (block.fromBase64Encoding (st.getProperty ("take").toString()))
        reader.reset (flac.createReaderFor (new juce::MemoryInputStream (block, false), true));
    if (reader == nullptr)
    {
        clearTake(); // (damaged: nothing, rather than the take of before)
        versionAfterLoad = version.load();
        return;
    }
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
    versionAfterLoad = version.load();
}
} // namespace bw::studio
