#include "FrenchFilterProcessor.h"
#include "FrenchFilterGuide.h"
#include "FrenchFilterEditor.h"
#include <FrenchFilterPresets.h>

namespace ff
{
namespace
{
    gk::OneKnobConfig makeConfig (gk::PresetManager presets)
    {
        gk::OneKnobConfig cfg;
        cfg.productName = FF_PRODUCT_NAME;
        cfg.version = FF_VERSION_STRING;
        cfg.updateSlug = "french-filter"; // key in lalzin.com/plugins/versions.json
        cfg.guideFr = frenchFilterGuideFr(); // the "?" guide (FrenchFilterGuide.h, generated)
        cfg.guideEn = frenchFilterGuideEn();
        cfg.suiteName = GK_SUITE_NAME;
        cfg.companyName = GK_COMPANY_NAME;
        cfg.bipolar = true; // centre = neutral, left = low-pass side, right = high-pass side
        cfg.presets = std::move (presets);
        // FREE TAIL (off: the room is cut when the knob is back at the centre,
        // as on a DJM - see FrenchFilterDsp::beginHostBlock)
        cfg.switches = { { "freeTail", "Free tail", "TAIL", false },
                         // DROP (0.2.1): a momentary switch, shown by the editor (FrenchFilterProcessor::updateDrop)
                         { "drop", "Drop", "DROP", false, true } };
        // DROP AT (0.2.1): where DROP lands (appended options only)
        cfg.choices = { { "dropAt", "Drop at", "DROP AT", { "Beat", "Bar", "2 Bars" }, FrenchFilterProcessor::dropAtBar, true } };
        // the longest room (Dub Wash: size 0.95) falls by 60 dB in ~6.6 s after
        // a loud input (test "9. Tail"): 8 s
        cfg.tailSeconds = FrenchFilterProcessor::tailSeconds;
        return cfg;
    }
} // namespace

gk::PresetManager FrenchFilterProcessor::loadBuiltInPresets()
{
    struct Entry { const char* data; int size; };
    const Entry entries[] = {
        { FFPresets::filtered_disco_json, FFPresets::filtered_disco_jsonSize },
        { FFPresets::sunrise_sweep_json, FFPresets::sunrise_sweep_jsonSize },
        { FFPresets::muffled_club_json, FFPresets::muffled_club_jsonSize },
        { FFPresets::acid_disco_json, FFPresets::acid_disco_jsonSize },
        { FFPresets::touch_98_json, FFPresets::touch_98_jsonSize },
        { FFPresets::robot_funk_json, FFPresets::robot_funk_jsonSize },
        { FFPresets::sounds_better_json, FFPresets::sounds_better_jsonSize },
        { FFPresets::lady_groove_json, FFPresets::lady_groove_jsonSize },
        { FFPresets::space_json, FFPresets::space_jsonSize },
        { FFPresets::clean_cut_json, FFPresets::clean_cut_jsonSize },
        { FFPresets::sub_diver_json, FFPresets::sub_diver_jsonSize },
        { FFPresets::dub_wash_json, FFPresets::dub_wash_jsonSize },
        { FFPresets::stereo_swirl_json, FFPresets::stereo_swirl_jsonSize },
        { FFPresets::hard_pump_json, FFPresets::hard_pump_jsonSize },
        { FFPresets::crunch_loop_json, FFPresets::crunch_loop_jsonSize },
        { FFPresets::laser_riser_json, FFPresets::laser_riser_jsonSize },
        // build-ups / risers (0.1.12): appended, the earlier indices stay
        { FFPresets::soft_build_json, FFPresets::soft_build_jsonSize },
        { FFPresets::festival_build_json, FFPresets::festival_build_jsonSize },
        { FFPresets::barber_pole_json, FFPresets::barber_pole_jsonSize },
        { FFPresets::noise_wash_json, FFPresets::noise_wash_jsonSize },
        { FFPresets::snare_roll_json, FFPresets::snare_roll_jsonSize },
        { FFPresets::drop_ready_json, FFPresets::drop_ready_jsonSize },
    };

    gk::PresetManager pm;
    for (const auto& e : entries)
    {
        const auto r = pm.add (juce::String::fromUTF8 (e.data, e.size));
        jassertquiet (r.wasOk());
    }
    return pm;
}

FrenchFilterProcessor::FrenchFilterProcessor()
    : FrenchFilterProcessor (loadBuiltInPresets())
{
}

FrenchFilterProcessor::FrenchFilterProcessor (gk::PresetManager presets)
    : OneKnobProcessor (makeConfig (std::move (presets)), std::make_unique<FrenchFilterDsp>())
{
}

void FrenchFilterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto& dsp = getFrenchFilterDsp();
    updateDrop (buffer.getNumSamples());
    dsp.beginHostBlock();
    OneKnobProcessor::processBlock (buffer, midi);
    dsp.finishHostBlock (buffer, buffer.getNumSamples(), getBypassParameterObject().get());
}

void FrenchFilterProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    auto& dsp = getFrenchFilterDsp();
    updateDrop (buffer.getNumSamples());
    dsp.beginHostBlock();
    OneKnobProcessor::processBlockBypassed (buffer, midi);
    dsp.finishHostBlock (buffer, buffer.getNumSamples(), true);
}

void FrenchFilterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    preparedRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    OneKnobProcessor::prepareToPlay (sampleRate, samplesPerBlock);
}

void FrenchFilterProcessor::reset()
{
    OneKnobProcessor::reset();
    getFrenchFilterDsp().clearTail();
}

//== DROP ======================================================================
int FrenchFilterProcessor::dropLeadSamples() const noexcept
{
    // the glide, then the frame's dry / wet crossfade (slew-limited), + margin
    const double sr = preparedRate;
    return (int) std::ceil ((dropRampSeconds + getConfig().crossfadeMinSeconds) * sr) + 4;
}

double FrenchFilterProcessor::nextDropBoundary (double ppq, int dropAt, double beatsPerBar, double beatLength, double lastBarStart) noexcept
{
    beatsPerBar = juce::jmax (1.0e-3, beatsPerBar);
    beatLength = juce::jmax (1.0e-3, beatLength);
    double origin = 0.0, grid = beatLength;
    if (lastBarStart >= 0.0 && lastBarStart <= ppq + 1.0e-6)
        origin = lastBarStart;
    if (dropAt == dropAtBar)
        grid = beatsPerBar;
    else if (dropAt == dropAtTwoBars)
    {
        grid = 2.0 * beatsPerBar;
        // 2-bar phrases start on the odd bars (1, 3, 5... counted from 1)
        const auto barIndex = (juce::int64) std::llround (origin / beatsPerBar);
        if ((barIndex & 1) != 0)
            origin -= beatsPerBar;
    }
    // strictly after ppq (pressed on a boundary: the next one)
    const double k = std::floor ((ppq - origin) / grid + 1.0e-9) + 1.0;
    return origin + k * grid;
}

bool FrenchFilterProcessor::readTransport (double& ppq, double& beatsPerSample, double& beatsPerBar, double& beatLength, double& lastBarStart) const noexcept
{
    auto* head = getPlayHead();
    if (head == nullptr)
        return false;
    const auto pos = head->getPosition();
    if (! pos.hasValue() || ! pos->getIsPlaying())
        return false;
    const auto p = pos->getPpqPosition();
    const auto bpm = pos->getBpm();
    const double sr = preparedRate;
    if (! p.hasValue() || ! bpm.hasValue() || *bpm <= 0.0)
        return false;
    ppq = *p;
    beatsPerSample = *bpm / 60.0 / sr;
    beatsPerBar = 4.0;
    beatLength = 1.0;
    if (const auto sig = pos->getTimeSignature(); sig.hasValue() && sig->numerator > 0 && sig->denominator > 0)
    {
        beatLength = 4.0 / (double) sig->denominator;
        beatsPerBar = (double) sig->numerator * beatLength;
    }
    const auto bar = pos->getPpqPositionOfLastBarStart();
    lastBarStart = bar.hasValue() ? *bar : -1.0;
    return true;
}

void FrenchFilterProcessor::startDrop (int offset, float amount) noexcept
{
    dropArmed = false;
    dropArmedUi.store (false, std::memory_order_relaxed);
    if (juce::exactlyEqual (macroFor (amount), 0.0f))
        return; // already back at the centre (by hand)
    amountAtDrop.store (amount);
    holdAmount (offset, amountFor (0.0f), dropRampSeconds);
    dropCount.fetch_add (1, std::memory_order_relaxed);
    centrePending.store (true);
    dropMessenger.triggerAsyncUpdate();
}

