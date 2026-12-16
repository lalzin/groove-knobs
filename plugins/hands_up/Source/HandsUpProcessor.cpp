#include "HandsUpProcessor.h"
#include "HandsUpEditor.h"
#include <HandsUpPresets.h>

namespace hu
{
namespace
{
    using D = HandsUpDsp;

    juce::StringArray padSoundNames()
    {
        juce::StringArray s;
        for (int i = 0; i <= sounds::count; ++i)
            s.add (sounds::info (i).name);
        return s;
    }

    juce::String padId (int pad, const char* what) { return "pad" + juce::String (pad + 1) + what; }

    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = HU_PRODUCT_NAME;
        cfg.version = HU_VERSION_STRING;
        cfg.updateSlug = "hands-up"; // key in lalzin.com/plugins/versions.json
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.presets = std::move (presets);
        cfg.isInstrument = true;
        cfg.hasPresetParameter = true;
        cfg.presetSetsParameters = true;
        // the presets are not host programs: Live kept sending its old
        // program number back after the right arrow (the name stayed)
        cfg.hostPrograms = false;
        cfg.amountParamId = "hype";
        cfg.amountParamName = "Hype";
        cfg.defaultAmount = 0.0f;
        cfg.knobLowLabel = "CHILL";
        cfg.knobHighLabel = "HYPE";
        cfg.editorBuildsControls = false;
        cfg.editorWidth = 860;
        cfg.editorHeight = 660;

        // HandsUpDsp::Knob order
        auto plain = [] (float v) { return juce::String (juce::roundToInt (v)); };
        cfg.knobs = {
            { "swing", "Swing", "SWING", 0.0f, 0.0f, 0.75f },
            { "human", "Human", "HUMAN", 0.05f, 0.0f, 0.2f },
            { "freeRate", "Free rate", "RATE", 16.0f, 2.0f, 64.0f, 0.5f, "Hz" },
            { "volume", "Volume", "VOL", 0.0f, -60.0f, 6.0f, 3.02f, "dB" },
            { "hpfAmount", "Filter amount", "FILTER", 1.0f },
            { "pitchDepth", "Pitch depth", "PITCH", 12.0f, 0.0f, 24.0f, 1.0f, "st" },
            { "reverbAmount", "Reverb amount", "REVERB", 1.0f },
            { "noiseAmount", "Noise amount", "NOISE", 1.0f },
            { "riserAmount", "Riser amount", "RISER", 1.0f },
            { "velStart", "Velocity start", "VEL IN", 0.4f },
            { "velEnd", "Velocity end", "VEL OUT", 1.0f },
            { "reverbSize", "Reverb size", "SIZE", 0.7f },
            { "reverbDecay", "Reverb decay", "DECAY", 0.8f },
            { "riserVoices", "Riser voices", "VOICES", 7.0f, 1.0f, 7.0f, 1.0f, "v", false, false, plain },
            { "riserDetune", "Riser detune", "DETUNE", 0.4f },
            { "riserOctave", "Riser octave", "OCTAVE", 3.0f, 1.0f, 5.0f, 1.0f, "oct", false, false, plain },
        };
        for (int p = 0; p < D::numPads; ++p)
        {
            const juce::String n = "Pad " + juce::String (p + 1) + " ";
            cfg.knobs.push_back ({ padId (p, "Pitch"), n + "pitch", "PITCH", 0.0f, -24.0f, 24.0f, 1.0f, "st" });
            cfg.knobs.push_back ({ padId (p, "Decay"), n + "decay", "DECAY", 1.0f });
            cfg.knobs.push_back ({ padId (p, "Tone"), n + "tone", "TONE", 0.0f, -1.0f, 1.0f, 1.0f, "" });
            cfg.knobs.push_back ({ padId (p, "Gain"), n + "gain", "GAIN", 0.0f, -60.0f, 6.0f, 3.02f, "dB" });
            cfg.knobs.push_back ({ padId (p, "Pan"), n + "pan spread", "PAN", 0.3f });
        }
        cfg.knobs.push_back ({ "pump", "Pump", "PUMP", 0.0f });
        // MIX: the levels of the riser, the noise, the impact (the pads: their GAIN)
        cfg.knobs.push_back ({ "riserLevel", "Riser level", "RISER", 6.0f, -60.0f, 12.0f, 3.02f, "dB" });
        cfg.knobs.push_back ({ "noiseLevel", "Noise level", "NOISE", 6.0f, -60.0f, 12.0f, 3.02f, "dB" });
        cfg.knobs.push_back ({ "impactLevel", "Impact level", "IMPACT", 0.0f, -60.0f, 12.0f, 3.02f, "dB" });
        // START: where in the build each effect begins
        const std::pair<const char*, const char*> starts[] { { "hpfStart", "Filter start" }, { "pitchStart", "Pitch start" }, { "reverbStart", "Reverb start" },
                                                             { "noiseStart", "Noise start" }, { "riserStart", "Riser start" } };
        for (const auto& [id, name] : starts)
            cfg.knobs.push_back ({ id, name, "START", 0.0f, 0.0f, 0.95f });
        jassert ((int) cfg.knobs.size() == D::numKnobs);
        cfg.outputGainKnob = D::volumeKnob;

