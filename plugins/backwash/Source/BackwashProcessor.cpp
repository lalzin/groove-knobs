#include "BackwashProcessor.h"
#include "Translations.h"
#include "BackwashEditor.h"
#include "BackwashBounce.h"
#include <BackwashPresets.h>

namespace bw
{
namespace
{
    /** The common "?" guide (gk::GuideOverlay, "# TITLE" sections) from the
        Backwash 2 guide (Translations.h), the same text as the studio's "?". */
    juce::String backwashGuide()
    {
        juce::String text;
        for (const auto& [title, body] : guideSectionsFr())
            text << (text.isEmpty() ? "" : "\n\n") << "# " << lang (title) << "\n" << lang (body);
        return text;
    }

    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = BW_PRODUCT_NAME;
        cfg.version = BW_VERSION_STRING;
        cfg.updateSlug = "backwash"; // key in lalzin.com/plugins/versions.json
        // The "?" guide: Backwash 2's own (French or English by the system
        // language, like the rest of Backwash 2), not scripts/guides
        cfg.guideFr = backwashGuide();
        cfg.guideEn = cfg.guideFr;
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.presets = std::move (presets);
        cfg.toggles = { { "long", "Long", "LONG" }, { "shimmer", "Shimmer", "SHIMMER" } };
        // LIVE: zero latency, the swells come from a memory of the last bar;
        // LOCK: freezes that memory. Global (a preset change keeps them).
        // On by default (Alan): zero latency, and the first bar heard is kept
        cfg.switches = { { "live", "Live (zero latency)", "LIVE", true }, { "lock", "Lock memory", "LOCK", true } };
        // Timing: swell length and which hits get one
        cfg.choices = { { "swell", "Swell length", "SWELL", { "PRESET", "1/4 BEAT", "1/2 BEAT", "1 BEAT", "2 BEATS", "1 BAR" }, 0 },
                        { "hits", "Swell on", "HITS", { "ALL", "1 2 3 4", "BEAT 1", "2 + 4", "LAST", "1 / 2 BARS" }, 0 } };
        cfg.knobLowLabel = "CALM";
        cfg.knobHighLabel = "TSUNAMI";
        cfg.engineAlwaysRuns = true;   // 2 s of history must always be there
        cfg.featuresFromOutput = true; // the UI follows what is heard, not what comes in
        cfg.tailSeconds = 0.1;
        // Backwash 2: the STUDIO on the right (captured phrase -> RISER / STUTTER WAVs)
        cfg.editorWidth = 860;
        cfg.editorHeight = 676; // (Backwash 2: the FX strip under each page)
        return cfg;
    }
} // namespace

gk::PresetManager BackwashProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { BWPresets::snare_swell_json, BWPresets::snare_swell_jsonSize },
        { BWPresets::vocal_suck_json, BWPresets::vocal_suck_jsonSize },
        { BWPresets::clap_rewind_json, BWPresets::clap_rewind_jsonSize },
        { BWPresets::ghost_pad_json, BWPresets::ghost_pad_jsonSize },
        { BWPresets::big_inhale_json, BWPresets::big_inhale_jsonSize },
        { BWPresets::reverse_echo_json, BWPresets::reverse_echo_jsonSize },
        { BWPresets::stutter_suck_json, BWPresets::stutter_suck_jsonSize },
        { BWPresets::dusty_tape_json, BWPresets::dusty_tape_jsonSize },
        { BWPresets::tape_dub_json, BWPresets::tape_dub_jsonSize },
        { BWPresets::heaven_rise_json, BWPresets::heaven_rise_jsonSize },
        { BWPresets::phone_call_json, BWPresets::phone_call_jsonSize },
        { BWPresets::dark_dive_json, BWPresets::dark_dive_jsonSize },
        { BWPresets::fuzz_slam_json, BWPresets::fuzz_slam_jsonSize },
    };
    gk::PresetManager pm;
    for (const auto& e : entries)
    {
        const auto r = pm.add (juce::String::fromUTF8 (e.data, e.size));
        jassertquiet (r.wasOk());
    }
    return pm;
}

BackwashProcessor::BackwashProcessor() : BackwashProcessor (loadBuiltInPresets()) {}

BackwashProcessor::BackwashProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<BackwashDsp>())
{
    getBackwashDsp().setLiveFxParams (&liveFx);
    // STUDIO, mode SWELL: an offline Backwash with this one's settings (message thread)
    studio.makeSwellRenderer = [this]
    {
        const auto request = bounce::requestFrom (*this);
        std::shared_ptr<BackwashProcessor> renderer (bounce::makeRenderer (request));
        return [request, renderer] (const studio::Take& take, studio::Span selection, bool original)
        {
            return bounce::renderTake (*renderer, request, take, selection, original);
        };
    };
}

void BackwashProcessor::setEditorPage (int page)
{
    page = page == 1 ? 1 : 0;
    editorPage.store (page);
    getBackwashDsp().setStudioMute (page == 1); // STUDIO: the live effect is off
}

void BackwashProcessor::presetChosen (int presetIndex)
{
    liveFx.applyPreset (getConfig().presets[presetIndex].json.getProperty ("liveFx", {}));
}

juce::String BackwashProcessor::grabTake()
{
    auto g = getBackwashDsp().capture.grab (studio::StudioState::grabBarsFor (studio.grabBars.getIndex()));
    if (g.error.isEmpty())
        studio.setTake (std::move (g.take));
    return g.error;
}

static constexpr int maxRecordBars = 8;

