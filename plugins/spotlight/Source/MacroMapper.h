#pragma once

#include "SpotlightPreset.h"
#include "SpotlightParams.h"
#include "analysis/VoiceProfile.h"
#include "stages/InputStage.h"
#include "stages/Leveler.h"
#include "stages/DeEsser.h"
#include "stages/FetComp.h"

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
    FetComp::Targets comp;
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

    inline ChainTargets compute (float a, const SpotlightPreset& p, const VoiceProfile& v, const float* knobs) noexcept
    {
        a = gk::dspmath::clamp01 (a);
        ChainTargets t;

        // HPF: in place over the first 15 %, 18 dB/oct in the upper half
        t.input.hpfHz = gk::dspmath::logLerp (20.0f, p.hpfHz, gk::dspmath::smoothstep (0.0f, 0.15f, a));
        t.input.slope18 = lateOnset (a, 0.5f);

        t.leveler.depthDb = p.leveler * power (a, levelerMaxDb, 1.0f);
        t.leveler.crestDb = v.crestDb;

        const float sib = knobs[params::sibilance];   // 0..1, 0.5 = reference
        t.deesser.depthDb = p.deess * power (a, deessMaxDb, 0.8f) * (2.0f * sib);
        t.deesser.sensitivity = sib;

        t.comp.mix = p.comp * power (a, compMixMax, 0.8f);
        t.comp.ratio = 4.0f + 4.0f * lateOnset (a, 0.5f);
        t.comp.thresholdDb = compThreshTopDb + (compThreshBottomDb - compThreshTopDb) * a;
        return t;
    }
} // namespace mapping
} // namespace sp