        // HandsUpDsp::Choice order
        const juce::StringArray curves { "Linear", "Exponential", "Tension" };
        const juce::StringArray fxCurves { "Linear", "Exponential", "Tension", "Early", "S-Curve", "Steps", "Wobble" };
        cfg.choices = {
            { "autoRise", "Auto rise", "AUTO RISE", { "Off", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "Loop" }, 4, true }, // (LOOP: appended)
            { "riseShape", "Rise shape", "SHAPE", curves, 0, true },
            { "roll", "Roll", "ROLL", { "Ramp", "Fixed", "Free" }, 0, true },
            { "rampStyle", "Ramp style", "RAMP", { "Step", "Smooth" }, 0, true },
            { "rampFrom", "Ramp from", "FROM", { "1/4", "1/8", "1/16" }, 0, true },
            { "rampTop", "Ramp top", "TOP", { "1/32", "1/64" }, 0, true },
            { "division", "Division", "DIV", { "1/4", "1/8", "1/16", "1/32", "1/64", "1/128" }, 2, true },
            { "feel", "Feel", "FEEL", { "Straight", "Triplet", "Dotted" }, 0, true },
            { "gap", "Gap", "GAP", { "Off", "1/16", "1/8", "1/4" }, 0, true },
            { "impact", "Impact", "IMPACT", { "None", "Crash", "Kick Blow", "Reverse" }, 0, true },
            { "downLength", "Downlifter length", "DOWN", { "1 bar", "2 bars", "4 bars" }, 1, true },
            { "seqPattern", "Pattern", "PATTERN", { "A", "B", "C", "D" }, 0, true },
            { "hpfCurve", "Filter curve", "FILTER", fxCurves, 1, true },
            { "pitchCurve", "Pitch curve", "PITCH", fxCurves, 0, true },
            { "reverbCurve", "Reverb curve", "REVERB", fxCurves, 0, true },
            { "noiseCurve", "Noise curve", "NOISE", fxCurves, 1, true },
            { "riserCurve", "Riser curve", "RISER", fxCurves, 0, true },
        };
        const auto names = padSoundNames();
        const int padDefaults[] = { 0, 8, 15, D::userSound };
        for (int p = 0; p < D::numPads; ++p)
            cfg.choices.push_back ({ padId (p, "Sound"), "Pad " + juce::String (p + 1) + " sound", "SOUND", names, padDefaults[p], true });
        cfg.choices.push_back ({ "renderBars", "Render bars", "BARS", { "2 bars", "4 bars", "8 bars", "16 bars" }, 1, true, false });
        cfg.choices.push_back ({ "renderTail", "Render tail", "TAIL", { "None", "1 bar", "2 bars", "4 bars" }, 1, true, false });
        cfg.choices.push_back ({ "renderMode", "Render mode", "MODE", { "Build", "Downlifter" }, 0, true, false });
        cfg.choices.push_back ({ "seqLength", "Sequence length", "LENGTH", { "16", "32", "64" }, 0, true });
        cfg.choices.push_back ({ "riserKey", "Riser key", "KEY", { "Note", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0, true });
        cfg.choices.push_back ({ "riserType", "Riser type", "RISER", { "Supersaw", "Square", "Sine", "Siren", "Hoover", "Pulse", "Chord", "Organ", "Wobble", "Laser" }, 0, true });
        cfg.choices.push_back ({ "noiseType", "Noise type", "NOISE", { "Wash", "Sweep", "Dark", "Gated" }, 0, true });
        cfg.choices.push_back ({ "releaseFx", "Release FX", "RELEASE", { "Cut", "Echo", "Brake", "Spin" }, 0, true });
        cfg.choices.push_back ({ "padRoll", "Pad roll", "PAD ROLL", { "1/4", "1/8", "1/16", "1/32", "1/8T" }, 2, true });
        jassert ((int) cfg.choices.size() == D::numChoices);

        // HandsUpDsp::Switch order
        cfg.switches = { { "dropOnBar", "Drop on bar", "ON BAR", false },
                         { "keepTails", "Keep tails in gap", "TAILS", false },
                         { "seq", "Sequencer", "SEQ", false },
                         { "hpfOn", "Filter", "FILTER", true },
                         { "pitchOn", "Pitch", "PITCH", true },
                         { "reverbOn", "Reverb", "REVERB", true },
                         { "noiseOn", "Noise", "NOISE", true },
                         { "riserOn", "Riser", "RISER", true } };
        for (int p = 0; p < D::numPads; ++p)
            cfg.switches.push_back ({ padId (p, "On"), "Pad " + juce::String (p + 1), "PAD " + juce::String (p + 1), p == 0 });
        cfg.switches.push_back ({ "chop", "Chop", "CHOP", false });
        jassert ((int) cfg.switches.size() == D::numSwitches);

        cfg.engineAlwaysRuns = true; // hits keep ringing at any knob position
        cfg.featuresFromOutput = true;
        cfg.tailSeconds = 4.0;
        return cfg;
    }

    std::vector<float> toMono (const juce::AudioBuffer<float>& b, int numSamples)
    {
        std::vector<float> m ((size_t) numSamples, 0.0f);
        const float k = 1.0f / (float) juce::jmax (1, b.getNumChannels());
        for (int c = 0; c < b.getNumChannels(); ++c)
        {
            const float* x = b.getReadPointer (c);
            for (int i = 0; i < numSamples; ++i)
                m[(size_t) i] += x[i] * k;
        }
        return m;
    }

