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
    (pink) where it cuts, deeper as it cuts more. Behind the curve, the
    output's live spectrum (Telemetry::spectrum, FFT 2048, Hann, 30 fps).
    Keyboard: Tab / Shift-Tab or 1-4 choose a point, left / right = frequency
    (1/6 octave, 1/48 with Shift), up / down = gain (0.5 dB, 0.1 with Shift),
    Enter / Backspace / Delete = back to the default. */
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
    bool keyPressed (const juce::KeyPress& key) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;

    /** The point the keyboard moves (0 LOW CUT, 1 BODY, 2 PRESENCE, 3 AIR). */
    int getSelectedPoint() const noexcept { return selected; }
    /** Reads the spectrum FIFO and computes the spectrum now (snapshots, tests). */
    void updateSpectrum (bool snap);
    /** The spectrum on screen, dB per column (log 20 Hz .. 20 kHz). */
    const std::vector<float>& getSpectrumDb() const noexcept { return spectrumDb; }
    static constexpr int fftOrder = 11, fftSize = 1 << fftOrder, numColumns = 160;
    static constexpr float spectrumFloorDb = -90.0f, spectrumTopDb = -6.0f;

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
    void resetNode (Node n);
    void nudge (Node n, int frequencySteps, int gainSteps, bool fine);
    void updateDescription();

    SpotlightProcessor& proc;
    const gk::Palette& palette;
    Node hover = none, dragging = none;
    float dragStartDb = 0.0f, dragStartY = 0.0f;
    float sHz = 6500.0f, sDb = 0.0f; // the de-esser, smoothed for the eye
    std::array<float, 4> rHz { 1000.0f, 1000.0f, 1000.0f, 1000.0f }, rDb {}; // the resonance bands, smoothed
    int selected = body;              // the keyboard's point

    // the live spectrum (message thread; preallocated)
    juce::dsp::FFT fft { fftOrder };
    std::vector<float> window, history, fftData, scratch, spectrumDb;
    int historyFill = 0;
};
} // namespace sp
