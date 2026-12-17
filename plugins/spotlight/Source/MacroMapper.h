#pragma once

#include "SpotlightPreset.h"
#include "SpotlightParams.h"
#include "analysis/VoiceProfile.h"
#include "stages/InputStage.h"
#include "stages/Leveler.h"
#include "stages/DeEsser.h"
#include "stages/FetComp.h"
#include "stages/ToneEQ.h"
#include "stages/ResonanceSuppressor.h"
#include "stages/Saturator.h"

namespace sp
{
/** Every stage's settings for one SPOTLIGHT position: the single place where
    the knob's travel is tuned (by ear). 0 = practically transparent,
    0.5 = a pro mix treatment, 1 = the voice fully in the light.
    The values are relative to the voice (gain staging, analysis), so the
    same position sounds the same on any voice. */
struct ChainTargets
{
    InputStage::Targets input;
    Leveler::Targets leveler;
    DeEsser::Targets deesser;
    ResonanceSuppressor::Targets reso;
    FetComp::Targets comp;
    ToneEQ::Targets eq;
    Saturator::Targets sat;
};

namespace mapping
{
    using gk::macro::lateOnset;
    using gk::macro::power;

    /** Reference curves (preset weight 1, knobs at their defaults). */
    constexpr float levelerMaxDb = 6.0f;   // 50 % -> ~3 dB, 100 % -> 6 dB
    constexpr float deessMaxDb = 8.0f;     // 50 % -> ~4.6 dB, 100 % -> 8 dB (SIBILANCE 50 %)
    constexpr float compMixMax = 0.7f;     // parallel share: 50 % -> 0.4, 100 % -> 0.7
    constexpr float compThreshTopDb = -10.0f, compThreshBottomDb = -16.0f;
    constexpr float bodyMaxDb = 2.0f, presenceMaxDb = 4.0f, airMaxDb = 5.0f;
    constexpr float toneBodyDb = -2.5f, tonePresenceDb = 1.5f, toneAirDb = 4.0f; // TONE fully bright (x -1 when dark)
    constexpr float satMaxExtraDrive = 3.0f;  // drive 1 -> 4: ~0.6 % THD at 50 %, ~2.5 % at 100 % (nominal level)
    constexpr float resoMaxDb = 6.0f;         // deepest cut of a resonance band: 50 % -> 3 dB, 100 % -> 6 dB (RESO 100 %)

    /** AUTO low cut, from the voice: 0.65 x its lowest recent fundamental,
        biased by the preset (x hpfHz / 90 Hz), within 70..120 Hz (up to the
        preset's own cut-off if it is higher, e.g. Airy Backs). Before a
        voice is detected: the preset's cut-off. */
    constexpr float autoCutRatio = 0.65f, autoCutMinHz = 70.0f, autoCutMaxHz = 120.0f, autoCutReferenceHz = 90.0f;
    inline float autoLowCutHz (const SpotlightPreset& p, const VoiceProfile& v) noexcept
    {
        if (v.lowestPitchHz <= 0.0f)
            return p.hpfHz;
        const float hz = autoCutRatio * v.lowestPitchHz * p.hpfHz / autoCutReferenceHz;
        return juce::jlimit (autoCutMinHz, juce::jmax (autoCutMaxHz, p.hpfHz), hz);
    }

    /** `autoCutHz` > 0: the AUTO low cut to use (the engine's, glided);
        otherwise it is computed from the profile. */
    inline ChainTargets compute (float a, const SpotlightPreset& p, const VoiceProfile& v, const float* knobs, float autoCutHz = 0.0f) noexcept
    {
        a = gk::dspmath::clamp01 (a);
        ChainTargets t;

        // HPF: in place over the first 15 %, 18 dB/oct in the upper half
        const float in15 = gk::dspmath::smoothstep (0.0f, 0.15f, a); // the fine settings fade in with the knob
        const float autoHz = autoCutHz > 0.0f ? autoCutHz : autoLowCutHz (p, v);
        const float cutHz = knobs[params::lowCut] >= 20.0f ? knobs[params::lowCut] : autoHz; // LOW CUT, or AUTO
        t.input.hpfHz = gk::dspmath::logLerp (20.0f, cutHz, in15);
        t.input.slope18 = lateOnset (a, 0.5f);

        t.leveler.depthDb = p.leveler * power (a, levelerMaxDb, 1.0f) * knobs[params::levelTrim];
        t.leveler.crestDb = v.crestDb;

        const float sib = knobs[params::sibilance];   // 0..1, 0.5 = reference
        t.deesser.depthDb = p.deess * power (a, deessMaxDb, 0.8f) * (2.0f * sib) * knobs[params::deessTrim];
        t.deesser.sensitivity = sib;
        t.deesser.fixedHz = knobs[params::deessFreq] >= params::deessFreqMinHz ? knobs[params::deessFreq] : 0.0f;

        t.reso.depthDb = juce::jmax (0.0f, p.res) * power (a, resoMaxDb, 1.0f) * knobs[params::reso];
        t.reso.pitchHz = v.pitchHz;

        t.comp.mix = juce::jmin (1.0f, p.comp * power (a, compMixMax, 0.8f) * knobs[params::compTrim]);
        t.comp.ratio = 4.0f + 4.0f * lateOnset (a, 0.5f);
        t.comp.thresholdDb = compThreshTopDb + (compThreshBottomDb - compThreshTopDb) * a;

        // EQ: the knob's curve, then TONE's tilt (faded in with the knob, no jump at 0)
        const float tilt = (knobs[params::tone] - 0.5f) * 2.0f * gk::dspmath::smoothstep (0.0f, 0.15f, a);
        t.eq.bodyHz = knobs[params::bodyHz];
        t.eq.presenceHz = knobs[params::presenceHz];
        t.eq.airHz = knobs[params::airHz];
        t.eq.bodyDb = p.body * bodyMaxDb * a + toneBodyDb * tilt + knobs[params::bodyDb] * in15;
        t.eq.presenceDb = p.presence * presenceMaxDb * a + tonePresenceDb * tilt + knobs[params::presenceDb] * in15;
        t.eq.airDb = p.air * airMaxDb * std::pow (a, 1.2f) + toneAirDb * tilt + knobs[params::airDb] * in15;

        // saturation: blended in over the first 30 %, the drive grows over the whole travel
        const float drive = knobs[params::driveTrim]; // DRIVE: 0 = no saturation, 200 % = twice the push
        t.sat.wet = juce::jmin (1.0f, gk::dspmath::smoothstep (0.0f, 0.3f, a) * juce::jmax (p.sat, 0.0f) * juce::jmin (1.0f, drive));
        t.sat.drive = 1.0f + satMaxExtraDrive * p.sat * drive * std::pow (a, 1.5f);
        return t;
    }
} // namespace mapping
} // namespace sp