    void normalise (std::vector<float>& x, float peak)
    {
        float m = 0.0f;
        for (float v : x)
            m = juce::jmax (m, std::abs (v));
        if (m > 1.0e-6f)
            for (auto& v : x)
                v *= peak / m;
    }
} // namespace

//==============================================================================
/** Applies a preset when the preset parameter changes (it may move on the
    audio thread: deferred to the message thread). */
class HandsUpProcessor::PresetWatcher final : private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    explicit PresetWatcher (HandsUpProcessor& p) : proc (p) { proc.getValueTreeState().addParameterListener ("preset", this); }
    ~PresetWatcher() override
    {
        proc.getValueTreeState().removeParameterListener ("preset", this);
        cancelPendingUpdate();
    }

private:
    void parameterChanged (const juce::String&, float) override
    {
        if (juce::MessageManager::existsAndIsCurrentThread())
            handleAsyncUpdate();
        else
            triggerAsyncUpdate();
    }
    void handleAsyncUpdate() override { proc.applyPreset (proc.getPresetParameter().getIndex()); }
    HandsUpProcessor& proc;
};

/** RENDER, off the audio and message threads. */
class HandsUpProcessor::RenderThread final : public juce::Thread
{
public:
    explicit RenderThread (HandsUpProcessor& p) : juce::Thread ("Hands Up render"), proc (p) {}
    ~RenderThread() override { stopThread (20000); }

    HandsUpProcessor::RenderSettings settings;
    juce::String presetName;

    void run() override
    {
        std::vector<HandsUpDsp::HitRecord> hits;
        hits.reserve (40000);
        const auto audio = proc.renderOffline (settings, &hits);
        auto folder = HandsUpProcessor::renderFolder();
        folder.createDirectory();
        const auto file = folder.getChildFile (HandsUpProcessor::renderFileName (presetName, settings.bpm, settings.bars));
        const auto mid = file.withFileExtension ("mid");
        const auto drums = file.getSiblingFile (file.getFileNameWithoutExtension() + "_drums.mid");
        if (! threadShouldExit() && writeWav24 (audio, settings.sampleRate, file))
        {
            auto write = [] (const juce::File& f, const juce::MidiFile& m)
            {
                f.deleteFile();
                juce::FileOutputStream out (f);
                return out.openedOk() && m.writeTo (out);
            };
            // the handle's .mid: the build, for Hands Up itself; the roll for a drum rack beside it
            const bool midiOk = write (mid, proc.buildToMidi (settings));
            write (drums, HandsUpProcessor::hitsToMidi (hits, settings.bpm, settings.sampleRate));
            const juce::ScopedLock sl (proc.renderLock);
            proc.lastRender = file;
            proc.lastMidi = midiOk ? mid : juce::File();
        }
        proc.rendering.store (false);
    }

    static bool writeWav24 (const juce::AudioBuffer<float>& audio, double sampleRate, const juce::File& file)
    {
        file.deleteFile();
        std::unique_ptr<juce::OutputStream> stream (file.createOutputStream().release());
        if (stream == nullptr)
            return false;
        juce::WavAudioFormat wav;
        auto writer = wav.createWriterFor (stream,
                                           juce::AudioFormatWriterOptions()
                                               .withSampleRate (sampleRate)
                                               .withNumChannels (audio.getNumChannels())
                                               .withBitsPerSample (24));
        return writer != nullptr && writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    }

private:
    HandsUpProcessor& proc;
};

//==============================================================================
gk::PresetManager HandsUpProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { HUPresets::hands_up_json, HUPresets::hands_up_jsonSize }, // the default
        { HUPresets::disco_build_json, HUPresets::disco_build_jsonSize },
        { HUPresets::french_rise_json, HUPresets::french_rise_jsonSize },
        { HUPresets::clap_party_json, HUPresets::clap_party_jsonSize },
        { HUPresets::hey_hey_hey_json, HUPresets::hey_hey_hey_jsonSize },
        { HUPresets::tension_json, HUPresets::tension_jsonSize },
        { HUPresets::short_fill_json, HUPresets::short_fill_jsonSize },
        { HUPresets::stadium_json, HUPresets::stadium_jsonSize },
        { HUPresets::chop_rise_json, HUPresets::chop_rise_jsonSize },
        { HUPresets::robot_roll_json, HUPresets::robot_roll_jsonSize },
        { HUPresets::no_snare_json, HUPresets::no_snare_jsonSize },
        { HUPresets::cool_down_json, HUPresets::cool_down_jsonSize },
        { HUPresets::dice_roll_json, HUPresets::dice_roll_jsonSize },
        { HUPresets::pump_it_up_json, HUPresets::pump_it_up_jsonSize },
        { HUPresets::golden_key_json, HUPresets::golden_key_jsonSize },
        { HUPresets::swing_clap_json, HUPresets::swing_clap_jsonSize },
        { HUPresets::four_bar_story_json, HUPresets::four_bar_story_jsonSize },
        { HUPresets::trap_clusters_json, HUPresets::trap_clusters_jsonSize },
        { HUPresets::disco_toms_json, HUPresets::disco_toms_jsonSize },
        { HUPresets::crowd_chant_json, HUPresets::crowd_chant_jsonSize },
        { HUPresets::gated_pump_json, HUPresets::gated_pump_jsonSize },
        { HUPresets::slow_burn_json, HUPresets::slow_burn_jsonSize },
        { HUPresets::hoover_rave_json, HUPresets::hoover_rave_jsonSize },
        { HUPresets::pulse_shift_json, HUPresets::pulse_shift_jsonSize },
        { HUPresets::major_lift_json, HUPresets::major_lift_jsonSize },
        { HUPresets::church_organ_json, HUPresets::church_organ_jsonSize },
        { HUPresets::wobble_bass_json, HUPresets::wobble_bass_jsonSize },
        { HUPresets::laser_room_json, HUPresets::laser_room_jsonSize },
        { HUPresets::noise_only_json, HUPresets::noise_only_jsonSize },
        { HUPresets::riser_only_json, HUPresets::riser_only_jsonSize },
        { HUPresets::stair_climb_json, HUPresets::stair_climb_jsonSize },
        { HUPresets::late_bloom_json, HUPresets::late_bloom_jsonSize },
        { HUPresets::early_rush_json, HUPresets::early_rush_jsonSize },
        { HUPresets::tom_storm_json, HUPresets::tom_storm_jsonSize },
        { HUPresets::line_up_json, HUPresets::line_up_jsonSize },
        { HUPresets::hustle_json, HUPresets::hustle_jsonSize },
        { HUPresets::breakline_json, HUPresets::breakline_jsonSize },
        { HUPresets::halftime_hype_json, HUPresets::halftime_hype_jsonSize },
        { HUPresets::four_floor_json, HUPresets::four_floor_jsonSize },
        { HUPresets::swing_house_json, HUPresets::swing_house_jsonSize },
        { HUPresets::robot_march_json, HUPresets::robot_march_jsonSize },
        { HUPresets::clap_ladder_json, HUPresets::clap_ladder_jsonSize },


    };
    gk::PresetManager pm;
    for (const auto& e : entries)
    {
        const auto r = pm.add (juce::String::fromUTF8 (e.data, e.size));
        jassertquiet (r.wasOk());
    }
    return pm;
}

