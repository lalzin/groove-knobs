#pragma once
// The FX strip (Backwash 2): the same row of effects under the EFFECT page
// (live, on the swells) and under every mode of the STUDIO (on the WAV).
//
//   REVERB  ECHO  ECHO GRID  DRIVE   (ON DROP) (RESET)
//   PITCH FILTER PHONE DRIVE LO-FI ECHO REVERB RAMP
//
// FxParams: the live effect's own set (not host parameters, saved in the
// session, like the studio's). FxControls: the parameters a strip shows.

#include "Studio/StudioRender.h"

namespace bw
{
struct FxControls
{
    juce::AudioParameterFloat *pitch, *filter, *phone, *drive, *lofi, *echo, *reverb, *ramp;
    juce::AudioParameterChoice *echoGrid, *reverbType, *echoType, *driveType;
    juce::AudioParameterBool* onDrop;
    std::function<void()> reset;
};

/** A set of FX settings (parameter IDs: prefix + Pitch, Filter, ...). Message
    thread writes, any thread reads (the values are atomics). */
class FxParams
{
public:
    explicit FxParams (const juce::String& prefix);

    juce::AudioParameterFloat pitch, filter, phone, drive, lofi, echo, reverb, ramp;
    juce::AudioParameterChoice echoGrid, reverbType, echoType, driveType;
    juce::AudioParameterBool onDrop;

    studio::FxSettings settings() const noexcept;
    /** Every amount back to zero (the types and the grid stay). */
    void reset();
    std::vector<juce::RangedAudioParameter*> parameters();
    FxControls controls();

    /** Saved as a child <tag> of the state (only when something is set). */
    void save (juce::ValueTree& state, const juce::Identifier& tag);
    void load (const juce::ValueTree& state, const juce::Identifier& tag);
    /** Everything back to neutral, then the values of `fx` (a preset's "liveFx":
        keys = the IDs without the prefix, e.g. "Echo": 0.4, "EchoType": "TAPE"). */
    void applyPreset (const juce::var& fx);
    /** Bumped on every change. */
    int getVersion() const noexcept { return version.load(); }

private:
    struct Bump final : juce::AudioProcessorParameter::Listener
    {
        std::atomic<int>& v;
        explicit Bump (std::atomic<int>& x) : v (x) {}
        void parameterValueChanged (int, float) override { ++v; }
        void parameterGestureChanged (int, bool) override {}
    };
    std::atomic<int> version { 0 };
    Bump bump { version };
};

/** Same reading of the choices everywhere (the studio's FxSettings enums). */
studio::FxSettings fxSettingsFrom (const FxControls& c) noexcept;

class FxStrip final : public juce::Component
{
public:
    /** `live`: the EFFECT page (ON HIT instead of ON DROP, its help texts). */
    FxStrip (FxControls controls, const gk::Palette& palette, bool live);
    ~FxStrip() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    static constexpr int stripHeight = 140;

    /** For the help line: the text of each control (French or English). */
    std::vector<std::pair<juce::Component*, juce::String>> helpTexts() const;
    bool isNeutral() const noexcept { return fxSettingsFrom (controls).isNeutral(); }

private:
    FxControls controls;
    const gk::Palette& palette;
    bool live;
    std::vector<std::unique_ptr<juce::Component>> selectors, knobs;
    std::unique_ptr<juce::Component> onDropButton, resetButton;
    std::vector<std::pair<juce::Component*, juce::String>> help;
};
} // namespace bw