void FrenchFilterProcessor::updateDrop (int numSamples) noexcept
{
    const float amount = juce::jlimit (0.0f, 1.0f, getAmountParameter().getValue());

    if (disarmRequested.exchange (false)) // a state was loaded
    {
        dropArmed = false;
        dropArmedUi.store (false, std::memory_order_relaxed);
        releaseAmountHold();
    }

    // A finished drop: the knob parameter reached the centre, or was moved
    // (by hand, by automation): the frame follows the parameter again.
    // (at the centre: once the glide is over, so it keeps its timing)
    if (isAmountHeld()
        && ((juce::exactlyEqual (macroFor (amount), 0.0f) && isAmountHoldSettled())
            || (! juce::exactlyEqual (macroFor (amount), 0.0f) && std::abs (amount - amountAtDrop.load()) > 1.0e-4f)))
        releaseAmountHold();

    // The switch: its rising edge arms (or cancels); then it goes back off
    const bool pressed = getDropParameter().get();
    bool edge = false;
    if (ignoreDropEdge.load())
    {
        if (! pressed)
            ignoreDropEdge.store (false);
    }
    else
        edge = pressed && ! lastDropPressed;
    lastDropPressed = pressed;
    if (pressed && (edge || ! resetSwitchPending.load()))
    {
        resetSwitchPending.store (true);
        dropMessenger.triggerAsyncUpdate();
    }

    double ppq = 0.0, bps = 0.0, bpb = 4.0, beatLen = 1.0, barStart = -1.0;
    const bool timed = (edge || dropArmed) && readTransport (ppq, bps, bpb, beatLen, barStart);
    const int dropAt = juce::jlimit (0, 2, getDropAtParameter().getIndex());

    if (edge)
    {
        if (dropArmed)
        {
            dropArmed = false; // pressed again: cancelled
            dropArmedUi.store (false, std::memory_order_relaxed);
            return;
        }
        if (juce::exactlyEqual (macroFor (amount), 0.0f) || isAmountHeld())
            return; // nothing to drop
        if (! timed)
        {
            startDrop (0, amount); // transport stopped / no position: now
            return;
        }
        dropArmed = true;
        armedDropAt = dropAt;
        dropBoundary = nextDropBoundary (ppq, dropAt, bpb, beatLen, barStart);
    }
    if (! dropArmed)
        return;
    if (! timed)
    {
        startDrop (0, amount); // the transport stopped while armed
        return;
    }
    // DROP AT changed, or the host jumped back (loop, relocation): new boundary
    const double grid = dropAt == dropAtBeat ? beatLen : (dropAt == dropAtBar ? bpb : 2.0 * bpb);
    if (dropAt != armedDropAt || dropBoundary - ppq > grid + 1.0e-6)
    {
        armedDropAt = dropAt;
        dropBoundary = nextDropBoundary (ppq, dropAt, bpb, beatLen, barStart);
    }
    // the boundary's sample: the first one at or after it
    const double boundarySample = std::ceil ((dropBoundary - ppq) / juce::jmax (1.0e-12, bps) - 1.0e-6);
    const double startAt = boundarySample - (double) dropLeadSamples();
    if (startAt < (double) numSamples)
    {
        startDrop ((int) juce::jlimit (0.0, (double) juce::jmax (0, numSamples - 1), startAt), amount);
        return;
    }
    dropArmedUi.store (true, std::memory_order_relaxed);
    dropBeatsLeftUi.store ((float) ((dropBoundary - ppq) / beatLen), std::memory_order_relaxed);
}

void FrenchFilterProcessor::applyDropActions()
{
    if (centrePending.exchange (false))
    {
        auto& amount = getAmountParameter();
        // (unless the knob was moved since: then it stays where it was put)
        if (std::abs (amount.getValue() - amountAtDrop.load()) <= 1.0e-4f && ! juce::exactlyEqual (macroFor (amount.getValue()), 0.0f))
        {
            amount.beginChangeGesture();
            amount.setValueNotifyingHost (amountFor (0.0f));
            amount.endChangeGesture();
        }
    }
    if (resetSwitchPending.exchange (false))
    {
        auto& drop = getDropParameter();
        if (drop.get())
        {
            drop.beginChangeGesture();
            drop.setValueNotifyingHost (0.0f);
            drop.endChangeGesture();
        }
    }
}

void FrenchFilterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // a saved "drop" (pressed when the state was saved) must not fire
    ignoreDropEdge.store (true);
    disarmRequested.store (true);
    OneKnobProcessor::setStateInformation (data, sizeInBytes);
    auto& drop = getDropParameter();
    if (drop.get())
        drop.setValueNotifyingHost (0.0f);
}

juce::AudioProcessorEditor* FrenchFilterProcessor::createEditor()
{
    return new FrenchFilterEditor (*this);
}
} // namespace ff