HandsUpProcessor::HandsUpProcessor() : HandsUpProcessor (loadBuiltInPresets()) {}

HandsUpProcessor::HandsUpProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<HandsUpDsp>())
{
    applyPreset (0);
    watcher = std::make_unique<PresetWatcher> (*this);
    renderThread = std::make_unique<RenderThread> (*this);
}

HandsUpProcessor::~HandsUpProcessor()
{
    renderThread.reset();
    watcher.reset();
}

void HandsUpProcessor::applyPreset (int index)
{
    if (loadingState || index == appliedPreset || index < 0 || index >= getPresets().size())
        return;
    appliedPreset = index;
    const auto& json = getPresets()[index].json;
    auto set = [] (juce::RangedAudioParameter& p, float plain)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.convertTo0to1 (plain));
        p.endChangeGesture();
    };
    const auto& cfg = getConfig();
    set (getAmountParameter(), (float) json.getProperty ("hype", 0.0));
    const auto params = json.getProperty ("params", {});
    for (int k = 0; k < (int) cfg.knobs.size(); ++k)
    {
        if (k == D::volumeKnob) // the player's
            continue;
        const auto& spec = cfg.knobs[(size_t) k];
        set (getKnobParameter (k), juce::jlimit (spec.minimum, spec.maximum, (float) params.getProperty (spec.id, spec.defaultValue)));
    }
    const auto choices = json.getProperty ("choices", {});
    for (int c = 0; c < (int) cfg.choices.size(); ++c)
    {
        if (c == D::renderBarsChoice || c == D::renderTailChoice) // the player's
            continue;
        const auto& spec = cfg.choices[(size_t) c];
        const int idx = juce::jlimit (0, spec.options.size() - 1, (int) choices.getProperty (spec.id, spec.defaultIndex));
        set (getChoiceParameter (c), (float) idx);
    }
    const auto sw = json.getProperty ("switches", {});
    for (int s = 0; s < (int) cfg.switches.size(); ++s)
    {
        const auto& spec = cfg.switches[(size_t) s];
        set (getSwitchParameter (s), (bool) sw.getProperty (spec.id, spec.defaultOn) ? 1.0f : 0.0f);
    }
    // "patterns": up to 4 arrays of 16 velocities; "chances": the same, 0..1
    // (missing: every chance 100 %); no "patterns": the player's stay
    auto& dsp = getHandsUpDsp();
    if (const auto* pats = json.getProperty ("patterns", {}).getArray())
    {
        const auto* chs = json.getProperty ("chances", {}).getArray();
        for (int a = 0; a < juce::jmin (4, pats->size()); ++a)
            for (int st = 0; st < 16; ++st)
            {
                const auto& row = (*pats)[a];
                dsp.setStep (a, st, st < row.size() ? (float) row[st] : 0.0f);
                const bool hasChance = chs != nullptr && a < chs->size() && st < (*chs)[a].size();
                dsp.setChance (a, st, hasChance ? (float) (*chs)[a][st] : 1.0f);
            }
    }
    // "lines": { "2": [ pattern A, B... ], ... } a pad's own rhythm (the pad's
    // number, 1..4), over "patterns"; "lineChances": the same shape
    if (auto* lines = json.getProperty ("lines", {}).getDynamicObject())
    {
        const auto lineChances = json.getProperty ("lineChances", {});
        for (const auto& kv : lines->getProperties())
        {
            const int l = kv.name.toString().getIntValue() - 1;
            const auto* pats = kv.value.getArray();
            if (l < 0 || l >= D::numPads || pats == nullptr)
                continue;
            const auto* chs = lineChances.getProperty (kv.name, {}).getArray();
            for (int a = 0; a < juce::jmin (4, pats->size()); ++a)
                for (int st = 0; st < 16; ++st)
                {
                    const auto& row = (*pats)[a];
                    dsp.setLaneStep (l, a, st, st < row.size() ? (float) row[st] : 0.0f);
                    const bool hasChance = chs != nullptr && a < chs->size() && st < (*chs)[a].size();
                    dsp.setLaneChance (l, a, st, hasChance ? (float) (*chs)[a][st] : 1.0f);
                }
        }
    }
}

