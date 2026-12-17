#pragma once

#include "../SpotlightProcessor.h"

namespace sp
{
/** The micro EQ, drawn: the tone EQ's real curve (the big knob's curve + TONE
    + the fine settings, computed by the same mapping as the audio) and the
    low cut, from 20 Hz to 20 kHz. Four points to drag:
      - LOW CUT: left / right (all the way left = AUTO);
      - BODY, PRESENCE, AIR: left / right = frequency, up / down = gain.
    Double-click a point: back to its default. The de-esser's "s" is marked
    (pink) where it cuts, deeper as it cuts more. */
class EqCurve final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    EqCurve (SpotlightProcessor& processor, const gk::Palette& palette);
    ~EqCurve() override;

    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    /** Response of the tone EQ + low cut (dB) at `hz` for these settings, at
        this sample rate (the digital filters, exactly). */
    static float responseDb (const ToneEQ::Targets& eq, float hpfHz, float hz, double sampleRate) noexcept;

private:
    enum Node { lowCut, body, presence, air, numNodes, none = -1 };
    struct State
    {
        ToneEQ::Targets eq;
        float hpfHz = 20.0f;
    };
    State current() const;
    juce::Rectangle<float> plot() const;
    double rate() const;
    float xOf (float hz) const;
    float hzOf (float x) const;
    float yOf (float db) const;
    juce::Point<float> nodePos (Node n, const State& s) const;
    Node hit (juce::Point<float> p) const;
    juce::RangedAudioParameter& freqParam (Node n);
    juce::RangedAudioParameter* gainParam (Node n);
    void timerCallback() override;

    SpotlightProcessor& proc;
    const gk::Palette& palette;
    Node hover = none, dragging = none;
    float dragStartDb = 0.0f, dragStartY = 0.0f;
    float sHz = 6500.0f, sDb = 0.0f; // the de-esser, smoothed for the eye
    std::array<float, 4> rHz { 1000.0f, 1000.0f, 1000.0f, 1000.0f }, rDb {}; // the resonance bands, smoothed
};
} // namespace sp
