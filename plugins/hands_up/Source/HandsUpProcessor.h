#pragma once

#include "HandsUpDsp.h"

namespace hu
{
/** HANDS UP: the one-knob frame as an instrument (MIDI in, no audio input);
    the big knob is HYPE. Every setting is a host parameter (automatable,
    the render settings excepted). A preset sets HYPE, the knobs, choices and
    switches it names and puts the others back to their defaults; the volume
    and the render settings stay the player's. The state also keeps the
    sequencer's 4 patterns and the samples dropped on the pads. */
class HandsUpProcessor final : public gk::OneKnobProcessor
{
public:
    HandsUpProcessor();
    explicit HandsUpProcessor (gk::PresetManager presets);
    ~HandsUpProcessor() override;

    juce::AudioProcessorEditor* createEditor() override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static gk::PresetManager loadBuiltInPresets();

    HandsUpDsp& getHandsUpDsp() noexcept { return static_cast<HandsUpDsp&> (getEngine()); }
    juce::RangedAudioParameter& getHypeParameter() noexcept { return getAmountParameter(); }
    juce::RangedAudioParameter& getKnob (int k) noexcept { return getKnobParameter (k); }
    juce::AudioParameterChoice& getChoice (int c) noexcept { return getChoiceParameter (c); }
    juce::AudioParameterBool& getSwitch (int s) noexcept { return getSwitchParameter (s); }

    /** Sets the parameters from preset `index` (message thread). */
    void applyPreset (int index);
    juce::String currentPresetName();

    // --- samples on the pads (message thread)
    /** Loads an audio file on pad `pad` (mono, up to maxSampleSeconds; with
        CHOP on, only its most percussive 1/8-note slice). */
    juce::Result loadSampleFile (int pad, const juce::File& file);
    /** Gives pad `pad` mono audio directly (tests, state). */
    void setSample (int pad, std::vector<float> mono, double rate, const juce::String& name);
    void clearSample (int pad);
    juce::String getSampleName (int pad) const { return sampleNames[(size_t) juce::jlimit (0, 3, pad)]; }
    static constexpr double maxSampleSeconds = 4.0;

    /** CHOP: the `sliceSeconds` slice that starts at the strongest transient
        (energy jump over 5 ms windows), with a 2 ms fade-in / 10 ms fade-out. */
    static std::vector<float> chopSlice (const std::vector<float>& mono, double rate, double sliceSeconds);

    // --- RENDER
    struct RenderSettings
    {
        int bars = 4;
        double tailBars = 1.0, bpm = 124.0, sampleRate = 48000.0;
        bool downlifter = false;
    };
    RenderSettings currentRenderSettings();
    /** Renders the build with the current settings (any thread but the audio
        one): a copy of this plug-in plays it offline. */
    juce::AudioBuffer<float> renderOffline (const RenderSettings& rs);
    /** HandsUp_<preset>_<bpm>bpm_<bars>bars.wav */
    static juce::String renderFileName (const juce::String& preset, double bpm, int bars);
    static juce::File renderFolder();
    /** Starts a render to ~/Music/Hands Up on a background thread. */
    void startRender();
    bool isRendering() const noexcept { return rendering.load(); }
    /** The step generator's style (HandsUpDsp::GenStyle), kept while the
        editor is closed (not saved: a tool, not a sound setting). */
    std::atomic<int> generatorStyle { 0 };
    juce::File getLastRender() const;

protected:
    void saveExtraState (juce::ValueTree& state) override;
    void loadExtraState (const juce::ValueTree& state) override;

private:
    class PresetWatcher;
    class RenderThread;
    std::unique_ptr<PresetWatcher> watcher;
    std::unique_ptr<RenderThread> renderThread;
    int appliedPreset = -1;
    bool loadingState = false;

    struct PadSample
    {
        std::vector<float> data;
        double rate = 44100.0;
    };
    std::array<PadSample, HandsUpDsp::numPads> samples;
    std::array<juce::String, HandsUpDsp::numPads> sampleNames;
    void pushSample (int pad);

    std::atomic<bool> rendering { false };
    mutable juce::CriticalSection renderLock;
    juce::File lastRender;
};
} // namespace hu