juce::String HandsUpProcessor::currentPresetName()
{
    const int i = getPresetParameter().getIndex();
    return i >= 0 && i < getPresets().size() ? getPresets()[i].name : juce::String ("Hands Up");
}

void HandsUpProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // the saved values win over the preset's: the restored preset is marked
    // as applied, its change notification does nothing
    loadingState = true;
    OneKnobProcessor::setStateInformation (data, sizeInBytes);
    loadingState = false;
    appliedPreset = getPresetParameter().getIndex();
}

juce::AudioProcessorEditor* HandsUpProcessor::createEditor()
{
    return new HandsUpEditor (*this);
}

//==============================================================================
void HandsUpProcessor::saveExtraState (juce::ValueTree& state)
{
    auto& dsp = getHandsUpDsp();
    juce::ValueTree pat ("patterns");
    for (int a = 0; a < 4; ++a)
    {
        juce::StringArray v;
        juce::StringArray c;
        for (int s = 0; s < 16; ++s)
        {
            v.add (juce::String (dsp.getStep (a, s), 3));
            c.add (juce::String (dsp.getChance (a, s), 3));
        }
        pat.setProperty ("p" + juce::String (a), v.joinIntoString (" "), nullptr);
        pat.setProperty ("c" + juce::String (a), c.joinIntoString (" "), nullptr);
        // the other pads' lines (since 12/2026): "l1p0" = pad 2, pattern A...
        for (int l = 1; l < D::numPads; ++l)
        {
            juce::StringArray lv, lc;
            for (int s = 0; s < 16; ++s)
            {
                lv.add (juce::String (dsp.getLaneStep (l, a, s), 3));
                lc.add (juce::String (dsp.getLaneChance (l, a, s), 3));
            }
            pat.setProperty ("l" + juce::String (l) + "p" + juce::String (a), lv.joinIntoString (" "), nullptr);
            pat.setProperty ("l" + juce::String (l) + "c" + juce::String (a), lc.joinIntoString (" "), nullptr);
        }
    }
    state.appendChild (pat, nullptr);

    for (int p = 0; p < D::numPads; ++p)
    {
        const auto& smp = samples[(size_t) p];
        if (smp.data.empty())
            continue;
        // 16-bit PCM, base64 (a 4 s mono sample at 48 kHz: ~500 kB of text)
        juce::MemoryBlock mb (smp.data.size() * 2);
        auto* d = static_cast<juce::int16*> (mb.getData());
        for (size_t i = 0; i < smp.data.size(); ++i)
            d[i] = (juce::int16) juce::jlimit (-32767, 32767, juce::roundToInt (smp.data[i] * 32767.0f));
        juce::ValueTree t ("sample");
        t.setProperty ("pad", p, nullptr);
        t.setProperty ("name", sampleNames[(size_t) p], nullptr);
        t.setProperty ("rate", smp.rate, nullptr);
        t.setProperty ("pcm16", mb.toBase64Encoding(), nullptr);
        state.appendChild (t, nullptr);
    }
}

void HandsUpProcessor::loadExtraState (const juce::ValueTree& state)
{
    auto& dsp = getHandsUpDsp();
    const auto pat = state.getChildWithName ("patterns");
    if (pat.isValid())
        for (int a = 0; a < 4; ++a)
        {
            const auto v = juce::StringArray::fromTokens (pat.getProperty ("p" + juce::String (a)).toString(), " ", "");
            for (int s = 0; s < 16 && s < v.size(); ++s)
                dsp.setStep (a, s, v[s].getFloatValue());
            const auto c = juce::StringArray::fromTokens (pat.getProperty ("c" + juce::String (a)).toString(), " ", "");
            for (int s = 0; s < 16; ++s)
                dsp.setChance (a, s, s < c.size() ? c[s].getFloatValue() : 1.0f); // (older states: always)
            // the other pads' lines (older states: none, every pad plays line 1's rhythm)
            for (int l = 1; l < D::numPads; ++l)
            {
                const auto key = "l" + juce::String (l);
                if (! pat.hasProperty (key + "p" + juce::String (a)))
                    continue;
                const auto lv = juce::StringArray::fromTokens (pat.getProperty (key + "p" + juce::String (a)).toString(), " ", "");
                const auto lc = juce::StringArray::fromTokens (pat.getProperty (key + "c" + juce::String (a)).toString(), " ", "");
                for (int s = 0; s < 16; ++s)
                {
                    dsp.setLaneStep (l, a, s, s < lv.size() ? lv[s].getFloatValue() : 0.0f);
                    dsp.setLaneChance (l, a, s, s < lc.size() ? lc[s].getFloatValue() : 1.0f);
                }
            }
        }
    else
        dsp.setDefaultPatterns();

    std::array<bool, D::numPads> seen {};
    for (const auto& t : state)
    {
        if (! t.hasType ("sample"))
            continue;
        const int p = (int) t.getProperty ("pad", -1);
        if (p < 0 || p >= D::numPads)
            continue;
        juce::MemoryBlock mb;
        if (! mb.fromBase64Encoding (t.getProperty ("pcm16").toString()))
            continue;
        const auto n = mb.getSize() / 2;
        std::vector<float> x (n);
        const auto* d = static_cast<const juce::int16*> (mb.getData());
        for (size_t i = 0; i < n; ++i)
            x[i] = (float) d[i] / 32767.0f;
        setSample (p, std::move (x), (double) t.getProperty ("rate", 44100.0), t.getProperty ("name").toString());
        seen[(size_t) p] = true;
    }
    for (int p = 0; p < D::numPads; ++p)
        if (! seen[(size_t) p] && ! samples[(size_t) p].data.empty())
            clearSample (p);
}

