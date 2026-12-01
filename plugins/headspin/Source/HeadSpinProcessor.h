#pragma once

#include "HeadSpinDsp.h"

namespace hs
{
/** HEAD SPIN: a circular panner round a head seen from above, on a shape.
    MIX (the main knob, "mix") is the constant-power dry / wet. A preset sets
    the motion (shape, stretch, rotation, direction, speed, start, distance,
    groove); LEVEL, RENDER and RETRIGGER stay the user's. A timer builds the
    shape's path on the message thread when SHAPE moves (in an offline
    bounce: on the render thread, before each block). */
class HeadSpinProcessor final : public gk::OneKnobProcessor, private juce::Timer
{
public:
    HeadSpinProcessor();
    explicit HeadSpinProcessor (gk::PresetManager presets);
    ~HeadSpinProcessor() override;

    juce::AudioProcessorEditor* createEditor() override;
    void setStateInformation (const void* data, int sizeInBytes) override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    static gk::PresetManager loadBuiltInPresets();

    HeadSpinDsp& getDsp() noexcept { return static_cast<HeadSpinDsp&> (getEngine()); }
    juce::RangedAudioParameter& getKnob (HeadSpinDsp::Knob k) noexcept { return getKnobParameter (k); }
    juce::AudioParameterChoice& getChoice (HeadSpinDsp::Choice c) noexcept { return getChoiceParameter (c); }

    /** Sets the motion from preset `index` (message thread); `force`: even
        when it is the preset already applied (the user picks it again). */
    void applyPreset (int index, bool force = false);
    /** The motion moved away from the current preset's (a knob, the
        direction, the speed; LEVEL, RENDER and RETRIGGER are the user's). */
    bool isCustom();
    /** The current preset's motion back (CUSTOM's click). */
    void reapplyPreset() { applyPreset (appliedPreset >= 0 ? appliedPreset.load() : getPresetParameter().getIndex(), true); }

    /** MONO SAFE (HeadSpinDsp::monoSafe), saved with the session. */
    void setMonoSafe (bool on) noexcept { getDsp().monoSafe = on; }
    bool getMonoSafe() noexcept { return getDsp().monoSafe.load(); }

    /** Custom shapes as files (JSON: {"name", "points": [[x, y], ...]}),
        normalised points (as saved with the session). */
    static bool writeShapeFile (const juce::File& file, const std::vector<headspin::Point>& points);
    static std::vector<headspin::Point> readShapeFile (const juce::File& file);
    /** Where the shapes are saved by default (Music/Head Spin/Shapes). */
    static juce::File shapesFolder();
    /** Loads a shape file as the custom shape and selects it (false: not a shape). */
    bool loadCustomShapeFile (const juce::File& file);

    /** The custom shape (SHAPE 6), drawn by hand in the view from above (in
        units: x right, y front): normalised (ShapeBank::normaliseDrawing),
        built at once, saved with the session. Fewer than 8 points: a circle.
        Message thread. */
    void setCustomShape (const std::vector<headspin::Point>& drawing);
    /** A copy (the session may be restored on another thread). */
    std::vector<headspin::Point> getCustomShape() const
    {
        const juce::ScopedLock sl (customLock);
        return customShape;
    }
    /** +1 at every new custom shape (the editor redraws its path). */
    int getCustomVersion() const noexcept { return customVersion.load(); }

    /** Builds the path for the current SHAPE now (offline renders, tests:
        there is no message loop to run the timer). */
    void updateShapeNow() { getDsp().updateShape (getKnob (HeadSpinDsp::shapeKnob).convertFrom0to1 (getKnob (HeadSpinDsp::shapeKnob).getValue())); }

protected:
    void saveExtraState (juce::ValueTree& state) override;
    void loadExtraState (const juce::ValueTree& state) override;

private:
    void timerCallback() override
    {
        if (! isNonRealtime()) // (a bounce: built on the render thread, block by block)
            updateShapeNow();
    }
    void useCustomShape (std::vector<headspin::Point> normalised);

    std::vector<headspin::Point> customShape;
    juce::CriticalSection customLock;
    std::atomic<int> customVersion { 0 };

    class PresetWatcher;
    std::unique_ptr<PresetWatcher> watcher;
    std::atomic<int> appliedPreset { -1 };
    std::atomic<bool> loadingState { false };
};
} // namespace hs
