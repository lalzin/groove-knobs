#pragma once
// HANDS UP - the engine.
//
// Any key starts a build (C3 and up) or a DOWNLIFTER (below C3): the roll plays the pads on the host's
// grid and speeds up (RAMP), or keeps a division (FIXED), a rate (FREE) or a
// 16-step pattern (SEQ). The build value (HYPE, or AUTO RISE's curve) drives
// five effects: high-pass, pitch, reverb (+ echo), noise whoosh, supersaw
// riser. Releasing the notes is the drop: the sources and the riser are cut
// in 5 ms, an optional GAP of silence, an optional IMPACT on the beat, the
// reverb and echo tails ring on through a closing low-pass. DROP ON BAR moves
// the drop to the next bar line. C2 to B2: the same in DOWNLIFTER (the curve
// goes down). Latency 0; nothing allocates on the audio thread.
//
// The whole keyboard plays: from C3 (middle C, 60) up, a build; below, a
// downlifter; the pads switched on play. The key's name is the riser's note
// when KEY is NOTE (the default): play in your track's key. Several notes
// held: one build; the drop comes when the last one is released.
//
// The riser plays the key: C3 to B3 (C2 to B2 for a downlifter) are OCTAVE,
// each octave up or down moves it; another key pressed while holding glides
// to it (and back to the one still held). Pressure (channel or poly
// aftertouch) and the mod wheel push the build on top of HYPE / AUTO RISE.
// RELEASE FX (CUT, ECHO, BRAKE, SPIN) is what the build's sound does at the
// drop; a pad held in the window rolls on the host's grid (PAD ROLL), on its
// own, like an effect unit's pads.

#include <groove_core/groove_core.h>
#include "HypeMap.h"
#include "RollEngine.h"
#include "SoundBank.h"

namespace hu
{
class HandsUpDsp final : public gk::OneKnobEngine
{
public:
    static constexpr int numPads = 4;
    static constexpr int padKnobs = 5; // pitch, decay, tone, gain, pan

    // OneKnobConfig::knobs order
    enum Knob
    {
        swingKnob, humanKnob, freeRateKnob, volumeKnob,
        hpfAmountKnob, pitchDepthKnob, reverbAmountKnob, noiseAmountKnob, riserAmountKnob,
        velStartKnob, velEndKnob, reverbSizeKnob, reverbDecayKnob, riserVoicesKnob, riserDetuneKnob, riserOctaveKnob,
        firstPadKnob, // pad p, knob k: firstPadKnob + p * padKnobs + k
        pumpKnob = firstPadKnob + numPads * padKnobs, // PUMP: the riser, the noise and the reverb duck on every hit
        riserLevelKnob, noiseLevelKnob, impactLevelKnob, // MIX (dB)
        firstStartKnob, // START of each effect (FILTER, PITCH, REVERB, NOISE, RISER): + effect
        numKnobs = firstStartKnob + 5
    };
    enum PadKnob { padPitch, padDecay, padTone, padGain, padPan };
    static constexpr int padKnob (int pad, PadKnob k) noexcept { return firstPadKnob + pad * padKnobs + (int) k; }

    // OneKnobConfig::choices order
    enum Choice
    {
        riseChoice, riseShapeChoice, rollChoice, rampStyleChoice, rampFromChoice, rampTopChoice, fixedDivChoice, feelChoice,
        gapChoice, impactChoice, downLengthChoice, seqPatternChoice,
        hpfCurveChoice, pitchCurveChoice, reverbCurveChoice, noiseCurveChoice, riserCurveChoice,
        firstPadSoundChoice, // + pad
        renderBarsChoice = firstPadSoundChoice + numPads, renderTailChoice, renderModeChoice,
        seqLengthChoice, // the sequencer: 16 steps (one pattern), 32 (two chained), 64 (all four)
        riserKeyChoice,  // the riser's note: NOTE (the key played), C .. B
        riserTypeChoice, // SUPERSAW, SQUARE, SINE, SIREN, HOOVER, PULSE, CHORD, ORGAN, WOBBLE, LASER
        noiseTypeChoice, // WASH, SWEEP, DARK, GATED
        releaseFxChoice, // what the build's sound does at the drop: CUT, ECHO (out), BRAKE (a turntable stop), SPIN (a backspin)
        padRollChoice,   // a pad held in the window rolls at: 1/4, 1/8, 1/16, 1/32, 1/8T
        numChoices
    };