//==============================================================================
void HandsUpProcessor::pushSample (int pad)
{
    getHandsUpDsp().setUserSample (pad, samples[(size_t) pad].data, samples[(size_t) pad].rate);
}

void HandsUpProcessor::setSample (int pad, std::vector<float> mono, double rate, const juce::String& name)
{
    pad = juce::jlimit (0, D::numPads - 1, pad);
    samples[(size_t) pad].data = std::move (mono);
    samples[(size_t) pad].rate = rate;
    sampleNames[(size_t) pad] = name;
    pushSample (pad);
}

void HandsUpProcessor::clearSample (int pad)
{
    setSample (pad, {}, 44100.0, {});
}

std::vector<float> HandsUpProcessor::chopSlice (const std::vector<float>& x, double rate, double sliceSeconds)
{
    const int hop = juce::jmax (16, (int) (0.005 * rate));
    const int n = (int) x.size();
    const int len = juce::jlimit (32, juce::jmax (32, n), (int) (sliceSeconds * rate));
    if (n <= len)
        return x;
    // energy of the first difference (the clicks of attacks weigh more than
    // the bass) per 5 ms window; the strongest jump is the transient
    std::vector<float> e ((size_t) (n / hop + 1), 0.0f);
    for (int i = 1; i < n; ++i)
    {
        const float d = x[(size_t) i] - x[(size_t) i - 1];
        e[(size_t) (i / hop)] += d * d;
    }
    int best = 0;
    float bestScore = -1.0f;
    const int lastStart = (n - len) / hop;
    for (int w = 1; w <= lastStart && w < (int) e.size(); ++w)
    {
        const float prev = 0.5f * (e[(size_t) w - 1] + (w >= 2 ? e[(size_t) w - 2] : e[(size_t) w - 1]));
        const float score = std::log ((e[(size_t) w] + 1.0e-9f) / (prev + 1.0e-9f)) * std::sqrt (e[(size_t) w]);
        if (score > bestScore)
        {
            bestScore = score;
            best = w;
        }
    }
    const int start = juce::jmax (0, best * hop - (int) (0.002 * rate));
    std::vector<float> out (x.begin() + start, x.begin() + juce::jmin (n, start + len));
    const int fi = juce::jmin ((int) out.size() / 4, (int) (0.002 * rate)), fo = juce::jmin ((int) out.size() / 2, (int) (0.010 * rate));
    for (int i = 0; i < fi; ++i)
        out[(size_t) i] *= (float) i / (float) fi;
    for (int i = 0; i < fo; ++i)
        out[out.size() - 1 - (size_t) i] *= (float) i / (float) fo;
    return out;
}

juce::Result HandsUpProcessor::loadSampleFile (int pad, const juce::File& file)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
    if (reader == nullptr)
        return juce::Result::fail (gk::tr ("Format audio inconnu", "Unknown audio format"));
    const bool chop = getSwitchParameter (D::chopSwitch).get();
    const double rate = reader->sampleRate > 0 ? reader->sampleRate : 44100.0;
    // CHOP looks through the first 60 s of a song; otherwise the sample's start
    const auto maxLen = (juce::int64) ((chop ? 60.0 : maxSampleSeconds) * rate);
    const int len = (int) juce::jmin (reader->lengthInSamples, maxLen);
    if (len < 16)
        return juce::Result::fail (gk::tr ("Fichier vide", "Empty file"));
    juce::AudioBuffer<float> b ((int) juce::jmin (2u, reader->numChannels), len);
    reader->read (&b, 0, len, 0, true, b.getNumChannels() > 1);
    auto mono = toMono (b, len);
    if (chop)
    {
        // a 1/8 note (half a beat) at the host's tempo
        const double bpm = juce::jlimit (40.0, 300.0, (double) getHandsUpDsp().telemetry.bpm.load());
        mono = chopSlice (mono, rate, 0.5 * 60.0 / bpm);
    }
    normalise (mono, 0.89f);
    setSample (pad, std::move (mono), rate, file.getFileNameWithoutExtension());
    return juce::Result::ok();
}

