#pragma once

#include "HandsUpProcessor.h"

namespace hu
{
/** "Hype", the megaphone who hypes the party. His pose follows the build
    (read from the engine's telemetry, never from the audio itself):
      idle        sways on the tempo (standing, knees bent, standing, hop)
      build       pumps his arms harder and harder, bouncing on the roll's hits;
                  above 0.7 he shakes and puffs up
      gap         freezes, holding his breath
      drop        jumps, arms up, then lands with a huge smile
      downlifter  sits down and fans himself, then relieved, thumbs up
      countdown   the last 4 bars before an AUTO RISE drop: 4, 3, 2, 1 fingers
      pads        a pad played outside a build: claps for a clap, cheers for
                  a crash or a kick, raises his fist for the rest, points at you for
                  the user's sample
      the editor  a new preset: surprised, then points at you; GENERATE: his
                  fist; a render: hugs his record, then shows it; a file
                  dragged out or a sample dropped: thumbs up
      variety     every other drop: a surprised jump, then a laughing crouch;
                  every other 2-bar phrase at rest he points and raises his
                  fist; no music: shows off his record; bypass: asleep
    Sound waves, stars, sweat and the fan's breeze are drawn here in code,
    never in the sprites. Without the second sheet (hype_16..31) its poses
    fall back on the first sheet's; without any sprite a drawn megaphone
    stands in. */
class HypeMascot final : public gk::MascotComponent
{
public:
    HypeMascot (HandsUpProcessor& processor, gk::AudioFeatures& features, const gk::Palette& palette);
    static std::vector<juce::Image> loadFrames();
    /** Plays `frame` for `seconds` (at rest only: a build, a drop come first). */
    void react (int frame, double seconds) noexcept;

    // the sprite sheet's cells, row by row (spec section 11)
    enum Frame
    {
        standing, kneesBent, standing2, hop,
        pumpLow, pumpHigh, pumpFast, shaking,
        frozen, crouching, jumping, landing,
        sitting, fanning, relieved, thumbsUp,
        numPoses,
        // the second sheet
        countOne = numPoses, countTwo, countThree, countFour,
        clapOpen, clapShut, shoutOne, shoutTwo,
        fistUp, laughCrouch, pointYou, pointSide,
        asleep, surprised, recordHug, recordShow,
        numAllFrames
    };

protected:
    int chooseFrame (float macro, float bypass, bool musicOn) override;
    void paintCharacter (juce::Graphics& g, juce::Rectangle<float> figure, const juce::AffineTransform& animation) override;
    void paintBehind (juce::Graphics& g, const State& s, juce::Rectangle<float> figure) override;
    void paintOverlay (juce::Graphics& g, const State& s, juce::Rectangle<float> figure) override;

private:
    /** The stand-in until the sprites: pose `pose` drawn into `figure`. */
    static void drawMegaphone (juce::Graphics& g, juce::Rectangle<float> figure, int pose);
    /** A second-sheet pose -> the nearest first-sheet one when those frames are missing. */
    int available (int frame) const noexcept;
    /** The pose a pad hit asks for (by the pad's sound family), or -1. */
    int padReaction();

    HandsUpProcessor& proc;
    int lastHits = 0, lastDrops = 0, lastPhase = 0, pose = standing, padPose = -1, padFlip = 0;
    std::array<int, HandsUpDsp::numPads> lastPadHits {};
    double now = 0.0, hitTime = -10.0, dropTime = -10.0, downEndTime = -10.0, padTime = -10.0;
    int reactPose = -1, lastPreset = -1;
    double reactUntil = -10.0, presetTime = -10.0;
    bool wasRendering = false;
    std::array<juce::String, HandsUpDsp::numPads> lastSamples;
    float build = 0.0f;
    juce::Random rng { 42 };
};
} // namespace hu