    // OneKnobConfig::switches order
    enum Switch
    {
        dropOnBarSwitch, keepTailsSwitch, seqSwitch,
        hpfSwitch, pitchSwitch, reverbSwitch, noiseSwitch, riserSwitch,
        firstPadSwitch, // + pad
        chopSwitch = firstPadSwitch + numPads,
        numSwitches
    };

    enum class Phase { idle, building, pending, gap, tails, down };

    /** AUTO RISE choices: Off, 1, 2, 4, 8, 16 bars, LOOP (appended: the
        host's loop, from the note to the loop's end; 8 bars without a loop). */
    static constexpr int riseLoopIndex = 6, riseLoopFallbackBars = 8;
    static int riseBarsFor (int index) noexcept
    {
        static constexpr int bars[] = { 0, 1, 2, 4, 8, 16, riseLoopFallbackBars };
        return bars[juce::jlimit (0, riseLoopIndex, index)];
    }
    static int downBarsFor (int index) noexcept { return 1 << juce::jlimit (0, 2, index); } // 1, 2, 4
    static double gapBeatsFor (int index) noexcept
    {
        static constexpr double g[] = { 0.0, 0.25, 0.5, 1.0 };
        return g[juce::jlimit (0, 3, index)];
    }
    static int seqLengthFor (int index) noexcept { return 16 << juce::jlimit (0, 2, index); } // 16, 32, 64
    static int renderBarsFor (int index) noexcept { return 2 << juce::jlimit (0, 3, index); } // 2, 4, 8, 16
    static double renderTailBarsFor (int index) noexcept
    {
        static constexpr double t[] = { 0.0, 1.0, 2.0, 4.0 };
        return t[juce::jlimit (0, 3, index)];
    }

    /** MIDI notes (C3 = 60, as in Ableton): from splitNote up, a build; below,
        a downlifter. firstBuildNote / firstDownNote: the notes RENDER plays (C3, C2: the riser in OCTAVE). */
    static constexpr int splitNote = 60, firstBuildNote = 60, firstDownNote = 48;
    enum RiserType { riserSupersaw, riserSquare, riserSine, riserSiren, riserHoover, riserPulse, riserChord, riserOrgan, riserWobble, riserLaser, numRiserTypes };
    enum NoiseType { noiseWash, noiseSweep, noiseDark, noiseGated, numNoiseTypes };
    enum ReleaseFx { releaseCut, releaseEcho, releaseBrake, releaseSpin, numReleaseFx };
    static double padRollBeatsFor (int index) noexcept
    {
        static constexpr double d[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0 };
        return d[juce::jlimit (0, 4, index)];
    }
    /** The riser's pitch for a key (semitones above C0), OCTAVE being C3..B3
        for a build and C2..B2 for a downlifter. */
    static double riserSemisFor (int note, int octave) noexcept
    {
        const int home = note < splitNote ? firstDownNote : splitNote;
        return juce::jlimit (12.0, 96.0, (double) (octave * 12 + note - home));
    }
    static constexpr int maxVoices = 64;
    static constexpr int userSound = sounds::count; // a pad's "User sample"

    HandsUpDsp();
    void setPresets (const gk::PresetManager&) override {}
    void prepare (double sampleRate, int maxBlockSize, int numChannels) override;
    void reset() override;
    int getLatencySamples() const override { return 0; }
    void setPreset (int) override {}
    void setMidi (const juce::MidiBuffer& midi, int start, int numSamples) override;
    void setKnobs (const float* values, int n) override;
    void setChoices (const int* indices, int n) override;
    void setSwitches (const bool* on, int n) override;
    void processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing) override;

    const RollSettings& getSettings() const noexcept { return settings; }

    /** PAD ROLL: the pads held in the window (bit p = pad p), message thread. */
    void setPadHold (int mask) noexcept { padHold.store (mask, std::memory_order_relaxed); }
    int getPadHold() const noexcept { return padHold.load (std::memory_order_relaxed); }