//==============================================================================
HandsUpProcessor::RenderSettings HandsUpProcessor::currentRenderSettings()
{
    RenderSettings rs;
    rs.bars = D::renderBarsFor (getChoiceParameter (D::renderBarsChoice).getIndex());
    rs.tailBars = D::renderTailBarsFor (getChoiceParameter (D::renderTailChoice).getIndex());
    rs.downlifter = getChoiceParameter (D::renderModeChoice).getIndex() == 1;
    const double bpm = getHandsUpDsp().telemetry.bpm.load();
    rs.bpm = bpm > 20.0 && bpm < 999.0 ? bpm : 124.0;
    rs.sampleRate = getSampleRate() > 0 ? getSampleRate() : 48000.0;
    return rs;
}

juce::String HandsUpProcessor::renderFileName (const juce::String& preset, double bpm, int bars)
{
    auto name = preset.removeCharacters ("\\/:*?\"<>|").replaceCharacter (' ', '_');
    if (name.isEmpty())
        name = "Build";
    const double r = std::round (bpm * 100.0) / 100.0;
    const auto b = std::abs (r - std::round (r)) < 1.0e-6 ? juce::String ((int) std::round (r)) : juce::String (r, 2);
    return "HandsUp_" + name + "_" + b + "bpm_" + juce::String (bars) + "bars.wav";
}

namespace
{
    juce::File& mySoundsOverride()
    {
        static juce::File f;
        return f;
    }
    const char* const audioPatterns = "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a";
} // namespace

juce::File HandsUpProcessor::mySoundsFolder()
{
    return mySoundsOverride() != juce::File() ? mySoundsOverride() : renderFolder().getChildFile ("My Sounds");
}

void HandsUpProcessor::setMySoundsFolderForTests (const juce::File& folder) { mySoundsOverride() = folder; }

bool HandsUpProcessor::isAudioFile (const juce::File& file)
{
    return file.hasFileExtension ("wav;aif;aiff;flac;ogg;mp3;m4a");
}

juce::Array<juce::File> HandsUpProcessor::mySounds()
{
    juce::Array<juce::File> out;
    const auto root = mySoundsFolder();
    if (! root.isDirectory())
        return out;
    for (const auto& f : root.findChildFiles (juce::File::findFiles, false, audioPatterns))
        out.add (f);
    for (const auto& d : root.findChildFiles (juce::File::findDirectories, false))
        for (const auto& f : d.findChildFiles (juce::File::findFiles, false, audioPatterns))
            out.add (f);
    std::sort (out.begin(), out.end(), [&root] (const juce::File& a, const juce::File& b)
    {
        return a.getRelativePathFrom (root).compareNatural (b.getRelativePathFrom (root)) < 0;
    });
    // (a menu stays usable)
    if (out.size() > 500)
        out.removeRange (500, out.size() - 500);
    return out;
}

juce::File HandsUpProcessor::addToMySounds (const juce::File& file)
{
    if (! file.existsAsFile() || ! isAudioFile (file))
        return {};
    const auto root = mySoundsFolder();
    if (file.isAChildOf (root))
        return file;
    if (! root.createDirectory())
        return {};
    auto target = root.getChildFile (file.getFileName());
    if (target.existsAsFile() && target.getSize() == file.getSize())
        return target;
    if (target.existsAsFile())
        target = target.getNonexistentSibling (false);
    return file.copyFileTo (target) ? target : juce::File();
}

juce::File HandsUpProcessor::renderFolder()
{
    return juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Hands Up");
}

namespace
{
/** The render's play head with a loop over its N bars (0: none). */
class RenderLoopHead final : public juce::AudioPlayHead
{
public:
    RenderLoopHead (const juce::AudioPlayHead& h, double loopBeats) : inner (h), beats (loopBeats) {}
    juce::Optional<PositionInfo> getPosition() const override
    {
        auto pos = inner.getPosition();
        if (pos.hasValue() && beats > 0.0)
        {
            pos->setIsLooping (true);
            pos->setLoopPoints (juce::AudioPlayHead::LoopPoints { 0.0, beats });
        }
        return pos;
    }

private:
    const juce::AudioPlayHead& inner;
    double beats;
};
} // namespace

void HandsUpProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    // AUTO RISE LOOP: the host's loop (PPQ), when it reports one
    bool looping = false;
    double start = 0.0, end = 0.0;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition(); pos.hasValue() && pos->getIsLooping())
            if (const auto lp = pos->getLoopPoints(); lp.hasValue())
            {
                looping = true;
                start = lp->ppqStart;
                end = lp->ppqEnd;
            }
    getHandsUpDsp().setHostLoop (looping, start, end);
    OneKnobProcessor::processBlock (buffer, midiMessages);
}

