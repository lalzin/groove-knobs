#pragma once

#include <groove_core/groove_core.h>
#include "RollPattern.h"

namespace pp
{
/** Sound design of one Pew Pew preset (from its JSON). */
struct PewPreset
{
    enum class Osc { sine, triangle, square, fm, metal }; // metal: ring-modulated (bells, cowbells)
    Osc osc = Osc::sine;
    float baseHz = 130.8f, tuneOffset = 0.0f;              // note 60 = baseHz (+ tuneOffset semitones)
    float sweepOct = 1.2f, endOct = -0.4f, pitchTauMs = 35.0f; // the "pew"
    float decayMs = 340.0f, clickDb = -26.0f, velCurve = 1.3f, level = 1.0f;
    float lpHz = 2200.0f;                                   // square: 2nd-order low-pass
    float fmRatio = 1.41f, fmIndex = 3.0f, fmTauMs = 120.0f;  // FM
    float roomSize = 0.55f, damping = 0.4f, reverbMax = 0.45f, delayFeedback = 0.40f;
    // The disco "lazer" shape (from the reference, DECISIONS.md): a held note
    // that slides down at a steady rate instead of a fast exponential drop
    bool linearGlide = false;  // pitch: linear in octaves from start to end over glideMs
    float glideMs = 120.0f;
    float holdMs = 0.0f;       // amplitude: held at full level, then the decay
    float detuneCents = 0.0f, detuneMix = 0.0f; // second oscillator (beating, width)
    float drive = 0.0f;        // soft asymmetric saturation (2nd harmonic)
    float noise = 0.0f;        // band-passed noise in the hit (Simmons / syndrum snare), 0..1
    float wobble = 0.0f;       // vibrato on the tail (the flying saucer), 0..1
    float keyTrack = 1.0f;     // not in the JSON: the KEY TRACK knob (0 = every note at the base pitch)

    static PewPreset fromJson (const juce::var& root);
};

/** UI telemetry (lock-free). */
struct PewTelemetry
{
    std::atomic<int> triggerCounter { 0 };      // +1 per note-on
    std::atomic<float> lastTriggerVelocity { 0.0f };
    std::atomic<int> activeVoices { 0 };
    std::atomic<float> pitchPosition { 0.0f };  // newest voice: 0 = fEnd .. 1 = fStart
    std::atomic<std::int64_t> lastTriggerSample { -1 };
    std::atomic<std::int64_t> sampleClock { 0 };
    std::atomic<int> lastNote { -1 };            // the last note played (the WAV chip renders it)
    std::atomic<float> lastNoteVelocity { 0.8f };
};

/** One drum voice: oscillator + pitch glide ("pew") + exponential decay +
    "laser" click. One-shot: plays to the end of its envelope. */
class PewVoice
{
public:
    struct Start
    {
        const PewPreset* preset = nullptr;
        int note = 60;
        float velocity = 1.0f; // 0..1
        float amount = 0.6f;   // knob, smoothed
        bool up = false;       // UP: the glide rises instead of falling
        bool longer = false;   // LONG: hold and decay doubled
        double sampleRate = 48000.0;
        std::uint32_t seed = 1;
        std::int64_t order = 0;
    };

    void start (const Start& s) noexcept;
    /** Fades out over `samples` (stolen voice, panic) then frees itself. */
    void fadeOut (int samples) noexcept;
    /** pitchMul: the pitch bend (1 = none), applied live to the sounding voices. */
    float render (double pitchMul = 1.0) noexcept;
    bool isActive() const noexcept { return active; }
    bool isFading() const noexcept { return fadeLeft >= 0; }
    /** About how loud it is now (envelope, fades): which tail to give up. */
    float loudness() const noexcept;
    /** The last sample rendered (a tail given up: its click is smoothed away). */
    float lastOutput() const noexcept { return active ? lastOut : 0.0f; }
    std::int64_t getOrder() const noexcept { return order; }
    float pitchPosition() const noexcept;
    double frequency() const noexcept { return linear ? fBase * std::pow (2.0, octNow) : fEnd + glide; }

