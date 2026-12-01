#pragma once

#include <groove_core/groove_core.h>

namespace bt
{
/** Sound design of one Boogie Trio preset (from its JSON). */
struct BoogieTrioPreset
{
    float baseDelayMs = 8.0f, chorusHz = 0.6f, chorusDepthMs = 2.5f, vibratoHz = 6.0f, vibratoDepthMs = 0.15f;
    float maxMix = 0.6f, wetHpfHz = 150.0f;

    // Extra effects (all 0 = off), growing with the knob from fxStart
    float fxStart = 0.3f;
    float feedback = 0.0f;                             // delay feedback (jet / flanger colour)
    float driftMs = 0.0f;                              // tape wow: slow random delay drift
    float tremoloDepth = 0.0f, tremoloBeats = 0.5f, tremoloStereoDeg = 180.0f; // tempo-synced tremolo / autopan
    float gateDepth = 0.0f, gateStepsPerBeat = 4.0f, gateDuty = 0.55f;         // tempo-synced chop
    float roomMix = 0.0f, roomSize = 0.6f, roomDamping = 0.5f;                  // reverb on the wet
    float toneDb = 0.0f;                               // high-shelf tilt of the wet (+ bright / - dark)
    float phaserMix = 0.0f, phaserBars = 2.0f, phaserFeedback = 0.4f;           // tempo-synced phaser on the wet

    static BoogieTrioPreset fromJson (const juce::var& root);
};

/** Values derived from the knob (before smoothing). */
struct BoogieTrioTargets
{
    float chorusDepthMs, vibratoDepthMs, mix, width;
    float fx; // 0..1 amount of the extra effects
};

/** The Boogie Trio wet path: a 70s string-machine triple chorus.

    Stereo output is "Wider" style (Alan, 2026-10-13): the centre stays the
    dry signal (phase and level untouched), the chorus voices go to the side
    channel, so the mono sum gives back the input exactly.

        in ─┬──────────────────────────────── dry (low end stays here, mono and clean) ─┐
            └─> 4th-order HPF ─> mono ─> 3 BBD-like voices (Hermite delays, chorus +    ├─> out
                vibrato LFOs at 0° / 120° / 240°) ─> [VINTAGE: 7 kHz LPF, soft tanh,     │
                input-gated hiss] ─> L / C / R panning ──────────────────────────────────┘

    Extra effects per preset (feedback, tape drift, tempo tremolo / gate, wet
    reverb, tone, wet phaser) grow with the knob from the preset's fxStart.

    out = x + mix · (voices − hpf(x)): with mix 0 the output is exactly the
    input, and the part of the spectrum below the HPF never leaves the dry
    path. No oversampling, no latency. */
class BoogieTrioDsp final : public gk::OneKnobEngine
{
public:
    static constexpr int numVoices = 3;
    static constexpr int maxChannels = 2;
    static constexpr int controlInterval = 8;
    static constexpr int vintageToggle = 0, wideToggle = 1;
    /** Choice 0: the chorus RATE, free (the knob) or locked to the tempo. */
    static constexpr int rateSyncChoice = 0;
    enum RateSync { rateFree, rateQuarterBar, rateHalfBar, rateOneBar, rateTwoBars, rateFourBars, numRateSyncs };
    /** Bars per chorus cycle for a RateSync (0: free). */
    static double barsFor (int rateSync) noexcept
    {
        constexpr double bars[numRateSyncs] { 0.0, 0.25, 0.5, 1.0, 2.0, 4.0 };
        return bars[juce::jlimit (0, numRateSyncs - 1, rateSync)];
    }
    /** Smoothing of the tremolo / gate gains and of the phaser's frequency:
        a loop jump or a transport start moves them in one sample otherwise. */
    static constexpr double motionSmoothSeconds = 0.003;
    /** The voices' shortest delay (ms): the modulations are scaled down
        together so that no voice reads closer than this. */
    static constexpr float minVoiceDelayMs = 0.5f;
    /** The "⋯" panel's knobs (OneKnobConfig::knobs order). Neutral at their
        defaults (the calibrated makeup holds); what they add grows with the
        knob like the chorus mix (0 = the input, bit-exact). */
    enum Knob { rateKnob, depthKnob, vibratoKnob, driftKnob,       // VOICES
                toneKnob, lowCutKnob, feedbackKnob, spaceKnob,     // COLOUR
                tremoloKnob, phaserKnob, mixKnob, widthKnob,       // MOTION
                numKnobs };
    static constexpr float knobDefaults[numKnobs] { 0.5f, 0.5f, 0.5f, 0.0f, 0.5f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.5f };
    static constexpr float voiceOffsetMs[numVoices] { -0.3f, 0.0f, 0.3f };
    static constexpr float widePan = 0.85f, narrowPan = 0.35f; // mono output only (legacy panning constants)
    static constexpr float sideGain = 1.6f;    // "Wider"-style side level at full knob (pronounced chorus)
    static constexpr float narrowSide = 0.55f; // side level without WIDE
    static constexpr float vintageLowpassHz = 7000.0f;
    static constexpr float vintageDriveDb = 3.0f;
    static constexpr float hissDbfs = -72.0f;

