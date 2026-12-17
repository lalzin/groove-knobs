#pragma once

#include "../SpotlightProcessor.h"

namespace sp
{
/** "Lumi", the little vintage stage light (Alan's poses, 2026-12-17;
    scripts/make_lumi_frames.sh). He follows the knob and the plugin's real
    state (Telemetry, AudioFeatures):
      - knob at 0: asleep, head nodding, a few "z";
      - knob leaving 0: opens an eye, wakes up, lights up;
      - knob up, a voice playing: sings into his microphone;
      - knob high, the host playing: dances on the beat (steps, then disco
        pointing), hands clapping over the head at the very top;
      - every "s" the de-esser cuts: squints;
      - the limiter squashing (> 3 dB): sweats, more and more;
      - a very loud attack: surprised jump (at most every 4 s);
      - a preset chosen: star eyes; the editor opening: waves hello;
      - bypass: turns his back, light off; back on: turns round and winks.
    Behind him the beam (width and light follow the knob); in it, above 70 %,
    floating sparkles, stars, notes and disco balls. Everything runs on the
    message thread from lock-free values. */
class LumiMascot final : public gk::MascotComponent
{
public:
    LumiMascot (SpotlightProcessor& processor, const gk::Palette& palette);

    static std::vector<juce::Image> loadFrames();
    static std::vector<juce::Image> loadParticles();

    // Frame roles (scripts/make_lumi_frames.sh)
    static constexpr int sleepA = 0, wakeA = 8, litA = 11, stepA = 16, pointA = 24, turnA = 32, hypeA = 40, singA = 48,
                         squintA = 56, sweatA = 64, surpriseA = 72, waveA = 80, starsA = 88, backA = 96, frontA = 104, numPoses = 112;

    /** What Lumi is doing (screenshots and tests). */
    enum class Act { sleep, wake, lit, sing, dance, hype, squint, sweat, surprise, wave, stars, turnAway, back, turnBack };
    Act getAct() const noexcept { return act; }

protected:
    int chooseFrame (float macro, float bypass, bool musicOn) override;
    void paintBehind (juce::Graphics& g, const State& s, juce::Rectangle<float> figure) override;
    void paintOverlay (juce::Graphics& g, const State& s, juce::Rectangle<float> figure) override;

private:
    int sequence (int first, int count, double fps, bool loop) const noexcept;
    void start (Act a) noexcept;

    SpotlightProcessor& proc;
    std::vector<juce::Image> particles;
    Act act = Act::wave;
    double actSince = 0.0, lastTime = 0.0, lastSurprise = -10.0, squintUntil = -1.0;
    std::uint32_t lastSibilants = 0, lastTransients = 0;
    int lastPreset = -1;
    bool wasBypassed = false, wasAsleep = true, started = false;
    float beam = 0.0f; // smoothed knob for the beam
};
} // namespace sp