    static double baseFrequency (const PewPreset& p, int note) noexcept;

private:
    double oscillator (double ph, double inc, gk::TptSvf& filter) noexcept;
    gk::TptSvf lp2;
    PewPreset::Osc osc = PewPreset::Osc::sine;
    bool active = false;
    std::int64_t order = 0;
    double sr = 48000.0, phase = 0.0, modPhase = 0.0, phase2 = 0.0, ratio2 = 1.0, mix2 = 0.0;
    double fStart = 0.0, fEnd = 0.0, glide = 0.0, glideCoeff = 0.0;
    bool linear = false;
    double octNow = 0.0, octStep = 0.0, octEnd = 0.0, fBase = 0.0, driveK = 0.0, driveBias = 0.0, driveNorm = 1.0;
    int holdLen = 0;
    double env = 0.0, decayCoeff = 0.0, fmIndex = 0.0, fmCoeff = 0.0, fmRatio = 1.41;
    int attackLen = 48, n = 0, clickLen = 192, releaseLeft = -1, releaseLen = 240, fadeLeft = -1, fadeLen = 1;
    float gain = 0.0f, clickGain = 0.0f, lastOut = 0.0f;
    gk::TptSvf lp, clickHp;
    gk::TptSvf::Coeffs lpCoeffs, clickCoeffs;
    gk::testsignals::Rng rng, noiseRng;
    double metalPhase = 0.0;
    float noiseGain = 0.0f;
    double noiseEnv = 0.0, noiseCoeff = 0.0;
    gk::TptSvf noiseBp;
    gk::TptSvf::Coeffs noiseCoeffs;
    double wobbleSt = 0.0, wobbleInc = 0.0, wobblePhase = 0.0, wobbleEnv = 0.0, wobbleEnvStep = 0.0;
};

/** Pew Pew engine: 8-voice pool, ROOM (reverb) and ECHO (tempo delay) sends.

        MIDI ─> 8 voices ─> dry ─┬──────────────────────────────────┐
                                 ├─> 15 ms ─> reverb × room ────────┤
                                 └─> stereo ping-pong delay × echo ─┴─> out (safety clip in the processor)
*/
class PewPewDsp final : public gk::OneKnobEngine
{
public:
    static constexpr int numVoices = 8, numTails = 4;
    static constexpr int roomKnob = 0, echoKnob = 1, volumeKnob = 2, divChoice = 0;
    static constexpr int upToggle = 0, longToggle = 1, rollToggle = 2, modeChoice = 1; // mode: 0 multi, 1 solo
    static constexpr int waveChoice = 2; // 0 = the preset's oscillator, then sine, triangle, square, FM, metal
    /** The "⋯" panel's knobs (after VOL in OneKnobConfig::knobs, published
        after the choices). Every default leaves the preset as it was. */
    enum PanelKnob { tuneKnob = 3, decayKnob, glideKnob, detuneKnob,   // TOM
                     driveKnob, clickKnob, noiseKnob, toneKnob,        // COLOUR
                     wobbleKnob, spaceKnob, feedbackKnob, widthKnob,   // FX
                     velKnob, keyTrackKnob, hitsKnob, rushKnob,        // PLAY
                     bendKnob, humanKnob,                              // (added after: TOM's BEND, PLAY's roll HUMAN)
                     numKnobs };
    static constexpr float panelDefaults[numKnobs - tuneKnob] { 0.0f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.0f, 0.5f, 0.0f, 0.5f, 0.5f, 0.5f, 0.5f, 1.0f, 5.0f, 0.0f,
                                                                2.0f, 0.0f };
    /** HUMAN at 100 %: each repeat of a roll up to this far off pitch (random, either way). */
    static constexpr float maxHumanSemitones = 0.5f;
    /** ROLL: a note becomes this many sixteenths, each softer. */
    static constexpr int rollHits = 5;
    static constexpr float rollDecay = 0.72f;
    static constexpr double stealFadeSeconds = 0.002, panicFadeSeconds = 0.005, preDelaySeconds = 0.015,
                            maxDelaySeconds = 2.0, delayCrossfadeSeconds = 0.030, smoothSeconds = 0.030;

    /** A preset as the "⋯" knobs and WAVE change it (the knobs at their
        defaults: the preset itself). */
    static PewPreset applyPanel (const PewPreset& p, const float* knobs, int wave) noexcept;

    /** Delay division (index of the delayDiv choice) in beats. */
    static double divisionBeats (int index) noexcept;

    void setPresets (const gk::PresetManager& presets) override;
    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void setPreset (int index) override { presetIndex = juce::jlimit (0, (int) presets.size() - 1, index); }
    void setMidi (const juce::MidiBuffer& midi, int start, int numSamples) override;
    void setKnobs (const float* values, int n) override;
    void setChoices (const int* indices, int n) override
    {
        division = n > divChoice ? indices[divChoice] : 4;
        solo = n > modeChoice && indices[modeChoice] == 1;
        wave = n > waveChoice ? indices[waveChoice] : 0;
    }
    void setToggleValues (const float* const* perSample, int numToggles) override
    {
        numToggleData = juce::jmin (3, numToggles);
        for (int t = 0; t < numToggleData; ++t)
            toggleData[t] = perSample[t];
    }
    void processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing) override;