    // --- the sequencer's 4 patterns (16 velocities each, 0 = rest; and each
    // step's chance to play, 0..1): written by the message thread, read by
    // the audio thread. LENGTH chains them: 32 steps = the pattern and the
    // next one, 64 = all four from the chosen one.
    // Since 12/2026 each pad has its own line (its own rhythm): lanes[pad][pattern][step].
    // The calls without a lane: setStep / setChance / fillPattern / generatePattern
    // write every line (an older session, an older preset: every pad plays the
    // same rhythm, as before); getStep / getChance read line 1.
    std::array<std::array<std::array<std::atomic<float>, 16>, 4>, numPads> patterns, chances;
    void setStep (int pattern, int step, float velocity) noexcept;
    float getStep (int pattern, int step) const noexcept;
    void setChance (int pattern, int step, float chance) noexcept;
    float getChance (int pattern, int step) const noexcept;
    void setLaneStep (int lane, int pattern, int step, float velocity) noexcept;
    float getLaneStep (int lane, int pattern, int step) const noexcept;
    void setLaneChance (int lane, int pattern, int step, float chance) noexcept;
    float getLaneChance (int lane, int pattern, int step) const noexcept;
    void randomisePattern (int pattern, juce::Random& rng) noexcept; // = generatePattern (GROOVE)
    /** The step generator: a new pattern in a style (the first step always
        plays). FOUR: on the beats; GALLOP; BROKEN: syncopated; TRAP: clusters
        of hits; CRESCENDO: every step, the velocity rising over the bar;
        GROOVE: random, accents on the beats. The ghost notes of GROOVE,
        BROKEN and TRAP get a chance below 100 %: the pattern breathes.
        With every line (lane -1): line 1 gets the style, line 2 the
        backbeat (2 and 4, a few pickups), line 3 a fill at the end of the
        bar, line 4 rare accents. */
    enum GenStyle { genGroove, genFour, genGallop, genBroken, genTrap, genCrescendo, numGenStyles };
    void generatePattern (int pattern, int style, juce::Random& rng) noexcept;
    void generateLane (int lane, int pattern, int style, juce::Random& rng) noexcept;
    /** Every step off (on = false) or on at full velocity; every chance 100 %. */
    void fillPattern (int pattern, bool on) noexcept;
    void fillLane (int lane, int pattern, bool on) noexcept;
    /** Line `from` copied to line `to` (the 4 patterns). */
    void copyLane (int from, int to) noexcept;
    void setDefaultPatterns() noexcept;

    // --- user samples (a file dropped on a pad): message thread
    /** Gives pad `pad` a mono sample at `fileRate` (empty: none); the audio
        thread takes it at its next block. The old one is freed here, later. */
    void setUserSample (int pad, std::vector<float> mono, double fileRate);
    bool hasUserSample (int pad) const noexcept;

    /** The host's loop (PPQ), read by the processor before every block
        (audio thread). AUTO RISE LOOP builds to its end. */
    void setHostLoop (bool looping, double startPpq, double endPpq) noexcept
    {
        hostLoopOn = looping && std::isfinite (startPpq) && std::isfinite (endPpq) && endPpq - startPpq > 1.0e-3;
        hostLoopStart = startPpq;
        hostLoopEnd = endPpq;
    }

    /** For the UI (and tests): read from any thread. */
    struct Telemetry
    {
        std::atomic<int> hits { 0 };                  // hits since the start
        std::array<std::atomic<int>, numPads> padHits {}; // per pad (the pad's light)
        std::atomic<float> progress { 0.0f };         // the build's progress, 0..1
        std::atomic<float> build { 0.0f };            // the build value the effects follow
        std::atomic<float> lastVelocity { 0.0f };
        std::atomic<float> intervalBeats { 0.0f };
        std::atomic<float> barsLeft { -1.0f };        // bars before the drop (-1: unknown)
        std::atomic<int> phase { 0 };                 // Phase
        std::atomic<int> drops { 0 };                 // drops so far (the mascot jumps)
        std::atomic<int> step { -1 };                 // the sequencer's step (0..15)
        std::atomic<int> seqPattern { 0 };           // the pattern that step is in (LENGTH chains them)
        std::atomic<bool> building { false };
        std::atomic<float> bpm { 120.0f };            // the host's tempo (RENDER, CHOP)
        std::atomic<std::int64_t> sampleClock { 0 };
        std::atomic<std::int64_t> lastDropSample { -1 }; // sample of the last drop (tests)
        std::atomic<std::int64_t> lastCutSample { -1 };
        std::atomic<float> riserHz { 0.0f };          // the riser's note now (glide included; tests)
        std::atomic<float> pressure { 0.0f };         // aftertouch / mod wheel, 0..1
        std::atomic<int> padRollHits { 0 };           // PAD ROLL's hits
        std::atomic<int> riseLoop { 0 };              // AUTO RISE LOOP: 0 not chosen, 1 the host's loop, 2 no loop (8 bars)
        std::atomic<float> hostLoopBars { 0.0f };     // the host's loop length in bars (riseLoop 1)
    } telemetry;