    static BoogieTrioTargets computeTargets (const BoogieTrioPreset& p, float amount) noexcept;

    // OneKnobEngine
    void setPresets (const gk::PresetManager& presets) override;
    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void setPreset (int index) override { presetIndex = juce::jlimit (0, (int) presets.size() - 1, index); }
    void setToggleValues (const float* const* perSample, int numToggles) override;
    void setKnobs (const float* values, int numKnobs) override;
    void setChoices (const int* indices, int numChoices) override { rateSync = numChoices > rateSyncChoice ? juce::jlimit (0, numRateSyncs - 1, indices[rateSyncChoice]) : 0; }
    void processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing) override;
    float getModulationPhase() const noexcept override { return modPhase.load (std::memory_order_relaxed); }

    /** Tests only: mutes the VINTAGE hiss (noise would mask clicks in the
        anti-zipper test; the hiss has its own test). */
    void setHissEnabledForTests (bool enabled) noexcept { hissEnabled = enabled; }

    /** VINTAGE hiss: this instance's noise (stacked instances must not hiss
        the same noise); the processor keeps it in the state. Message thread,
        before prepare / on state load (applied at the next reset). */
    void setHissSeed (std::uint32_t seed) noexcept { hissSeed.store (seed == 0u ? 1u : seed); }
    std::uint32_t getHissSeed() const noexcept { return hissSeed.load(); }
    /** The seed every instance used before 0.1.12 (old sessions keep it). */
    static constexpr std::uint32_t legacyHissSeed = 101u;

    /** Phase (0..1) of an LFO of `bars` bars, with the host's bar length
        (gk::lfo::phaseFromBeats assumes 4 beats a bar). */
    static double phaseFromBars (double beats, double bars, double beatsPerBar, double offsetCycles = 0.0) noexcept
    {
        return gk::dspmath::frac (beats / (beatsPerBar * juce::jmax (1.0e-3, bars)) + offsetCycles);
    }

    /** Vibrato LFO phase (0..1), for the UI (left hand on the neck). */
    float getVibratoPhase() const noexcept { return vibPhaseUi.load (std::memory_order_relaxed); }

private:
    void controlTick (float amount, const gk::BlockTiming& timing, int sampleOffset) noexcept;
    void applyRoomSettings() noexcept;

    std::vector<BoogieTrioPreset> presets;
    int presetIndex = 0;
    double sampleRate = 44100.0;
    int numChannels = 2;
    std::uint32_t counter = 0;

    std::array<float, numKnobs> knobs { knobDefaults[0], knobDefaults[1], knobDefaults[2], knobDefaults[3], knobDefaults[4], knobDefaults[5],
                                        knobDefaults[6], knobDefaults[7], knobDefaults[8], knobDefaults[9], knobDefaults[10], knobDefaults[11] };

    const float* toggleData[2] { nullptr, nullptr };
    int numToggleData = 0;

    gk::ModDelay line;
    std::array<gk::TptSvf, maxChannels> wetHpf, wetHpf2, vintageLpf;
    std::array<gk::PinkNoise, maxChannels> hiss { gk::PinkNoise (101u), gk::PinkNoise (202u) };
    std::atomic<std::uint32_t> hissSeed { legacyHissSeed };
    gk::EnvelopeFollower inputEnv;
    gk::Saturator saturator;

    double chorusPhase = 0.0, vibratoPhase = 0.0;
    gk::SmoothParam baseDelayMs, chorusDepthMs, vibratoDepthMs, chorusHz, vibratoHz, mix, width, hpfLogHz;

    // Extra effects
    gk::SmoothParam fxAmount, feedback, drift, tremolo, gate, roomMix, toneDb, phaserMix;
    float feedbackSample = 0.0f;
    std::array<float, numVoices> driftState {}, driftTarget {};
    int driftCountdown = 0;
    gk::testsignals::Rng driftRng { 4242u };
    std::array<gk::TptSvf, maxChannels> toneSplit;
    gk::TptSvf::Coeffs toneCoeffs;
    std::array<gk::AllpassPhaser<4>, maxChannels> phaser;
    std::array<gk::SmoothParam, maxChannels> phaserLogHz; // control rate
    std::array<gk::ControlRamp, maxChannels> phaserGain;  // per sample
    std::array<float, maxChannels> tremGain {}, gateGainState {};
    float motionCoeff = 1.0f;
    bool motionSnap = true;
    int rateSync = rateFree;
    double syncPull = 0.0; // chorus phase correction towards the grid, per sample
    double lastHpfHz = -1.0;
    float driftCoeff = 0.0f;
    float toneDbNow = 0.0f, toneGain = 1.0f;
    juce::Reverb room;
    int roomPreset = -1;
    juce::AudioBuffer<float> wetBuffer, highBuffer, roomBuffer;
    gk::TptSvf::Coeffs hpfCoeffs, hpfCoeffs2, lpfCoeffs;
    float hissGain = 0.0f;
    bool hissEnabled = true;

    std::atomic<float> modPhase { 0.0f }, vibPhaseUi { 0.0f };
};
} // namespace bt
