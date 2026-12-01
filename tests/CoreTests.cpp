// Shared framework (groove_core) tests: UI timing, bypass around a latency
// switch, state from another plug-in.

#include "TestHelpers.h"
#include <catch2/catch_approx.hpp>

using namespace fftest;

namespace
{
/** Wet path = the input (no processing); one switch changes the latency
    (0 or 64 samples), like Backwash's LIVE or Kick Lock's lookahead. */
class SwitchLatencyEngine final : public gk::OneKnobEngine
{
public:
    static constexpr int longLatency = 64;
    void setPresets (const gk::PresetManager&) override {}
    void prepare (double, int, int) override {}
    void reset() override {}
    int getLatencySamples() const override { return latency; }
    int getMaxLatencySamples() const override { return longLatency; }
    void setPreset (int) override {}
    void processWet (juce::AudioBuffer<float>&, int, const float*, const gk::BlockTiming&) override {}
    int latencyForSwitches (const bool* on, int n) const override { return n > 0 && on[0] ? longLatency : 0; }
    void setSwitches (const bool* on, int n) override { latency = n > 0 && on[0] ? longLatency : 0; }

    int latency = 0;
};

gk::OneKnobConfig switchConfig()
{
    gk::OneKnobConfig cfg;
    cfg.productName = "Core Test";
    cfg.presets.add (juce::String (R"({ "name": "Only" })"));
    cfg.switches.push_back ({ "slow", "Slow", "SLOW", false });
    cfg.choices.push_back ({ "look", "Look", "LOOK", { "A", "B" }, 0, true, false }); // display only
    cfg.choices.push_back ({ "rate", "Rate", "RATE", { "1/8", "1/4" }, 1 });
    return cfg;
}

class SwitchProcessor final : public gk::OneKnobProcessor
{
public:
    SwitchProcessor() : OneKnobProcessor (switchConfig(), std::make_unique<SwitchLatencyEngine>()) {}
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    SwitchLatencyEngine& eng() { return static_cast<SwitchLatencyEngine&> (getEngine()); }
};

/** Smallest |sample| of channel 0 (a DC input of 0.5 must stay 0.5). */
float smallest (const Buffer& b)
{
    float m = 1.0e9f;
    for (int i = 0; i < b.getNumSamples(); ++i)
        m = juce::jmin (m, std::abs (b.getSample (0, i)));
    return m;
}

Buffer dc (int numSamples)
{
    Buffer b (2, numSamples);
    for (int ch = 0; ch < 2; ++ch)
        juce::FloatVectorOperations::fill (b.getWritePointer (ch), 0.5f, numSamples);
    return b;
}
} // namespace

TEST_CASE ("Core 1. A latency switch while bypassed does not dip the dry signal", "[core][bypass]")
{
    const double sr = 48000.0;
    const int block = 256;

    SECTION ("bypassed: untouched, the latency waits for the plug-in to be switched on")
    {
        SwitchProcessor p;
        setLayout (p, 2);
        p.prepareToPlay (sr, block);
        setParam (p.getBypassParameterObject(), 1.0f);
        p.snapToTargets();
        processBlocks (p, dc (block * 4), { block });

        setParam (p.getSwitchParameter (0), 1.0f);
        const auto out = processBlocks (p, dc (block * 20), { block });
        CHECK (smallest (out) == Catch::Approx (0.5f).margin (1.0e-6));
        CHECK (p.eng().latency == 0);

        // switched back on: the change happens then (with its fade)
        setParam (p.getBypassParameterObject(), 0.0f);
        processBlocks (p, dc (block * 20), { block });
        CHECK (p.eng().latency == SwitchLatencyEngine::longLatency);
    }

    SECTION ("active: the fade around the change is still there")
    {
        SwitchProcessor p;
        setLayout (p, 2);
        p.prepareToPlay (sr, block);
        p.snapToTargets();
        processBlocks (p, dc (block * 4), { block });

        setParam (p.getSwitchParameter (0), 1.0f);
        const auto out = processBlocks (p, dc (block * 20), { block });
        CHECK (smallest (out) < 0.1f);
        CHECK (p.eng().latency == SwitchLatencyEngine::longLatency);
    }
}