    PewTelemetry& getTelemetry() noexcept { return telemetry; }
    /** ROLL drawn by hand (message thread; the audio thread picks it up at
        its next block, lock-free). */
    void setRollPattern (const RollPattern& p) noexcept { rollShare.write (p); }
    const PewPreset& getPresetData (int index) const { return presets[(size_t) juce::jlimit (0, (int) presets.size() - 1, index)]; }

private:
    void noteOn (int note, float velocity, float amountNow, bool up, bool longer, float semitones = 0.0f);
    bool toggleAt (int toggle, int offset) const noexcept
    {
        return numToggleData > toggle && toggleData[toggle] != nullptr && toggleData[toggle][offset] >= 0.5f;
    }
    void panic();
    void moveToTail (PewVoice& v);
    void clearEffects();
    void renderVoices (float* out, int from, int to);

    std::vector<PewPreset> presets;
    int presetIndex = 0, appliedReverbPreset = -1, division = 4;
    bool solo = false; // SOLO: a new note cuts the sounding ones (2 ms)
    double sampleRate = 48000.0;
    int numChannels = 2;

    std::array<PewVoice, numVoices> voices;
    std::array<PewVoice, numTails> tails; // stolen voices, fading out
    std::int64_t noteOrder = 0;
    std::uint32_t seed = 1;

    const float* toggleData[3] { nullptr, nullptr, nullptr };
    int numToggleData = 0;

    // ROLL: pending repeats (sample clock of the next one, note, velocity, left)
    std::uint32_t humanSeed = 0x2545f491u;
    float humanOffset() noexcept; // HUMAN: a random pitch offset for a roll's repeat (semitones)
    bool wasPlaying = false;      // the transport, last block: a stop clears the rolls
    double rollBeatsPerSample = 0.0; // the tempo the rolls' steps are at
    float declick = 0.0f, declickCoeff = 0.99f; // a tail slot given up: its last value, fading out
    int panicFrom = 0;            // ALL SOUND OFF: where the effects' fade starts in this block
    struct Roll { std::int64_t next = 0; double step = 0.0, nextExact = 0.0, stepFactor = 1.0; int note = 60; float velocity = 1.0f; int left = 0, hit = 1; bool up = false, longer = false; };
    std::array<Roll, 16> rolls {};
    // the drawn ROLL: written by the message thread, copied here at each block
    RollPatternShare rollShare;
    RollPattern rollPattern;
    std::uint32_t rollPatternSeq = 0;

    const juce::MidiBuffer* midi = nullptr;
    int midiStart = 0, midiCount = 0;
    float room = 0.0f, echo = 0.0f, volumeDb = 0.0f;
    static std::array<float, numKnobs> defaultKnobs() noexcept
    {
        std::array<float, numKnobs> k {};
        for (int i = tuneKnob; i < numKnobs; ++i)
            k[(size_t) i] = panelDefaults[i - tuneKnob];
        return k;
    }
    std::array<float, numKnobs> knobs = defaultKnobs();
    int wave = 0;
    PewPreset voicePreset; // the preset with the panel applied (for the voices starting now)
    // MIDI controllers: the mod wheel raises PEW for new hits, the pitch bend
    // moves the sounding voices (+-2 semitones, 5 ms smoothing)
    float modWheel = 0.0f;
    double bendTarget = 0.0, bendNow = 0.0, bendCoeff = 0.0;
    float amountForHit() const noexcept;
    // TONE on the voices (high shelf), SPACE (room size), WIDTH (echo ping-pong)
    gk::TptSvf toneSplit;
    gk::TptSvf::Coeffs toneCoeffs;
    gk::SmoothParam toneGain, echoRight;
    float appliedRoomSize = -1.0f;

    // Effects
    juce::Reverb reverb;
    gk::IntegerDelay preDelay;
    juce::AudioBuffer<float> dry, revBuf;
    std::array<std::vector<float>, 2> delayLine;
    int delayWrite = 0, delayLen = 0;
    double delayTime = 0.0, delayTimeOld = 0.0;
    float delayFade = 1.0f, delayFadeStep = 0.001f;
    gk::TptSvf echoLpL, echoLpR;
    gk::TptSvf::Coeffs echoLp;
    gk::SmoothParam roomMix, echoMix, amountForVoices, feedback, volume;
    std::uint32_t counter = 0;
    bool amountReady = false;

    // Panic / reset with sound: everything fades out, then is cleared
    int panicLeft = -1, panicLen = 240;
    bool soundRecently = false;
    std::int64_t silentSamples = std::int64_t (1) << 40;

    PewTelemetry telemetry;
};
} // namespace pp
