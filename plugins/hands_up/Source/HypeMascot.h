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
    Sound waves, stars, sweat and the fan's breeze are drawn here in code,
    never in the sprites. Without the sprites (hype_0..15), a drawn
    megaphone stands in. */
class HypeMascot final : public gk::MascotComponent
{
public:
    HypeMascot (HandsUpProcessor& processor, gk::AudioFeatures& features, const gk::Palette& palette);
    static std::vector<juce::Image> loadFrames();

    // the sprite sheet's cells, row by row (spec section 11)
    enum Frame
    {
        standing, kneesBent, standing2, hop,
        pumpLow, pumpHigh, pumpFast, shaking,
        frozen, crouching, jumping, landing,
        sitting, fanning, relieved, thumbsUp,
        numPoses
    };

protected:
    int chooseFrame (float macro, float bypass, bool musicOn) override;
    void paintCharacter (juce::Graphics& g, juce::Rectangle<float> figure, const juce::AffineTransform& animation) override;
    void paintBehind (juce::Graphics& g, const State& s, juce::Rectangle<float> figure) override;
    void paintOverlay (juce::Graphics& g, const State& s, juce::Rectangle<float> figure) override;

private:
    /** The stand-in until the sprites: pose `pose` drawn into `figure`. */
    static void drawMegaphone (juce::Graphics& g, juce::Rectangle<float> figure, int pose);

    HandsUpProcessor& proc;
    int lastHits = 0, lastDrops = 0, lastPhase = 0, pose = standing;
    double now = 0.0, hitTime = -10.0, dropTime = -10.0, downEndTime = -10.0;
    float build = 0.0f;
    juce::Random rng { 42 };
};
} // namespace hu