void BackwashProcessor::startRecord()
{
    recState = RecordStatus::waiting;
}

BackwashProcessor::RecordStatus BackwashProcessor::finishRecord (std::int64_t end)
{
    RecordStatus st;
    recState = RecordStatus::off;
    auto& ring = getBackwashDsp().capture;
    auto g = ring.copy (recStart, end, ring.now());
    if (g.error.isNotEmpty())
    {
        st.state = RecordStatus::failed;
        st.error = g.error;
        return st;
    }
    st.bars = g.take.bars;
    studio.setTake (std::move (g.take));
    st.state = RecordStatus::done;
    return st;
}

BackwashProcessor::RecordStatus BackwashProcessor::stopRecord()
{
    if (recState != RecordStatus::recording)
    {
        recState = RecordStatus::off;
        return {};
    }
    const auto& ring = getBackwashDsp().capture;
    const auto n = ring.now();
    auto end = n.sample;
    if (const auto br = ring.breakAfter (recStart); br >= 0)
        end = juce::jmin (end, br);
    if (end <= recStart) // stopped before the first bar line: nothing
    {
        recState = RecordStatus::off;
        return {};
    }
    return finishRecord (end);
}

BackwashProcessor::RecordStatus BackwashProcessor::pollRecord()
{
    RecordStatus st;
    st.state = recState;
    st.bars = maxRecordBars;
    if (! isRecording())
        return st;
    const auto& ring = getBackwashDsp().capture;
    const auto n = ring.now();
    const double samplesPerBar = n.samplesPerBeat * n.beatsPerBar;
    if (recState == RecordStatus::waiting)
    {
        if (! n.playing)
            return st;
        // from the next bar line
        const double nextBar = (std::floor (n.beat / n.beatsPerBar + 1.0e-9) + 1.0) * n.beatsPerBar;
        recStart = n.sample + (std::int64_t) std::llround ((nextBar - n.beat) * n.samplesPerBeat);
        recState = st.state = RecordStatus::recording;
    }
    // the playing stopped, jumped (a loop) or changed tempo
    if (const auto br = ring.breakAfter (recStart - 1); br >= 0)
    {
        if (br > recStart)
            return finishRecord (br); // keeps what was recorded up to there
        recState = RecordStatus::waiting; // before the first bar line: again from the next one
        st.state = recState;
        return st;
    }
    if (! n.playing)
        return finishRecord (n.sample);
    const auto done = n.sample - recStart;
    if (done < 0)
        return st; // bar 0: starting at the next bar line
    // the most a take holds: 8 bars (or 40 s)
    const auto most = (std::int64_t) juce::jmin (maxRecordBars * samplesPerBar, (bw::studio::CaptureRing::seconds - bw::studio::CaptureRing::marginSeconds) * ring.getSampleRate());
    if (done >= most)
        return finishRecord (recStart + most);
    st.bar = (int) (done / samplesPerBar) + 1;
    return st;
}

void BackwashProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    gk::OneKnobProcessor::processBlock (buffer, midi);
    getBackwashDsp().preview.process (buffer, buffer.getNumSamples()); // STUDIO: PLAY, over the output
}

void BackwashProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    gk::OneKnobProcessor::processBlockBypassed (buffer, midi);
    getBackwashDsp().preview.process (buffer, buffer.getNumSamples());
}

void BackwashProcessor::saveExtraState (juce::ValueTree& state)
{
    studio.save (state);
    liveFx.save (state, "liveFx");
    if (editorPage.load() != 0)
        state.setProperty ("page", editorPage.load(), nullptr);
    // The WAV chip's choices (only when changed: older states stay as they were)
    if (wavBars.load() != 1)
        state.setProperty ("wavBars", wavBars.load(), nullptr);
    if (wavWithDry.load())
        state.setProperty ("wavDry", true, nullptr);
    // The LIVE memory (one bar of mono audio, 16-bit): the first hits after
    // reopening the set already have their swell.
    const auto memory = getBackwashDsp().copyMemory();
    if (memory.empty())
        return;
    juce::MemoryBlock block (memory.size() * sizeof (std::int16_t));
    auto* pcm = static_cast<std::int16_t*> (block.getData());
    for (size_t i = 0; i < memory.size(); ++i)
        pcm[i] = (std::int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, memory[i]) * 32767.0f);
    state.setProperty ("liveMemory", block.toBase64Encoding(), nullptr);
}

void BackwashProcessor::loadExtraState (const juce::ValueTree& state)
{
    studio.load (state);
    liveFx.load (state, "liveFx");
    setEditorPage ((int) state.getProperty ("page", 0));
    const int bars = (int) state.getProperty ("wavBars", 1);
    wavBars.store (bars == 2 || bars == 4 ? bars : 1);
    wavWithDry.store ((bool) state.getProperty ("wavDry", false));
    if (! state.hasProperty ("liveMemory"))
        return;
    juce::MemoryBlock block;
    if (! block.fromBase64Encoding (state.getProperty ("liveMemory").toString()) || block.getSize() < 2)
        return;
    const auto* pcm = static_cast<const std::int16_t*> (block.getData());
    std::vector<float> memory (block.getSize() / sizeof (std::int16_t));
    for (size_t i = 0; i < memory.size(); ++i)
        memory[i] = (float) pcm[i] / 32767.0f;
    getBackwashDsp().loadMemory (std::move (memory));
}

juce::AudioProcessorEditor* BackwashProcessor::createEditor()
{
    return new BackwashEditor (*this);
}
} // namespace bw