TEST_CASE ("Core 2. A state saved by another Groove Knobs plug-in is ignored", "[core][state]")
{
    ff::FrenchFilterProcessor p;
    setParam (p.getAmountParameter(), 0.25f);

    auto stateFrom = [] (const juce::String& plugin)
    {
        juce::XmlElement xml ("GrooveKnobsState");
        xml.setAttribute ("version", gk::OneKnobProcessor::stateVersion);
        if (plugin.isNotEmpty())
            xml.setAttribute ("plugin", plugin);
        xml.setAttribute ("amount", 0.8);
        juce::MemoryBlock mb;
        juce::AudioProcessor::copyXmlToBinary (xml, mb);
        return mb;
    };

    const auto other = stateFrom ("Boogie Trio");
    p.setStateInformation (other.getData(), (int) other.getSize());
    CHECK (p.getAmountParameter().getValue() == Catch::Approx (0.25f));

    const auto own = stateFrom ("French Filter");
    p.setStateInformation (own.getData(), (int) own.getSize());
    CHECK (p.getAmountParameter().getValue() == Catch::Approx (0.8f));

    setParam (p.getAmountParameter(), 0.25f);
    const auto unnamed = stateFrom ({});
    p.setStateInformation (unnamed.getData(), (int) unnamed.getSize());
    CHECK (p.getAmountParameter().getValue() == Catch::Approx (0.8f));
}

TEST_CASE ("Core 3. UI smoothing runs at the same speed at any refresh rate", "[core][ui]")
{
    for (const double hz : { 60.0, 120.0, 144.0, 240.0 })
    {
        gk::TimeSmoother s;
        s.prepare (0.12);
        s.snap (0.0f);
        s.setTarget (1.0f);
        const int frames = juce::roundToInt (0.06 * hz); // halfway through the settle time
        for (int i = 0; i < frames; ++i)
            s.advance (1.0 / hz);
        INFO (hz << " Hz");
        CHECK (s.getCurrent() == Catch::Approx (0.72).margin (0.08));

        for (int i = 0; i < juce::roundToInt (0.5 * hz); ++i)
            s.advance (1.0 / hz);
        CHECK (s.getCurrent() == Catch::Approx (1.0).margin (1.0e-3));
    }

    // Same point in time, different refresh rates: (almost) the same value
    auto at = [] (double hz, double seconds)
    {
        gk::TimeSmoother s;
        s.prepare (0.35);
        s.snap (0.0f);
        s.setTarget (1.0f);
        for (int i = 0; i < juce::roundToInt (seconds * hz); ++i)
            s.advance (1.0 / hz);
        return s.getCurrent();
    };
    CHECK (at (144.0, 0.25) == Catch::Approx (at (60.0, 0.25)).margin (0.03));
    CHECK (at (240.0, 0.25) == Catch::Approx (at (60.0, 0.25)).margin (0.03));
}

TEST_CASE ("Core 4. Frame limiter: about 30 repaints a second at any refresh rate, 15 reduced", "[core][ui]")
{
    for (const double hz : { 60.0, 120.0, 144.0, 165.0, 240.0 })
        for (const bool reduced : { false, true })
        {
            gk::FrameLimiter limiter;
            int repaints = 0;
            for (int i = 0; i < juce::roundToInt (10.0 * hz); ++i)
                repaints += limiter.due (1.0 / hz, reduced) ? 1 : 0;
            INFO (hz << " Hz, reduced " << (int) reduced);
            const double perSecond = repaints / 10.0;
            CHECK (perSecond == Catch::Approx (reduced ? 15.0 : 30.0).margin (reduced ? 1.5 : 3.0));
        }

    // a lower rate is kept (never raised to 30)
    gk::FrameLimiter slow (10.0);
    int repaints = 0;
    for (int i = 0; i < 1440; ++i)
        repaints += slow.due (1.0 / 144.0, false) ? 1 : 0;
    CHECK (repaints == Catch::Approx (100).margin (10));
}

TEST_CASE ("Core 5. A display-only choice is not automatable, IDs and order unchanged", "[core][state]")
{
    SwitchProcessor p;
    REQUIRE (p.getNumChoices() == 2);
    CHECK_FALSE (p.getChoiceParameter (0).isAutomatable());
    CHECK (p.getChoiceParameter (1).isAutomatable());
    CHECK (p.getChoiceParameter (0).getParameterID() == "look");
    CHECK (p.getChoiceParameter (1).getParameterID() == "rate");
    CHECK (p.getChoiceParameter (0).getParameterIndex() < p.getChoiceParameter (1).getParameterIndex());
}