    /** Tests: every hit (sample position since prepare, velocity, interval,
        pads mask) goes here, within its reserved capacity (never allocates). */
    struct HitRecord
    {
        std::int64_t sample;
        float velocity;
        double interval;
        int pads = 1;
    };
    std::vector<HitRecord>* hitLog = nullptr;

private:
    struct Voice
    {
        const float* data = nullptr; // null = free
        int length = 0;
        double pos = 0.0, rate = 1.0;
        float gain = 0.0f, left = 1.0f, right = 1.0f, env = 1.0f, envMul = 1.0f;
        int pad = 0;
        bool damped = false;
    };
    struct PadSettings
    {
        bool on = false;
        int sound = 0;
        float pitch = 0.0f, decay = 1.0f, tone = 0.0f, gainDb = 0.0f, pan = 0.3f;
    };
    struct UserSlot
    {
        std::vector<float> current, pending; // current: the audio thread's
        double rate = 44100.0, pendingRate = 44100.0;
        std::atomic<bool> hasPending { false }, hasData { false };
        juce::SpinLock lock; // the audio thread only tries it
    };
    struct Smooth
    {
        float y = 0.0f, a = 0.0f;
        bool init = false;
        float next (float target) noexcept
        {
            if (! init)
            {
                y = target;
                init = true;
            }
            return y += (target - y) * a;
        }
    };

    void handleMidi (const juce::MidiMessage& m, double beat, double bps, bool playing, std::int64_t sampleNow) noexcept;
    void startBuild (double beat, bool playing, bool down, int note) noexcept;
    void release (double beat, double bps, std::int64_t sampleNow) noexcept;
    void cutSources (std::int64_t sampleNow) noexcept;
    void triggerHit (float velocity, int mask) noexcept;
    void setRiserTarget (int note, bool jump) noexcept;
    double riseLoopTarget (double beat, bool playing, double bpb) const noexcept;
    void retargetRise (double beat, bool playing, double bpb) noexcept;
    double riseLoopProgress (double beat) const noexcept;
    int padsSwitchedOn() const noexcept;
    void renderBank();
    const float* padData (int pad, int& length, double& rateK) const noexcept;

    double sampleRate = 44100.0, bankRate = 0.0;
    std::array<std::vector<float>, sounds::count> bank;
    std::array<std::vector<float>, sounds::numImpacts> impacts;
    std::array<UserSlot, numPads> user;
    std::array<Voice, maxVoices> voices {};
    std::array<PadSettings, numPads> pads {};
    std::array<int, numPads> padHitCount {};
    RollEngine roll;
    RollSettings settings;
    std::array<float, 64> stepCopy {};
    std::array<std::array<float, 64>, numPads> laneCopy {}, laneChanceCopy {};
    std::uint32_t laneRng = 0x2545F491u;
    int seqLength = 16, riserKey = 0, riserType = 0, noiseType = 0, releaseFx = 0, padRollIndex = 2;
    int lastNote = 60;
    double glideSemis = 36.0, glideTarget = 36.0, glideCoef = 0.001;
    float atTarget = 0.0f, modTarget = 0.0f, pressure = 0.0f, pressureCoef = 0.01f;
    // RELEASE FX
    bool braking = false, spinning = false;
    double brakeT = 0.0, brakeLen = 1.0, spinT = 0.0, spinLen = 1.0, spinPos = 0.0;
    float sourceStep = 0.0f, echoFeedback = 0.45f;
    int echoOutLeft = 0, echoHoldLeft = 0;
    std::vector<float> capL, capR; // the last 2 s of the build's sound (SPIN plays it backwards)
    int capPos = 0;
    // PAD ROLL
    std::atomic<int> padHold { 0 };
    int padRollPrev = 0;
    std::int64_t padRollIdx = 0;
    double sirenPhase = 0.0;
    float gateEnv = 0.0f;
    std::array<gk::TptSvf, 2> noiseBp;
    float pumpAmount = 0.0f, pumpEnv = 0.0f, pumpLevel = 0.0f, pumpAttack = 0.1f;
    std::vector<float> duckBuf;