juce::AudioBuffer<float> HandsUpProcessor::renderOffline (const RenderSettings& rs, std::vector<HandsUpDsp::HitRecord>* hits)
{
    // a copy of this plug-in, same settings, samples and patterns
    juce::MemoryBlock state;
    getStateInformation (state);
    HandsUpProcessor copy (getPresets());
    copy.setStateInformation (state.getData(), (int) state.getSize());
    copy.getHypeParameter().setValueNotifyingHost (0.0f);

    const double sr = rs.sampleRate, spb = 60.0 / rs.bpm * sr; // samples per beat
    const double barBeats = 4.0;
    const auto total = (int) std::llround ((rs.bars + rs.tailBars) * barBeats * spb);
    const auto buildEnd = (double) rs.bars * barBeats * spb;
    const int gapIdx = copy.getChoice (D::gapChoice).getIndex();
    // the drop falls on bar N: the note ends a GAP before it
    const auto release = (int) std::llround (rs.downlifter ? buildEnd : buildEnd - D::gapBeatsFor (gapIdx) * spb);
    const bool autoRise = copy.getChoice (D::riseChoice).getIndex() != 0;
    const int note = rs.downlifter ? D::firstDownNote : D::firstBuildNote;

    juce::AudioProcessor::BusesLayout layout;
    layout.outputBuses.add (juce::AudioChannelSet::stereo());
    copy.setBusesLayout (layout);
    copy.setNonRealtime (true);
    constexpr int block = 256;
    copy.prepareToPlay (sr, block);
    gk::OfflinePlayHead head;
    head.bpm = rs.bpm;
    head.sampleRate = sr;
    head.playing = true;
    // AUTO RISE LOOP: the render's N bars are the loop (the build rises to bar N)
    RenderLoopHead looped (head, rs.downlifter ? 0.0 : rs.bars * barBeats);
    copy.setPlayHead (&looped);
    copy.getHandsUpDsp().hitLog = hits;

    juce::AudioBuffer<float> out (2, total);
    out.clear();
    juce::MidiBuffer midi;
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = juce::jmin (block, total - pos);
        midi.clear();
        if (pos == 0)
            midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 110), 0);
        if (release >= pos && release < pos + n)
            midi.addEvent (juce::MidiMessage::noteOff (1, note), release - pos);
        // no AUTO RISE: HYPE rises with the build (a render has no hand on the knob)
        if (! autoRise && ! rs.downlifter)
            copy.getHypeParameter().setValueNotifyingHost ((float) juce::jlimit (0.0, 1.0, pos / juce::jmax (1.0, buildEnd)));
        head.samplePosition = pos;
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
        copy.processBlock (view, midi);
    }
    copy.getHandsUpDsp().hitLog = nullptr;
    copy.setPlayHead (nullptr);
    copy.releaseResources();
    return out;
}

juce::MidiFile HandsUpProcessor::hitsToMidi (const std::vector<HandsUpDsp::HitRecord>& hits, double bpm, double sampleRate)
{
    constexpr int ppq = 960;
    const double samplesPerBeat = 60.0 / juce::jmax (1.0, bpm) * sampleRate;
    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60.0e6 / juce::jmax (1.0, bpm))), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
    for (const auto& h : hits)
    {
        const double at = (double) h.sample / samplesPerBeat * ppq;
        // the note lasts 90 % of the interval (1/32 when unknown: FREE), at most a 1/16
        const double len = juce::jlimit (12.0, ppq / 4.0, (h.interval > 0.0 ? h.interval * 0.9 : 0.125) * ppq);
        const auto vel = (juce::uint8) juce::jlimit (1, 127, juce::roundToInt (h.velocity * 127.0f));
        for (int p = 0; p < HandsUpDsp::numPads; ++p)
            if ((h.pads & (1 << p)) != 0)
            {
                seq.addEvent (juce::MidiMessage::noteOn (10, midiNoteForPad (p), vel), at);
                seq.addEvent (juce::MidiMessage::noteOff (10, midiNoteForPad (p)), at + len);
            }
    }
    seq.updateMatchedPairs();
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    file.addTrack (seq);
    return file;
}

juce::MidiFile HandsUpProcessor::buildToMidi (const RenderSettings& rs)
{
    // the same timing as renderOffline
    constexpr int ppq = 960;
    const double buildBeats = (double) rs.bars * 4.0;
    const int gapIdx = getChoice (D::gapChoice).getIndex();
    const double releaseBeat = rs.downlifter ? buildBeats : buildBeats - D::gapBeatsFor (gapIdx);
    const bool autoRise = getChoice (D::riseChoice).getIndex() != 0;
    const int note = rs.downlifter ? D::firstDownNote : D::firstBuildNote;

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::llround (60.0e6 / juce::jmax (1.0, rs.bpm))), 0.0);
    seq.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0.0);
    if (! autoRise && ! rs.downlifter)
    {
        // HYPE's rise, on the mod wheel: a value every 1/16
        for (double b = 0.0; b < releaseBeat; b += 0.25)
            seq.addEvent (juce::MidiMessage::controllerEvent (1, 1, juce::jlimit (0, 127, juce::roundToInt (127.0 * b / buildBeats))), b * ppq);
        seq.addEvent (juce::MidiMessage::controllerEvent (1, 1, 0), juce::jmax (0.0, releaseBeat) * ppq + 1.0);
    }
    seq.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 110), 0.0);
    seq.addEvent (juce::MidiMessage::noteOff (1, note), juce::jmax (1.0, releaseBeat * ppq));
    seq.updateMatchedPairs();
    juce::MidiFile file;
    file.setTicksPerQuarterNote (ppq);
    file.addTrack (seq);
    return file;
}

void HandsUpProcessor::startRender()
{
    if (rendering.exchange (true))
        return;
    renderThread->stopThread (1000);
    renderThread->settings = currentRenderSettings();
    renderThread->presetName = currentPresetName();
    renderThread->startThread();
}

juce::File HandsUpProcessor::getLastRender() const
{
    const juce::ScopedLock sl (renderLock);
    return lastRender;
}

juce::File HandsUpProcessor::getLastMidi() const
{
    const juce::ScopedLock sl (renderLock);
    return lastMidi;
}
} // namespace hu
