#pragma once
// The STUDIO's state, owned by the processor: its settings (parameters the
// panel's knobs attach to; not host parameters: nothing to automate, and the
// published plug-in's parameter list does not change), the take, the
// selection. Message thread only.

#include "StudioRender.h"
#include "../FxStrip.h"

namespace bw::studio
{
class StudioState
{
public:
    StudioState();

    enum Mode { riser, stutter, throwMode, swell, numModes };

    // --- settings
    juce::AudioParameterChoice mode, grabBars;
    juce::AudioParameterChoice riserLength;
    juce::AudioParameterFloat riserCurve, riserTone, riserRewind, riserChop, riserWidth;
    juce::AudioParameterBool riserLand;
    juce::AudioParameterChoice stutterRepeats, stutterDivision;
    juce::AudioParameterFloat stutterAccel, stutterPitch, stutterGate, stutterFilter, stutterFade;
    juce::AudioParameterBool stutterReverse, stutterLand;
    juce::AudioParameterChoice throwType, throwLength, throwGrid;
    juce::AudioParameterFloat throwFeedback, throwTone, throwDrift, throwWidth, throwMix;
    juce::AudioParameterChoice output; // ALL (the effect + the original sound) / FX ONLY (same length and place)
    ThrowSettings throwSettings() const;
    juce::AudioParameterFloat fxPitch, fxFilter, fxPhone, fxDrive, fxLofi, fxEcho, fxReverb, fxRamp;
    juce::AudioParameterChoice fxEchoGrid, fxReverbType, fxEchoType, fxDriveType;
    juce::AudioParameterBool fxOnDrop;
    FxSettings fxSettings() const;
    void resetFx();
    /** The FX strip's controls (the studio's FX). */
    bw::FxControls fxControls();

    /** Ready-made settings for one mode (they reset that mode and the FX first). */
    struct Preset
    {
        const char* name;
        int mode;
        std::vector<std::pair<const char*, float>> values; // parameter ID, plain value
    };
    static const std::vector<Preset>& presets();
    void applyPreset (const Preset& p);

    RiserSettings riserSettings() const;
    StutterSettings stutterSettings() const;
    static int grabBarsFor (int index) noexcept { return 1 << juce::jlimit (0, 3, index); } // 1, 2, 4, 8

    // --- the take
    const Take& getTake() const noexcept { return take; }
    const std::vector<Span>& getWords() const noexcept { return words; }
    Span getSelection() const noexcept { return selection; }
    void setTake (Take t);
    void clearTake();
    void setSelection (Span s);
    /** Loads an audio file as the take (resampled to `sampleRate`, at the
        host's tempo, whole bars). Empty string: ok, else the reason. */
    juce::String loadFile (const juce::File& file, double sampleRate, double bpm, double beatsPerBar);

    /** The current mode's render of the selection (empty without a take). */
    Render render() const;
    /** What render() needs, copied: to render on another thread. */
    /** SWELL: the live effect on the selection. Set by the processor; called on the
        message thread (it reads the plugin's settings), the result on any thread. */
    using SwellRender = std::function<Render (const Take&, Span, bool original)>;
    std::function<SwellRender()> makeSwellRenderer;
    /** Something outside the studio changed its result (the live settings, for SWELL). */
    void touch() noexcept { ++version; }

    struct Job
    {
        SwellRender swellRender;
        Take take;
        Span selection;
        int mode = riser;
        RiserSettings riserSettings;
        StutterSettings stutterSettings;
        ThrowSettings throwSettings;
        FxSettings fx;
        Render run() const;
    };
    Job makeJob() const;

    /** Bumped on every change of the take, the selection or a setting (the UI redraws). */
    int getVersion() const noexcept { return version.load(); }
    /** The version right after the last load (a change after it = the session changed). */
    int getVersionAfterLoad() const noexcept { return versionAfterLoad.load(); }

    void save (juce::ValueTree& state) const;
    void load (const juce::ValueTree& state);

private:
public:
    std::vector<juce::RangedAudioParameter*> parameters();

private:
    struct Bump final : juce::AudioProcessorParameter::Listener
    {
        std::atomic<int>& v;
        explicit Bump (std::atomic<int>& x) : v (x) {}
        void parameterValueChanged (int, float) override { ++v; }
        void parameterGestureChanged (int, bool) override {}
    };

    mutable juce::CriticalSection lock; // (the take: the UI, the host's save / load, the render jobs; never the audio thread)
    mutable juce::String encodedTake;
    Take take;
    std::vector<Span> words;
    Span selection;
    std::atomic<int> version { 0 }, versionAfterLoad { -1 };
    Bump bump { version };
};
} // namespace bw::studio