    // knobs / choices / switches
    float hpfAmount = 1.0f, pitchDepth = 12.0f, reverbAmount = 1.0f, noiseAmount = 1.0f, riserAmount = 1.0f;
    float reverbSize = 0.7f, reverbDecay = 0.8f, riserDetune = 0.4f;
    int riserVoices = 7, riserOctave = 3;
    int riseShape = 0, gapIndex = 0, impact = 0, downLength = 1, seqPattern = 0;
    std::array<int, 5> curves { 1, 0, 0, 1, 0 };
    std::array<float, 5> fxStart {};
    float riserLin = 2.0f, noiseLin = 1.0f, impactLin = 1.0f;
    bool dropOnBar = false, keepTails = false, seqOn = false, chop = false;
    // AUTO RISE LOOP: the build runs from riseOrigin (virtual: moved so that a
    // new loop end keeps the progress where it is) to riseEnd; riseWanted: the end asked
    bool riseLoop = false, riseLoopLive = false, hostLoopOn = false;
    double hostLoopStart = 0.0, hostLoopEnd = 0.0;
    static constexpr double minRiseBeats = 0.25; // the shortest LOOP build (a loop end just ahead)
    double riseOrigin = 0.0, riseEnd = 0.0, riseWanted = 0.0, lastBlockEnd = 0.0;
    bool haveLastBlock = false;
    std::array<bool, 5> fxOn { true, true, true, true, true };

    // the build / drop state
    Phase phase = Phase::idle;
    bool downMode = false, playingNow = false;
    std::array<int, 16> held {};
    int numHeld = 0, padMask = 1;
    // HYPE alone: turned up from rest it builds (a hand or automation on the
    // knob), back to rest it drops; hypePrev < 0: not read yet (no build on load)
    bool knobBuild = false;
    float hypePrev = -1.0f;
    static constexpr float knobBuildOn = 0.03f, knobBuildOff = 0.015f;
    double buildOrigin = 0.0, cutBeat = 0.0, dropBeat = 0.0, dropAtBeat = -1.0e9, buildValue = 0.0, lastBpm = 120.0;
    double impactStartBeat = 0.0;
    bool impactPending = false;
    const float* impactData = nullptr;
    int impactLength = 0, impactPos = -1;

    // gains (5 ms ramps)
    float sourceGain = 1.0f, sourceTarget = 1.0f, tailsGain = 1.0f, tailsTarget = 1.0f, rampStep = 0.0f;
    float dampCoef = 0.999f;
    float limEnv = 0.0f, limRelease = 0.9999f;
    static constexpr float limCeiling = 0.84f; // -1.5 dBFS

    // effects
    std::array<gk::TptSvf, 2> hpf, tailsLp;
    std::array<std::array<gk::TptSvf, 2>, numPads> padFilters;
    gk::TptSvf::Coeffs hpfC, tailsC, noiseBpC;
    std::array<gk::TptSvf::Coeffs, numPads> padC;
    std::array<int, numPads> padFilterMode {}; // 0 flat, 1 low-pass, 2 high-pass
    Smooth sHpf, sPitch, sMix, sNoise, sNoiseCut, sRiser, sRiserRatio, sRiserCut, sEcho, sTailsCut;
    std::array<double, 7> riserPhase {}, riserSub {};
    double wobblePhase = 0.0;
    std::array<float, 2> riserLp {}, noiseLp {};
    std::uint32_t noiseRng = 0x12345u;
    juce::Reverb reverb;
    float appliedRoom = -1.0f;
    std::vector<float> echoL, echoR;
    int echoPos = 0;
    float echoLpL = 0.0f, echoLpR = 0.0f;
    std::vector<float> preL, preR, sendL, sendR, echoSendBuf;

    const juce::MidiBuffer* midi = nullptr;
    int midiStart = 0, midiCount = 0;
};
} // namespace hu
