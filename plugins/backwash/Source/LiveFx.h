#pragma once
// The FX of the EFFECT page (Backwash 2), in real time on the swells only
// (the dry signal is never touched): the studio's FX, as a stream.
//
//   swell -> PITCH (two crossed grains) -> FILTER -> PHONE -> DRIVE -> LO-FI
//         -> + ECHO (on the tempo) -> + REVERB -> RAMP (into the hit)
//
// ON HIT off: the echo and reverb tails stop on the hit (5 ms), as the swell.
// No allocation in process(); everything is sized in prepare().

#include "Studio/StudioRender.h"

namespace bw
{
class LiveFx
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Once per block, before process (the settings, the tempo). */
    void setSettings (const studio::FxSettings& fx, double samplesPerBeat) noexcept;
    /** True when every effect is off and nothing rings any more. */
    bool isIdle() const noexcept { return idle; }

    /** In place, one block of wet signal. `progress`: per sample, 0 out of a
        swell, then 0..1 up to the hit. */
    void process (float* left, float* right, const float* progress, int numSamples) noexcept;

private:
    double sr = 44100.0;
    studio::FxSettings target;
    double spb = 22050.0;
    bool idle = true;
    int silentSamples = 0;

    // smoothed amounts (one-pole, ~20 ms)
    struct Smooth
    {
        float value = 0.0f, coeff = 0.001f;
        float next (float t) noexcept { value += (t - value) * coeff; return value; }
    };
    Smooth pitchMix, filterAmt, phoneAmt, driveAmt, lofiAmt, echoAmt, reverbAmt, rampAmt, tailGate;

    /** Pitch shifter: two taps sweeping a short delay (one grain), their
        windows crossed (sin^2 + cos^2 = 1). */
    struct Shifter
    {
        void prepare (double sampleRate, double grainSeconds);
        void reset() noexcept;
        void process (float& l, float& r, double ratio) noexcept;
        std::array<std::vector<float>, 2> buf;
        int mask = 0, write = 0;
        double phase = 0.0, grain = 2048.0;
    };
    Shifter pitchShifter, shimmerShifter;

    std::array<gk::TptSvf, 2> filterSvf;
    float lastFilter = 0.0f;
    gk::TptSvf::Coeffs filterCoeffs;
    std::array<gk::TptSvf, 4> phoneSvf;
    gk::TptSvf::Coeffs phoneHp, phoneLp;
    std::array<gk::TptSvf, 2> tapeLp;
    std::array<float, 2> dcIn {}, dcOut {};
    float holdL = 0.0f, holdR = 0.0f;
    double holdPhase = 0.0;

    // ECHO: two lines (left, right), up to 4 s
    std::array<std::vector<float>, 2> echoBuf;
    int echoMask = 0, echoWrite = 0;
    std::array<gk::TptSvf, 2> echoLp;
    gk::TptSvf::Coeffs echoLpCoeffs;

    // REVERB
    juce::Reverb reverb;
    int reverbTypeSet = -1;
    std::array<gk::TptSvf, 2> plateHp, darkLp;
    gk::TptSvf::Coeffs plateHpCoeffs, darkLpCoeffs;
    // per block: the echo's part, the reverb's input then output
    std::vector<float> echoL, echoR, revL, revR;
    int maxBlock = 0;
};
} // namespace bw
