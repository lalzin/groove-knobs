#include "HandsUpDsp.h"

namespace hu
{
namespace
{
    inline float polyBlep (double t, double dt) noexcept
    {
        if (t < dt)
        {
            t /= dt;
            return (float) (t + t - t * t - 1.0);
        }
        if (t > 1.0 - dt)
        {
            t = (t - 1.0) / dt;
            return (float) (t * t + t + t + 1.0);
        }
        return 0.0f;
    }

    inline float white (std::uint32_t& s) noexcept
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float) (s & 0xFFFFFF) / (float) 0xFFFFFF * 2.0f - 1.0f;
    }
} // namespace

HandsUpDsp::HandsUpDsp()
{
    setDefaultPatterns();
    pads[0].on = true;
    pads[0].sound = 0;
    pads[1].sound = 8;
    pads[2].sound = 14;
    pads[3].sound = userSound;
}

//==============================================================================
void HandsUpDsp::setDefaultPatterns() noexcept
{
    static constexpr float p[4][16] = {
        { 1.0f, 0.6f, 0.75f, 0.6f, 0.9f, 0.6f, 0.75f, 0.6f, 1.0f, 0.6f, 0.75f, 0.6f, 0.9f, 0.7f, 0.8f, 0.9f }, // straight, accents
        { 1.0f, 0.0f, 0.8f, 0.0f, 0.9f, 0.0f, 0.8f, 0.0f, 1.0f, 0.0f, 0.8f, 0.0f, 0.9f, 0.7f, 0.8f, 1.0f },     // eighths and a fill
        { 1.0f, 0.0f, 0.7f, 0.8f, 1.0f, 0.0f, 0.7f, 0.8f, 1.0f, 0.0f, 0.7f, 0.8f, 1.0f, 0.0f, 0.7f, 0.8f },     // gallop
        { 1.0f, 0.0f, 0.0f, 0.9f, 0.0f, 0.0f, 0.9f, 0.0f, 1.0f, 0.0f, 0.0f, 0.9f, 0.0f, 0.8f, 0.9f, 1.0f },     // syncopated
    };
    for (int a = 0; a < 4; ++a)
        for (int s = 0; s < 16; ++s)
            setStep (a, s, p[a][s]), setChance (a, s, 1.0f);
}

namespace
{
    inline size_t lane4 (int v) noexcept { return (size_t) juce::jlimit (0, 3, v); }
    inline size_t step16 (int v) noexcept { return (size_t) juce::jlimit (0, 15, v); }
} // namespace

void HandsUpDsp::setLaneStep (int lane, int pattern, int step, float velocity) noexcept
{
    patterns[lane4 (lane)][lane4 (pattern)][step16 (step)].store (juce::jlimit (0.0f, 1.0f, velocity), std::memory_order_relaxed);
}

float HandsUpDsp::getLaneStep (int lane, int pattern, int step) const noexcept
{
    return patterns[lane4 (lane)][lane4 (pattern)][step16 (step)].load (std::memory_order_relaxed);
}

void HandsUpDsp::setLaneChance (int lane, int pattern, int step, float chance) noexcept
{
    chances[lane4 (lane)][lane4 (pattern)][step16 (step)].store (juce::jlimit (0.0f, 1.0f, chance), std::memory_order_relaxed);
}

float HandsUpDsp::getLaneChance (int lane, int pattern, int step) const noexcept
{
    return chances[lane4 (lane)][lane4 (pattern)][step16 (step)].load (std::memory_order_relaxed);
}

void HandsUpDsp::setChance (int pattern, int step, float chance) noexcept
{
    for (int l = 0; l < numPads; ++l)
        setLaneChance (l, pattern, step, chance);
}

float HandsUpDsp::getChance (int pattern, int step) const noexcept { return getLaneChance (0, pattern, step); }

void HandsUpDsp::setStep (int pattern, int step, float velocity) noexcept
{
    for (int l = 0; l < numPads; ++l)
        setLaneStep (l, pattern, step, velocity);
}

float HandsUpDsp::getStep (int pattern, int step) const noexcept { return getLaneStep (0, pattern, step); }

void HandsUpDsp::copyLane (int from, int to) noexcept
{
    for (int a = 0; a < 4; ++a)
        for (int s = 0; s < 16; ++s)
        {
            setLaneStep (to, a, s, getLaneStep (from, a, s));
            setLaneChance (to, a, s, getLaneChance (from, a, s));
        }
}

void HandsUpDsp::randomisePattern (int pattern, juce::Random& rng) noexcept
{
    generatePattern (pattern, genGroove, rng);
}

void HandsUpDsp::generatePattern (int pattern, int style, juce::Random& rng) noexcept
{
    generateLane (0, pattern, style, rng);
    auto r = [&rng] (float lo, float hi) { return lo + (hi - lo) * rng.nextFloat(); };
    auto chance = [&rng] (float p) { return rng.nextFloat() < p; };
    // line 2: the backbeat (2 and 4), now and then a pickup before it
    // line 3: a fill over the last beat (or the last two), rising
    // line 4: a few accents (the 1, and one or two syncopations)
    std::array<std::array<float, 16>, 3> v {};
    std::array<std::array<float, 16>, 3> c {};
    for (auto& row : c)
        row.fill (1.0f);
    for (int s : { 4, 12 })
        v[0][(size_t) s] = r (0.9f, 1.0f);
    for (int s : { 3, 11, 15 })
        if (chance (0.3f))
        {
            v[0][(size_t) s] = r (0.35f, 0.55f);
            c[0][(size_t) s] = 0.7f;
        }
    const int fillFrom = chance (0.4f) ? 8 : 12;
    for (int s = fillFrom; s < 16; ++s)
        if (s % 2 == 0 || chance (0.6f))
            v[1][(size_t) s] = juce::jlimit (0.3f, 1.0f, 0.4f + 0.6f * (float) (s - fillFrom) / (float) (15 - fillFrom) + r (-0.05f, 0.05f));
    v[2][0] = r (0.85f, 1.0f);
    for (int k = 0; k < 1 + rng.nextInt (2); ++k)
        v[2][(size_t) (3 + 4 * rng.nextInt (3) + (chance (0.5f) ? 3 : 0)) % 16] = r (0.6f, 0.9f);
    for (int l = 1; l < numPads; ++l)
        for (int s = 0; s < 16; ++s)
        {
            setLaneStep (l, pattern, s, v[(size_t) l - 1][(size_t) s]);
            setLaneChance (l, pattern, s, c[(size_t) l - 1][(size_t) s]);
        }
}

void HandsUpDsp::generateLane (int lane, int pattern, int style, juce::Random& rng) noexcept
{
    auto r = [&rng] (float lo, float hi) { return lo + (hi - lo) * rng.nextFloat(); };
    auto chance = [&rng] (float p) { return rng.nextFloat() < p; };
    std::array<float, 16> v {};
    std::array<float, 16> c {};
    c.fill (1.0f);
    switch (style)
    {
        case genFour:
            for (int s = 0; s < 16; ++s)
                v[(size_t) s] = s % 4 == 0 ? r (0.9f, 1.0f) : (s % 4 == 2 ? r (0.6f, 0.8f) : (chance (0.3f) ? r (0.2f, 0.35f) : 0.0f));
            break;
        case genGallop:
            for (int s = 0; s < 16; ++s)
                v[(size_t) s] = s % 4 == 0 ? r (0.85f, 1.0f) : (s % 4 == 1 ? (chance (0.15f) ? r (0.2f, 0.3f) : 0.0f) : r (0.45f, 0.7f));
            break;
        case genBroken:
        {
            // a syncopated skeleton (3 + 3 + 2 feel), then ghost notes
            const int accents[] { 0, 3, 6, 10, 12, 14 };
            for (int a : accents)
                if (a == 0 || chance (0.8f))
                    v[(size_t) a] = r (0.8f, 1.0f);
            for (int s = 1; s < 16; ++s)
                if (v[(size_t) s] <= 0.0f && chance (0.3f))
                {
                    v[(size_t) s] = r (0.2f, 0.4f);
                    c[(size_t) s] = 0.6f; // a ghost note, now and then
                }
            break;
        }
        case genTrap:
            for (int s = 0; s < 16;)
            {
                if (s % 4 == 0 || chance (0.35f))
                {
                    // a cluster of 2 to 4 hits, its velocity rising or falling
                    const int len = juce::jmin (16 - s, 2 + rng.nextInt (3));
                    const bool up = chance (0.5f);
                    for (int k = 0; k < len; ++k)
                    {
                        const float t = len > 1 ? (float) k / (float) (len - 1) : 1.0f;
                        v[(size_t) (s + k)] = 0.35f + 0.6f * (up ? t : 1.0f - t);
                        if (k > 0 && (s + k) % 4 != 0 && chance (0.4f))
                            c[(size_t) (s + k)] = 0.7f; // the cluster's tail, now and then shorter
                    }
                    s += len + (chance (0.5f) ? 1 : 0);
                }
                else
                    ++s;
            }
            break;
        case genCrescendo:
            for (int s = 0; s < 16; ++s)
                v[(size_t) s] = juce::jlimit (0.1f, 1.0f, 0.25f + 0.75f * (float) s / 15.0f + r (-0.05f, 0.05f));
            break;
        case genGroove:
        default:
            for (int s = 0; s < 16; ++s)
            {
                const bool rest = s != 0 && chance (0.28f);
                v[(size_t) s] = rest ? 0.0f : (s % 4 == 0 ? r (0.85f, 1.0f) : r (0.45f, 0.95f));
                if (! rest && s % 2 == 1 && v[(size_t) s] < 0.6f)
                    c[(size_t) s] = 0.75f; // the soft offbeats breathe
            }
            break;
    }
    v[0] = juce::jmax (v[0], style == genCrescendo ? 0.2f : 0.85f); // the downbeat always plays
    for (int s = 0; s < 16; ++s)
    {
        setLaneStep (lane, pattern, s, v[(size_t) s]);
        setLaneChance (lane, pattern, s, c[(size_t) s]);
    }
}

void HandsUpDsp::fillLane (int lane, int pattern, bool on) noexcept
{
    for (int s = 0; s < 16; ++s)
    {
        setLaneStep (lane, pattern, s, on ? 1.0f : 0.0f);
        setLaneChance (lane, pattern, s, 1.0f);
    }
}

void HandsUpDsp::fillPattern (int pattern, bool on) noexcept
{
    for (int l = 0; l < numPads; ++l)
        fillLane (l, pattern, on);
}

void HandsUpDsp::setUserSample (int pad, std::vector<float> mono, double fileRate)
{
    auto& slot = user[(size_t) juce::jlimit (0, numPads - 1, pad)];
    const juce::SpinLock::ScopedLockType sl (slot.lock);
    slot.pending = std::move (mono); // frees what the audio thread gave back
    slot.pendingRate = fileRate;
    slot.hasData.store (! slot.pending.empty());
    slot.hasPending.store (true);
}

bool HandsUpDsp::hasUserSample (int pad) const noexcept
{
    return user[(size_t) juce::jlimit (0, numPads - 1, pad)].hasData.load();
}

//==============================================================================
void HandsUpDsp::renderBank()
{
    for (int i = 0; i < sounds::count; ++i)
        bank[(size_t) i] = sounds::render (i, sampleRate);
    for (int k = 0; k < sounds::numImpacts; ++k)
        impacts[(size_t) k] = sounds::renderImpact (k, sampleRate);
    bankRate = sampleRate;
}

void HandsUpDsp::prepare (double sr, int maxBlockSize, int)
{
    sampleRate = sr;
    if (std::abs (bankRate - sr) > 0.5)
        renderBank();
    const auto n = (size_t) juce::jmax (1, maxBlockSize);
    pumpAttack = (float) (1.0 - std::exp (-1.0 / (0.002 * sr)));
    for (auto* b : { &preL, &preR, &sendL, &sendR, &echoSendBuf, &duckBuf })
        b->assign (n, 0.0f);
    echoL.assign ((size_t) (3.0 * sr) + 8, 0.0f);
    echoR.assign (echoL.size(), 0.0f);
    reverb.setSampleRate (sr);
    dampCoef = (float) std::exp (-1.0 / (0.030 * sr));
    rampStep = (float) (1.0 / (0.005 * sr));
    sourceStep = rampStep;
    glideCoef = 1.0 - std::exp (-1.0 / (0.060 * sr));        // the glide between keys: ~60 ms
    pressureCoef = (float) (1.0 - std::exp (-1.0 / (0.020 * sr)));
    capL.assign ((size_t) (2.0 * sr) + 8, 0.0f);
    capR.assign (capL.size(), 0.0f);
    limRelease = (float) std::exp (-1.0 / (0.150 * sr));
    const float a = (float) (1.0 - std::exp (-1.0 / (0.015 * sr)));
    for (auto* s : { &sHpf, &sPitch, &sMix, &sNoise, &sNoiseCut, &sRiser, &sRiserRatio, &sRiserCut, &sEcho, &sTailsCut })
        s->a = a;
    reset();
}

void HandsUpDsp::reset()
{
    for (auto& v : voices)
        v.data = nullptr;
    roll.stop();
    phase = Phase::idle;
    numHeld = 0;
    sourceGain = sourceTarget = tailsGain = tailsTarget = 1.0f;
    impactPending = false;
    impactPos = -1;
    dropAtBeat = -1.0e9;
    buildValue = 0.0;
    for (auto& f : hpf)
        f.reset();
    for (auto& f : tailsLp)
        f.reset();
    for (auto& p : padFilters)
        for (auto& f : p)
            f.reset();
    for (auto* s : { &sHpf, &sPitch, &sMix, &sNoise, &sNoiseCut, &sRiser, &sRiserRatio, &sRiserCut, &sEcho, &sTailsCut })
        s->init = false;
    riserLp = {};
    noiseLp = {};
    reverb.reset();
    std::fill (echoL.begin(), echoL.end(), 0.0f);
    std::fill (echoR.begin(), echoR.end(), 0.0f);
    echoLpL = echoLpR = 0.0f;
    limEnv = 0.0f;
    pumpEnv = pumpLevel = gateEnv = 0.0f;
    braking = spinning = false;
    echoOutLeft = echoHoldLeft = 0;
    echoFeedback = 0.45f;
    sourceStep = rampStep;
    std::fill (capL.begin(), capL.end(), 0.0f);
    std::fill (capR.begin(), capR.end(), 0.0f);
    capPos = 0;
    pressure = atTarget = modTarget = 0.0f;
    knobBuild = false;
    hypePrev = -1.0f;
    padRollPrev = 0;
    riseLoopLive = haveLastBlock = false;
    glideSemis = glideTarget;
    for (auto& f : noiseBp)
        f.reset();
    telemetry.building.store (false, std::memory_order_relaxed);
    telemetry.progress.store (0.0f, std::memory_order_relaxed);
    telemetry.phase.store (0, std::memory_order_relaxed);
}

void HandsUpDsp::setMidi (const juce::MidiBuffer& m, int start, int count)
{
    midi = &m;
    midiStart = start;
    midiCount = count;
}

void HandsUpDsp::setKnobs (const float* v, int n)
{
    auto k = [&] (int i, float def) { return i < n ? v[i] : def; };
    settings.swing = juce::jlimit (0.0, 0.75, (double) k (swingKnob, 0.0f));
    settings.human = juce::jlimit (0.0, 0.2, (double) k (humanKnob, 0.05f));
    settings.freeHz = juce::jlimit (2.0, 64.0, (double) k (freeRateKnob, 16.0f));
    hpfAmount = juce::jlimit (0.0f, 1.0f, k (hpfAmountKnob, 1.0f));
    pitchDepth = juce::jlimit (0.0f, 24.0f, k (pitchDepthKnob, 12.0f));
    reverbAmount = juce::jlimit (0.0f, 1.0f, k (reverbAmountKnob, 1.0f));
    noiseAmount = juce::jlimit (0.0f, 1.0f, k (noiseAmountKnob, 1.0f));
    riserAmount = juce::jlimit (0.0f, 1.0f, k (riserAmountKnob, 1.0f));
    settings.velStart = juce::jlimit (0.0, 1.0, (double) k (velStartKnob, 0.4f));
    settings.velEnd = juce::jlimit (0.0, 1.0, (double) k (velEndKnob, 1.0f));
    reverbSize = juce::jlimit (0.0f, 1.0f, k (reverbSizeKnob, 0.7f));
    reverbDecay = juce::jlimit (0.0f, 1.0f, k (reverbDecayKnob, 0.8f));
    riserVoices = juce::jlimit (1, 7, juce::roundToInt (k (riserVoicesKnob, 7.0f)));
    riserDetune = juce::jlimit (0.0f, 1.0f, k (riserDetuneKnob, 0.4f));
    riserOctave = juce::jlimit (1, 5, juce::roundToInt (k (riserOctaveKnob, 3.0f)));
    pumpAmount = juce::jlimit (0.0f, 1.0f, k (pumpKnob, 0.0f));
    // MIX: -60 dB = off
    auto lin = [] (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); };
    riserLin = lin (k (riserLevelKnob, 6.0f));
    noiseLin = lin (k (noiseLevelKnob, 6.0f));
    impactLin = lin (k (impactLevelKnob, 0.0f));
    for (int e = 0; e < 5; ++e)
        fxStart[(size_t) e] = juce::jlimit (0.0f, 0.95f, k (firstStartKnob + e, 0.0f));
    for (int p = 0; p < numPads; ++p)
    {
        auto& pd = pads[(size_t) p];
        pd.pitch = k (padKnob (p, padPitch), 0.0f);
        pd.decay = k (padKnob (p, padDecay), 1.0f);
        pd.tone = k (padKnob (p, padTone), 0.0f);
        pd.gainDb = k (padKnob (p, padGain), 0.0f);
        pd.pan = k (padKnob (p, padPan), 0.3f);
    }
}

void HandsUpDsp::setChoices (const int* c, int n)
{
    auto ch = [&] (int i, int def) { return i < n ? c[i] : def; };
    const int riseIndex = ch (riseChoice, 4);
    settings.riseBars = riseBarsFor (riseIndex);
    riseLoop = riseIndex == riseLoopIndex;
    riseShape = juce::jlimit (0, 2, ch (riseShapeChoice, 0));
    settings.mode = static_cast<RollSettings::Mode> (juce::jlimit (0, 2, ch (rollChoice, 0)));
    settings.smooth = ch (rampStyleChoice, 0) == 1;
    settings.to64 = ch (rampTopChoice, 0) == 1;
    settings.rampFrom = juce::jlimit (0, 2, ch (rampFromChoice, 0));
    settings.fixedDivision = juce::jlimit (0, 5, ch (fixedDivChoice, 2));
    settings.feel = static_cast<RollSettings::Feel> (juce::jlimit (0, 2, ch (feelChoice, 0)));
    gapIndex = juce::jlimit (0, 3, ch (gapChoice, 0));
    impact = juce::jlimit (0, sounds::numImpacts - 1, ch (impactChoice, 0));
    downLength = juce::jlimit (0, 2, ch (downLengthChoice, 1));
    seqPattern = juce::jlimit (0, 3, ch (seqPatternChoice, 0));
    seqLength = seqLengthFor (ch (seqLengthChoice, 0));
    riserKey = juce::jlimit (0, 12, ch (riserKeyChoice, 0)); // 0: NOTE, 1..12: C..B
    riserType = juce::jlimit (0, numRiserTypes - 1, ch (riserTypeChoice, 0));
    noiseType = juce::jlimit (0, numNoiseTypes - 1, ch (noiseTypeChoice, 0));
    releaseFx = juce::jlimit (0, numReleaseFx - 1, ch (releaseFxChoice, 0));
    padRollIndex = juce::jlimit (0, 4, ch (padRollChoice, 2));
    for (int e = 0; e < 5; ++e)
        curves[(size_t) e] = juce::jlimit (0, hype::numCurves - 1, ch (hpfCurveChoice + e, e == 0 || e == 3 ? 1 : 0));
    for (int p = 0; p < numPads; ++p)
        pads[(size_t) p].sound = juce::jlimit (0, userSound, ch (firstPadSoundChoice + p, pads[(size_t) p].sound));
}

void HandsUpDsp::setSwitches (const bool* on, int n)
{
    auto sw = [&] (int i, bool def) { return i < n ? on[i] : def; };
    dropOnBar = sw (dropOnBarSwitch, false);
    keepTails = sw (keepTailsSwitch, false);
    seqOn = sw (seqSwitch, false);
    for (int e = 0; e < 5; ++e)
        fxOn[(size_t) e] = sw (hpfSwitch + e, true);
    for (int p = 0; p < numPads; ++p)
        pads[(size_t) p].on = sw (firstPadSwitch + p, p == 0);
    chop = sw (chopSwitch, false);
}

//==============================================================================
int HandsUpDsp::padsSwitchedOn() const noexcept
{
    int mask = 0;
    for (int p = 0; p < numPads; ++p)
        if (pads[(size_t) p].on)
            mask |= 1 << p;
    return mask; // none: the riser and the noise alone
}

const float* HandsUpDsp::padData (int pad, int& length, double& rateK) const noexcept
{
    const auto& pd = pads[(size_t) pad];
    if (pd.sound >= userSound)
    {
        const auto& slot = user[(size_t) pad];
        if (slot.current.empty())
            return nullptr;
        length = (int) slot.current.size();
        rateK = slot.rate / sampleRate;
        return slot.current.data();
    }
    const auto& b = bank[(size_t) pd.sound];
    if (b.empty())
        return nullptr;
    length = (int) b.size();
    rateK = 1.0;
    return b.data();
}

void HandsUpDsp::triggerHit (float velocity, int mask) noexcept
{
    for (int p = 0; p < numPads; ++p)
    {
        if ((mask & (1 << p)) == 0)
            continue;
        int len = 0;
        double rateK = 1.0;
        const float* data = padData (p, len, rateK);
        if (data == nullptr || len < 2)
            continue;
        // the ringing hits of this pad are damped by the new one (a fast roll
        // stays clear and does not pile up its tails); a free voice, else the
        // one furthest in its sound
        int best = -1;
        double bestPos = -1.0;
        for (int i = 0; i < maxVoices; ++i)
        {
            auto& v = voices[(size_t) i];
            if (v.data == nullptr)
            {
                if (best < 0 || voices[(size_t) best].data != nullptr)
                    best = i;
                continue;
            }
            if (v.pad == p)
                v.damped = true;
            if ((best < 0 || voices[(size_t) best].data != nullptr) && v.pos > bestPos)
            {
                bestPos = v.pos;
                best = i;
            }
        }
        const auto& pd = pads[(size_t) p];
        auto& v = voices[(size_t) best];
        const int n = ++padHitCount[(size_t) p];
        const float pan = juce::jlimit (0.0f, 1.0f, pd.pan) * ((n & 1) != 0 ? -1.0f : 1.0f);
        v.data = data;
        v.length = len;
        v.pos = 0.0;
        v.rate = rateK * std::exp2 (pd.pitch / 12.0);
        // velocity -> gain, linear; a full hit peaks near -7 dBFS
        v.gain = velocity * 0.5f;
        v.left = juce::jmin (1.0f, 1.0f - pan);
        v.right = juce::jmin (1.0f, 1.0f + pan);
        v.env = 1.0f;
        v.envMul = pd.decay >= 0.999f ? 1.0f : (float) std::exp (-1.0 / (0.015 * std::pow (100.0, (double) pd.decay) * sampleRate));
        v.pad = p;
        v.damped = false;
        telemetry.padHits[(size_t) p].fetch_add (1, std::memory_order_relaxed);
    }
}

void HandsUpDsp::startBuild (double beat, bool playing, bool down, int note) noexcept
{
    phase = down ? Phase::down : Phase::building;
    downMode = down;
    numHeld = 0;
    padMask = 0;
    sourceGain = sourceTarget = 1.0f;
    tailsTarget = 1.0f;
    dropAtBeat = -1.0e9;
    impactPending = false;
    braking = spinning = false;
    sourceStep = rampStep;
    echoOutLeft = 0;
    // 30 ms of lateness still counts as on the grid
    roll.start (beat, playing, 0.030 * lastBpm / 60.0, 0x48550000u + (std::uint32_t) note);
    buildOrigin = roll.getBuildOrigin();
    // AUTO RISE LOOP: from the note to the host's loop end
    riseLoopLive = riseLoop && ! down;
    if (riseLoopLive)
    {
        riseOrigin = buildOrigin;
        riseWanted = riseLoopTarget (beat, playing, roll.beatsPerBarCache);
        riseEnd = juce::jmax (riseWanted, riseOrigin + minRiseBeats);
    }
}

double HandsUpDsp::riseLoopTarget (double beat, bool playing, double bpb) const noexcept
{
    // the host loops, plays, and its loop's end is still ahead: there;
    // otherwise (no loop reported, loop off, stopped): 8 bars from the note
    if (hostLoopOn && playing && beat < hostLoopEnd - 1.0e-6)
        return hostLoopEnd;
    return buildOrigin + riseLoopFallbackBars * bpb;
}

double HandsUpDsp::riseLoopProgress (double beat) const noexcept
{
    return juce::jlimit (0.0, 1.0, (beat - riseOrigin) / juce::jmax (1.0e-9, riseEnd - riseOrigin));
}

void HandsUpDsp::retargetRise (double beat, bool playing, double bpb) noexcept
{
    const double want = riseLoopTarget (beat, playing, bpb);
    if (std::abs (want - riseWanted) < 1.0e-6)
        return;
    // a new end (the loop moved, appeared, went): the progress goes on from
    // where it is, at the speed that reaches 1 on the new end (never in less
    // than a quarter beat): no jump in the build, nor in the riser
    riseWanted = want;
    const double p = riseLoopProgress (beat);
    const double end = juce::jmax (want, beat + minRiseBeats);
    if (p >= 1.0)
    {
        riseOrigin = beat - 1.0; // complete: it stays at the top
        riseEnd = beat;
        return;
    }
    riseOrigin = (beat - p * end) / (1.0 - p);
    riseEnd = end;
}

void HandsUpDsp::release (double beat, double bps, std::int64_t) noexcept
{
    const double gap = gapBeatsFor (gapIndex);
    const double bpb = roll.beatsPerBarCache;
    double db;
    if (dropOnBar)
    {
        const double origin = playingNow ? 0.0 : buildOrigin;
        const double k = std::ceil ((beat - origin) / bpb - 1.0e-9);
        db = origin + k * bpb;
        // released just after a bar line (late): the drop is now
        if (beat - (db - bpb) <= 0.030 * lastBpm / 60.0 && db - beat > 1.0e-9)
            db = beat;
    }
    else
        db = beat + gap;
    dropBeat = db;
    cutBeat = juce::jmax (beat, db - gap);
    phase = Phase::pending;
    if (impact != sounds::impactNone && ! impacts[(size_t) impact].empty())
    {
        impactData = impacts[(size_t) impact].data();
        impactLength = (int) impacts[(size_t) impact].size();
        // the reverse swell ends on the drop; the others start on it
        impactStartBeat = impact == sounds::impactReverse ? dropBeat - impactLength * bps : dropBeat;
        impactPending = true;
    }
}

void HandsUpDsp::cutSources (std::int64_t sampleNow) noexcept
{
    roll.stop();
    const double secPerBeat = 60.0 / juce::jmax (20.0, lastBpm);
    switch (releaseFx)
    {
        case releaseEcho:
            // the last 1/8 note fades into the echo, which repeats for 4 beats
            sourceStep = (float) (1.0 / (juce::jlimit (0.04, 0.2, 0.5 * secPerBeat) * sampleRate));
            sourceTarget = 0.0f;
            echoOutLeft = (int) (juce::jlimit (0.04, 0.2, 0.5 * secPerBeat) * sampleRate);
            echoHoldLeft = (int) (4.0 * secPerBeat * sampleRate);
            break;
        case releaseBrake:
            // everything slows down to a stop over a beat (0.25 to 1.2 s), then the cut
            braking = true;
            brakeT = 0.0;
            brakeLen = juce::jlimit (0.25, 1.2, secPerBeat) * sampleRate;
            break;
        case releaseSpin:
            // cut, and the last moment played backwards, fast then slowing (half a beat, 0.3 to 0.9 s)
            sourceTarget = 0.0f;
            spinning = true;
            spinT = 0.0;
            spinLen = juce::jlimit (0.3, 0.9, 0.5 * secPerBeat * 2.0) * sampleRate;
            spinPos = (double) capPos;
            break;
        default:
            sourceTarget = 0.0f;
            break;
    }
    if (! keepTails && dropBeat > cutBeat + 1.0e-9)
        tailsTarget = 0.0f;
    telemetry.lastCutSample.store (sampleNow, std::memory_order_relaxed);
}

void HandsUpDsp::handleMidi (const juce::MidiMessage& m, double beat, double bps, bool playing, std::int64_t sampleNow) noexcept
{
    if (m.isNoteOn())
    {
        const int note = m.getNoteNumber();
        const bool down = note < splitNote;
        const bool live = (phase == Phase::building && ! down) || (phase == Phase::down && down);
        const bool fresh = ! live || (numHeld == 0 && ! knobBuild); // (a key on a build HYPE drives: it takes it over)
        if (fresh)
            startBuild (beat, playing, down, note);
        setRiserTarget (note, fresh); // a new build starts on the key; a key added while holding glides
        if (numHeld < (int) held.size())
            held[(size_t) numHeld++] = note;
        padMask |= padsSwitchedOn();
    }
    else if (m.isNoteOff())
    {
        const int note = m.getNoteNumber();
        bool found = false;
        for (int i = 0; i < numHeld; ++i)
            if (held[(size_t) i] == note)
            {
                for (int j = i + 1; j < numHeld; ++j) // (in order: the last one held is the riser's)
                    held[(size_t) j - 1] = held[(size_t) j];
                --numHeld;
                found = true;
                break;
            }
        if (found && numHeld > 0)
            setRiserTarget (held[(size_t) numHeld - 1], false); // back to the key still held
        if (! found || numHeld > 0)
            return;
        knobBuild = false; // (the key took the build over: HYPE must come back to rest to build again)
        if (phase == Phase::building)
            release (beat, bps, sampleNow);
        else if (phase == Phase::down)
        {
            roll.stop(); // the downlifter lets its hits ring
            phase = Phase::tails;
        }
    }
    else if (m.isChannelPressure())
        atTarget = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch())
    {
        for (int i = 0; i < numHeld; ++i)
            if (held[(size_t) i] == m.getNoteNumber())
                atTarget = (float) m.getAfterTouchValue() / 127.0f;
    }
    else if (m.isControllerOfType (1))
        modTarget = (float) m.getControllerValue() / 127.0f;
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        numHeld = 0;
        knobBuild = false;
        roll.stop();
        phase = Phase::idle;
        if (m.isAllSoundOff())
            for (auto& v : voices)
                v.data = nullptr;
    }
}

void HandsUpDsp::setRiserTarget (int note, bool jump) noexcept
{
    lastNote = note;
    glideTarget = riserSemisFor (note, riserOctave);
    if (jump)
        glideSemis = glideTarget;
}

//==============================================================================
void HandsUpDsp::processWet (juce::AudioBuffer<float>& buffer, int numSamples, const float* amount, const gk::BlockTiming& timing)
{
    juce::ScopedNoDenormals noDenormals;
    lastBpm = timing.bpm;
    playingNow = timing.isPlaying;
    const double bps = timing.beatsPerSample, bpb = timing.beatsPerBar, sr = sampleRate;
    roll.beatsPerBarCache = bpb;
    const int numCh = buffer.getNumChannels();
    float* outL = buffer.getWritePointer (0);
    float* outR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
    const std::int64_t clock = telemetry.sampleClock.load (std::memory_order_relaxed);
    numSamples = juce::jmin (numSamples, (int) preL.size());

    // AUTO RISE LOOP: follow the host's loop (its end, set before this block)
    if (! riseLoop)
        riseLoopLive = false;
    else
    {
        const double b0 = timing.beatsAtStart;
        const bool rising = phase == Phase::building || phase == Phase::pending;
        if (haveLastBlock && b0 < lastBlockEnd - 0.01)
        {
            // the host jumped back (its loop came round): a build still held starts
            // a new pass; a drop on its way keeps its distance from the release
            const double jump = lastBlockEnd - b0;
            if (phase == Phase::building && riseLoopLive && ! knobBuild)
            {
                roll.start (b0, timing.isPlaying, 0.030 * lastBpm / 60.0, 0x48550000u + (std::uint32_t) lastNote);
                buildOrigin = riseOrigin = roll.getBuildOrigin();
                riseWanted = riseLoopTarget (b0, timing.isPlaying, bpb);
                riseEnd = juce::jmax (riseWanted, riseOrigin + minRiseBeats);
            }
            else if (phase == Phase::pending || phase == Phase::gap)
            {
                cutBeat -= jump;
                dropBeat -= jump;
                if (impactPending)
                    impactStartBeat -= jump;
            }
        }
        if (rising && ! riseLoopLive && ! downMode)
        {
            // LOOP chosen during a build: from its 8 bars (the default), then the loop
            riseLoopLive = true;
            riseOrigin = buildOrigin;
            riseWanted = riseEnd = buildOrigin + riseLoopFallbackBars * bpb;
        }
        if (phase == Phase::building && riseLoopLive)
            retargetRise (b0, timing.isPlaying, bpb);
    }
    haveLastBlock = true;
    lastBlockEnd = timing.beatsAt (numSamples);

    // user samples: take the new ones (a swap: nothing is freed here; this
    // pad's hits on the old data stop)
    for (int p = 0; p < numPads; ++p)
    {
        auto& slot = user[(size_t) p];
        if (! slot.hasPending.load())
            continue;
        const juce::SpinLock::ScopedTryLockType tl (slot.lock);
        if (! tl.isLocked())
            continue;
        for (auto& v : voices)
            if (v.data != nullptr && v.data == slot.current.data())
                v.data = nullptr;
        std::swap (slot.current, slot.pending);
        slot.rate = slot.pendingRate;
        slot.hasPending.store (false);
    }

    // the sequencer's steps: the pattern, then the next ones when LENGTH chains them
    // every pad its own line; the roll fires on a step when one of the pads
    // switched on plays there, each pad then rolls its own step's chance
    const int lanesOn = padMask | padsSwitchedOn(); // (a build starting in this block takes the pads switched on)
    for (int s = 0; s < seqLength; ++s)
    {
        const auto a = (size_t) ((seqPattern + s / 16) % 4), b = (size_t) (s % 16);
        float top = 0.0f;
        for (int l = 0; l < numPads; ++l)
        {
            laneCopy[(size_t) l][(size_t) s] = patterns[(size_t) l][a][b].load (std::memory_order_relaxed);
            laneChanceCopy[(size_t) l][(size_t) s] = chances[(size_t) l][a][b].load (std::memory_order_relaxed);
            if ((lanesOn & (1 << l)) != 0)
                top = juce::jmax (top, laneCopy[(size_t) l][(size_t) s]);
        }
        stepCopy[(size_t) s] = top;
    }

    // per-pad tone filters and gains (per block)
    std::array<float, numPads> padLin {};
    for (int p = 0; p < numPads; ++p)
    {
        const auto& pd = pads[(size_t) p];
        padLin[(size_t) p] = pd.gainDb <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (pd.gainDb);
        if (pd.tone < -0.02f)
        {
            padFilterMode[(size_t) p] = 1;
            padC[(size_t) p] = gk::TptSvf::Coeffs::make (20000.0 * std::pow (0.05, (double) -pd.tone), sr, 0.707);
        }
        else if (pd.tone > 0.02f)
        {
            padFilterMode[(size_t) p] = 2;
            padC[(size_t) p] = gk::TptSvf::Coeffs::make (20.0 * std::pow (100.0, (double) pd.tone), sr, 0.707);
        }
        else
            padFilterMode[(size_t) p] = 0;
    }

    // the reverb: its decay follows the build (juce::Reverb smooths)
    {
        const double v = phase == Phase::down ? 1.0 - buildValue : buildValue;
        const float room = (float) juce::jlimit (0.0, 0.98, juce::jmap (hype::shape (hype::fromStart (v, fxStart[2]), hype::curveFromIndex (curves[2])),
                                                                         0.25 + 0.35 * (double) reverbSize, 0.5 + 0.48 * (double) reverbDecay));
        if (std::abs (room - appliedRoom) > 0.005f)
        {
            juce::Reverb::Parameters rp;
            rp.roomSize = room;
            rp.damping = 0.35f;
            rp.wetLevel = 0.5f;
            rp.dryLevel = 0.0f;
            rp.width = 1.0f;
            reverb.setParameters (rp);
            appliedRoom = room;
        }
    }

    RollSettings live = settings;
    live.sequencer = seqOn;
    live.steps = stepCopy.data();
    live.chances = nullptr; // (each line rolls its own chance)
    live.seqSteps = seqLength;

    // PUMP: every hit ducks the riser, the noise and the reverb, 2 ms down,
    // back up over 60 % of the interval between hits (25 to 300 ms)
    float pumpDecay = 0.0f, gateDecay = 0.0f;
    {
        const double iv = roll.intervalBeats() > 0.0 ? roll.intervalBeats() / juce::jmax (1.0e-9, bps) / sr : 1.0 / settings.freeHz;
        pumpDecay = (float) std::exp (-1.0 / (juce::jlimit (0.025, 0.3, 0.6 * iv) * sr));
        gateDecay = (float) std::exp (-1.0 / (juce::jlimit (0.008, 0.12, 0.3 * iv) * sr));
    }

    static const juce::MidiBuffer noMidi;
    const juce::MidiBuffer& events = midi != nullptr ? *midi : noMidi;
    auto it = events.findNextSamplePosition (midiStart);
    const auto end = events.cend();

    // the riser's note: the key played (gliding), or KEY's fixed note, in OCTAVE
    if (riserKey == 0)
        glideTarget = riserSemisFor (lastNote, riserOctave);
    else
        glideSemis = glideTarget = riserOctave * 12.0 + (riserKey - 1);
    double riserBase = 16.3516 * std::exp2 (glideSemis / 12.0);

    // PAD ROLL: the pads held in the window, on the host's grid
    const int hold = padHold.load (std::memory_order_relaxed);
    const double rollDiv = padRollBeatsFor (padRollIndex);
    if ((hold & ~padRollPrev) != 0 && (phase == Phase::idle || phase == Phase::tails) && ! braking)
        sourceTarget = 1.0f; // (after a drop the sources are muted: the pads play again)
    const int nRiser = riserVoices;
    gk::TptSvf::Coeffs filterC = hpfC;

    // the impact plays from this block sample on (one already playing: from 0)
    int impactFrom = impactPos >= 0 ? 0 : std::numeric_limits<int>::max();

    for (int i = 0; i < numSamples; ++i)
    {
        const double beat = timing.beatsAt (i);
        const std::int64_t now = clock + i;
        while (it != end && (*it).samplePosition - midiStart <= i && (*it).samplePosition < midiStart + midiCount)
        {
            handleMidi ((*it).getMessage(), beat, bps, timing.isPlaying, now);
            ++it;
        }

        // --- HYPE alone: up from rest = a build (no key needed: automation,
        // a hand on the knob), back to rest = the drop
        {
            const float h = juce::jlimit (0.0f, 1.0f, amount[i]);
            if (hypePrev >= 0.0f && ! knobBuild && h >= knobBuildOn && hypePrev < knobBuildOn && numHeld == 0
                && (phase == Phase::idle || phase == Phase::tails) && ! braking)
            {
                startBuild (beat, timing.isPlaying, false, firstBuildNote);
                setRiserTarget (firstBuildNote, true);
                padMask |= padsSwitchedOn();
                knobBuild = true;
            }
            else if (knobBuild && h < knobBuildOff)
            {
                knobBuild = false;
                if (numHeld == 0 && phase == Phase::building)
                    release (beat, bps, now);
            }
            hypePrev = h;
        }

        // --- PAD ROLL: a newly held pad hits at once when just after a grid
        // line (30 % of the division), otherwise on the next one; then on every line
        {
            const auto idx = (std::int64_t) std::floor (beat / rollDiv + 1.0e-9);
            const int fresh = hold & ~padRollPrev;
            int fire = 0;
            if (fresh != 0 && beat / rollDiv - (double) idx < 0.3)
                fire |= fresh;
            if (idx != padRollIdx)
                fire |= hold & padRollPrev;
            if (i == 0 || fresh != 0 || idx != padRollIdx)
            {
                padRollIdx = idx;
                padRollPrev = hold;
            }
            if (fire != 0 && phase != Phase::gap)
            {
                triggerHit (0.85f, fire);
                telemetry.padRollHits.fetch_add (1, std::memory_order_relaxed);
            }
        }
        if (hold == 0)
            padRollPrev = 0;

        // --- the riser's glide, the pressure
        glideSemis += (glideTarget - glideSemis) * glideCoef;
        if ((i & 15) == 0)
            riserBase = 16.3516 * std::exp2 (glideSemis / 12.0);
        pressure += (juce::jmax (atTarget, modTarget) - pressure) * pressureCoef;

        // --- the drop's timeline
        if (phase == Phase::pending && beat + 0.5 * bps >= cutBeat)
        {
            cutSources (now);
            phase = Phase::gap;
        }
        if (phase == Phase::gap && beat + 0.5 * bps >= dropBeat)
        {
            phase = Phase::tails;
            tailsTarget = 1.0f;
            dropAtBeat = dropBeat;
            telemetry.drops.fetch_add (1, std::memory_order_relaxed);
            telemetry.lastDropSample.store (now, std::memory_order_relaxed);
        }
        if (impactPending && beat + 0.5 * bps >= impactStartBeat)
        {
            impactPos = juce::jmax (0, (int) std::llround ((beat - impactStartBeat) / bps));
            if (impactPos >= impactLength) // REVERSE released with no time before the drop: its end, at once
                impactPos = juce::jmax (0, impactLength - (int) (0.15 * sr));
            impactPending = false;
            impactFrom = i;
        }

        // --- the build value
        const bool rising = phase == Phase::building || phase == Phase::pending;
        live.riseBars = settings.riseBars;
        live.reverse = false;
        const bool loopNow = rising && riseLoopLive;
        live.riseTotal = loopNow ? riseEnd - riseOrigin : 0.0;
        live.riseElapsed = loopNow ? beat - riseOrigin : 0.0;
        if (rising)
        {
            const float h = juce::jlimit (0.0f, 1.0f, amount[i]);
            if (settings.riseBars > 0 && ! knobBuild)
            {
                // AUTO RISE climbs on its own; HYPE pushes it further, all the way
                const double p = loopNow ? riseLoopProgress (beat)
                                         : juce::jlimit (0.0, 1.0, (beat - buildOrigin) / (settings.riseBars * bpb));
                const double a = hype::shape (p, hype::curveFromIndex (riseShape));
                buildValue = a + (double) h * (1.0 - a);
            }
            else
                buildValue = h; // (a build HYPE drives: the knob is the build)
            // pressure (aftertouch, the mod wheel) pushes the build further
            buildValue += (double) pressure * (1.0 - buildValue);
        }
        else if (phase == Phase::down)
        {
            live.riseBars = downBarsFor (downLength);
            live.reverse = true;
            const double p = juce::jlimit (0.0, 1.0, (beat - buildOrigin) / (live.riseBars * bpb));
            buildValue = 1.0 - hype::shape (p, hype::curveFromIndex (riseShape));
            if (p >= 1.0)
            {
                roll.stop();
                phase = Phase::tails;
            }
        }

        // --- the roll
        if (roll.isActive())
        {
            const auto hit = roll.tick (beat, bps, sr, bpb, amount[i], buildValue, live);
            int played = padMask;
            if (hit.fired)
            {
                if (seqOn)
                {
                    // the lines: each pad at its own step's velocity (and chance)
                    const int st = juce::jlimit (0, seqLength - 1, roll.getCurrentStep());
                    const float top = juce::jmax (1.0e-6f, stepCopy[(size_t) st]);
                    played = 0;
                    for (int l = 0; l < numPads; ++l)
                    {
                        if ((padMask & (1 << l)) == 0)
                            continue;
                        const float v = laneCopy[(size_t) l][(size_t) st];
                        const float c = laneChanceCopy[(size_t) l][(size_t) st];
                        if (v <= 0.0f)
                            continue;
                        if (c < 1.0f)
                        {
                            laneRng ^= laneRng << 13;
                            laneRng ^= laneRng >> 17;
                            laneRng ^= laneRng << 5;
                            if ((float) (laneRng & 0xFFFFFF) / (float) 0xFFFFFF >= c)
                                continue;
                        }
                        triggerHit (hit.velocity * v / top, 1 << l);
                        played |= 1 << l;
                    }
                }
                else
                    triggerHit (hit.velocity, padMask);
            }
            if (hit.fired && (played != 0 || ! seqOn))
            {
                pumpEnv = 1.0f;
                gateEnv = 1.0f;
                telemetry.hits.fetch_add (1, std::memory_order_relaxed);
                telemetry.lastVelocity.store (hit.velocity, std::memory_order_relaxed);
                if (hitLog != nullptr && hitLog->size() < hitLog->capacity())
                    hitLog->push_back ({ now, hit.velocity, roll.intervalBeats(), played });
            }
        }

        // --- BRAKE: the build's sound slows to a stop
        double brakeRate = 1.0;
        if (braking)
        {
            brakeT += 1.0;
            const double t = juce::jmin (1.0, brakeT / brakeLen);
            brakeRate = (1.0 - t) * (1.0 - 0.35 * t); // slows faster at the end
            if (t >= 1.0)
            {
                braking = false;
                sourceTarget = 0.0f;
            }
        }

        // --- the five effects' targets
        const bool sounding = rising || phase == Phase::down || braking || echoOutLeft > 0; // (ECHO: the riser fades into it)
        // (pads rolled with nothing building: the effects at rest)
        const double x = sounding || (downMode && phase == Phase::tails) || phase == Phase::gap || phase == Phase::pending ? buildValue : 0.0;
        const bool down = phase == Phase::down || (downMode && phase == Phase::tails);
        const double up = down ? 1.0 - x : x; // how far the downlifter went
        auto cv = [&] (int e, double v) { return hype::shape (hype::fromStart (v, fxStart[(size_t) e]), hype::curveFromIndex (curves[(size_t) e])); };
        const float fCut = fxOn[0] ? (float) (down ? 20000.0 * std::pow (0.015, cv (0, up) * hpfAmount) : hype::highPassHz (cv (0, x) * hpfAmount))
                                   : (down ? 20000.0f : 20.0f);
        const float pitchSt = fxOn[1] ? (float) (down ? -cv (1, up) * pitchDepth : hype::pitchSemitones (cv (1, x), pitchDepth)) : 0.0f;
        const float mix = fxOn[2] ? (float) hype::reverbMix (cv (2, down ? up : x) * reverbAmount) : 0.0f;
        const float echo = fxOn[2] ? (float) (0.35 * cv (2, down ? up : x) * reverbAmount) : 0.0f;
        const float nGain = fxOn[3] && sounding ? (float) hype::noiseGain (cv (3, x) * noiseAmount) * noiseLin : 0.0f;
        const float nCut = (float) hype::noiseCutoffHz (cv (3, x));
        const float rGain = fxOn[4] && sounding ? (float) hype::riserGain (cv (4, x) * riserAmount) * riserLin : 0.0f;
        const float rRatio = (float) (down ? std::exp2 (-cv (4, up)) : hype::riserRatio (cv (4, x)));
        const float rCut = (float) hype::riserCutoffHz (cv (4, x));

        const float cutoff = sHpf.next (fCut);
        const float pitchRatio = std::exp2 (sPitch.next (pitchSt) / 12.0f);
        const float mixS = sMix.next (mix), echoS = sEcho.next (echo);
        const float noiseG = sNoise.next (nGain), noiseC = sNoiseCut.next (nCut);
        const float riserG = sRiser.next (rGain), riserR = sRiserRatio.next (rRatio) * (float) brakeRate, riserC = sRiserCut.next (rCut);
        if ((i & 15) == 0)
            filterC = gk::TptSvf::Coeffs::make (juce::jlimit (15.0, 0.45 * sr, (double) cutoff), sr, 0.707);

        // --- the pads' hits
        std::array<float, numPads * 2> bus {};
        for (auto& v : voices)
        {
            if (v.data == nullptr)
                continue;
            const int ip = (int) v.pos;
            if (ip + 1 >= v.length)
            {
                v.data = nullptr;
                continue;
            }
            const float f = (float) (v.pos - ip);
            const float s = (v.data[ip] + f * (v.data[ip + 1] - v.data[ip])) * v.gain * v.env;
            bus[(size_t) v.pad * 2] += s * v.left;
            bus[(size_t) v.pad * 2 + 1] += s * v.right;
            v.pos += v.rate * pitchRatio * brakeRate;
            v.env *= v.envMul;
            if (v.damped)
                v.gain *= dampCoef;
            if (v.gain * v.env < 1.0e-5f)
                v.data = nullptr;
        }
        float l = 0.0f, r = 0.0f;
        for (int p = 0; p < numPads; ++p)
        {
            float a = bus[(size_t) p * 2], b = bus[(size_t) p * 2 + 1];
            if (padFilterMode[(size_t) p] == 1)
            {
                a = (float) padFilters[(size_t) p][0].processLowpass (a, padC[(size_t) p]);
                b = (float) padFilters[(size_t) p][1].processLowpass (b, padC[(size_t) p]);
            }
            else if (padFilterMode[(size_t) p] == 2)
            {
                a = (float) padFilters[(size_t) p][0].processHighpass (a, padC[(size_t) p]);
                b = (float) padFilters[(size_t) p][1].processHighpass (b, padC[(size_t) p]);
            }
            l += a * padLin[(size_t) p];
            r += b * padLin[(size_t) p];
        }
        // high-pass while building, low-pass closing in the downlifter
        if (down)
        {
            l = (float) hpf[0].processLowpass (l, filterC);
            r = (float) hpf[1].processLowpass (r, filterC);
        }
        else
        {
            l = (float) hpf[0].processHighpass (l, filterC);
            r = (float) hpf[1].processHighpass (r, filterC);
        }

        // --- PUMP's gain (the pads are not ducked: they are what pumps)
        pumpEnv *= pumpDecay;
        pumpLevel = pumpEnv > pumpLevel ? pumpLevel + (pumpEnv - pumpLevel) * pumpAttack : pumpEnv;
        const float duck = 1.0f - pumpAmount * 0.85f * pumpLevel;
        duckBuf[(size_t) i] = duck;

        // --- the riser: a 1..7 voice supersaw, spread in stereo, opening
        if (riserG > 1.0e-5f)
        {
            // SIREN: a vibrato that speeds up with the build (3 to 14 Hz, 0.8 semitone);
            // LASER: zaps, each one falling an octave, faster and faster (4 to 16 Hz)
            double vib = 1.0;
            if (riserType == riserSiren || riserType == riserLaser || riserType == riserWobble)
            {
                const double rate = riserType == riserLaser ? 4.0 + 12.0 * x : riserType == riserWobble ? 2.0 + 14.0 * x : 3.0 + 11.0 * x;
                sirenPhase += rate / sr;
                sirenPhase -= std::floor (sirenPhase);
                if (riserType == riserSiren)
                    vib = std::exp2 (0.8 / 12.0 * std::sin (juce::MathConstants<double>::twoPi * sirenPhase));
                else if (riserType == riserLaser)
                    vib = std::exp2 (0.5 - sirenPhase);
            }
            // PULSE: its width narrows with the build (50 % to 10 %)
            const double width = 0.5 - 0.4 * x;
            static constexpr int chordTones[] { 0, 7, 12, 4, 16, 19, 24 }; // CHORD: the voices on a major chord
            float rl = 0.0f, rr = 0.0f;
            for (int k = 0; k < nRiser; ++k)
            {
                const double spread = nRiser == 1 ? 0.0 : (2.0 * k / (nRiser - 1) - 1.0);
                double hz = riserBase * riserR * vib * std::exp2 (spread * riserDetune * 0.4 / 12.0);
                if (riserType == riserChord)
                    hz *= std::exp2 (chordTones[k] / 12.0);
                const double dt = juce::jmin (0.45, hz / sr);
                auto& ph = riserPhase[(size_t) k];
                ph += dt;
                ph -= std::floor (ph);
                auto saw = [] (double p, double d) { return (float) (2.0 * p - 1.0) - polyBlep (p, d); };
                float osc;
                if (riserType == riserSquare)
                {
                    double ph2 = ph + 0.5;
                    ph2 -= std::floor (ph2);
                    osc = (ph < 0.5 ? 0.8f : -0.8f) + 0.8f * (polyBlep (ph, dt) - polyBlep (ph2, dt));
                }
                else if (riserType == riserSine || riserType == riserLaser)
                    osc = 1.4f * (float) std::sin (juce::MathConstants<double>::twoPi * ph);
                else if (riserType == riserPulse)
                {
                    double ph2 = ph + width;
                    ph2 -= std::floor (ph2);
                    osc = 0.8f * (saw (ph, dt) - saw (ph2, dt));
                }
                else if (riserType == riserOrgan)
                {
                    const double w = juce::MathConstants<double>::twoPi * ph;
                    osc = 0.9f * (float) (std::sin (w) + 0.5 * std::sin (2.0 * w) + 0.3 * std::sin (4.0 * w));
                }
                else if (riserType == riserHoover)
                {
                    // a saw and its octave below, the lower one detuned: thick, a bit nasal
                    auto& sub = riserSub[(size_t) k];
                    const double dts = dt * 0.5 * 1.004;
                    sub += dts;
                    sub -= std::floor (sub);
                    osc = 0.7f * saw (ph, dt) + 0.6f * saw (sub, dts);
                }
                else
                    osc = saw (ph, dt);
                const float pan = (float) spread * 0.7f;
                rl += osc * (1.0f - juce::jmax (0.0f, pan));
                rr += osc * (1.0f + juce::jmin (0.0f, pan));
            }
            if (riserType == riserWobble) // WOBBLE: its level throbs, faster and faster
            {
                const float t = 0.55f + 0.45f * (float) std::sin (juce::MathConstants<double>::twoPi * sirenPhase);
                rl *= t;
                rr *= t;
            }
            const float g = riserG / std::sqrt ((float) nRiser);
            const float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * riserC / (float) sr);
            riserLp[0] += a * (rl * g - riserLp[0]);
            riserLp[1] += a * (rr * g - riserLp[1]);
            l += riserLp[0] * duck;
            r += riserLp[1] * duck;
        }
        // --- the noise whoosh
        // GATED: the noise opens on every hit and closes before the next
        gateEnv *= gateDecay;
        if (noiseG > 1.0e-5f)
        {
            if (noiseType == noiseSweep)
            {
                // a resonant band rising 300 Hz -> 12 kHz
                if ((i & 15) == 0)
                    noiseBpC = gk::TptSvf::Coeffs::make (juce::jlimit (100.0, 0.45 * sr, 300.0 * std::pow (40.0, cv (3, x))), sr, 4.0);
                const float k = noiseG * 2.4f;
                l += (float) noiseBp[0].processBandpass (white (noiseRng), noiseBpC) * k * duck;
                r += (float) noiseBp[1].processBandpass (white (noiseRng), noiseBpC) * k * duck;
            }
            else
            {
                // WASH (and GATED): a low-pass opening 400 Hz -> 14 kHz; DARK: 150 Hz -> 2.4 kHz
                const float fc = (noiseType == noiseDark ? (float) (150.0 * std::pow (16.0, cv (3, x))) : noiseC) * (float) juce::jmax (0.02, brakeRate);
                const float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);
                noiseLp[0] += a * (white (noiseRng) - noiseLp[0]);
                noiseLp[1] += a * (white (noiseRng) - noiseLp[1]);
                float k = noiseG * (1.0f + 0.6f * (1.0f - a)) * (noiseType == noiseDark ? 1.6f : 1.0f); // (the low-pass takes level: given back)
                if (noiseType == noiseGated)
                    k *= 1.3f * juce::jmin (1.0f, gateEnv * 1.6f);
                l += noiseLp[0] * k * duck;
                r += noiseLp[1] * k * duck;
            }
        }

        if (braking)
        {
            // the energy goes with the speed (the noise is not a turntable: it fades sooner)
            const float g = (float) juce::jmin (1.0, brakeRate * 1.6);
            l *= g;
            r *= g;
        }

        // --- the 5 ms ramps (cut, gap; ECHO's fade is longer)
        if (sourceGain < sourceTarget)
            sourceGain = juce::jmin (sourceTarget, sourceGain + rampStep);
        else if (sourceGain > sourceTarget)
            sourceGain = juce::jmax (sourceTarget, sourceGain - sourceStep);
        if (tailsGain < tailsTarget)
            tailsGain = juce::jmin (tailsTarget, tailsGain + rampStep);
        else if (tailsGain > tailsTarget)
            tailsGain = juce::jmax (tailsTarget, tailsGain - rampStep);
        if (sourceGain <= 0.0f && sourceTarget <= 0.0f)
        {
            for (auto& v : voices)
                v.data = nullptr;
            riserLp = {};
            noiseLp = {};
        }

        float ol = l * sourceGain, orr = r * sourceGain;
        // SPIN: the last moment, backwards, from 3x down to a stop
        if (spinning)
        {
            spinT += 1.0;
            const double t = juce::jmin (1.0, spinT / spinLen);
            const double speed = 3.0 * (1.0 - t) * (1.0 - t);
            spinPos -= speed;
            const int capLen = (int) capL.size();
            while (spinPos < 0.0)
                spinPos += capLen;
            const int a = (int) spinPos % capLen, b = (a + 1) % capLen;
            const float f = (float) (spinPos - std::floor (spinPos));
            const float g = (float) std::pow (1.0 - t, 0.7) * 1.1f;
            ol += (capL[(size_t) a] + f * (capL[(size_t) b] - capL[(size_t) a])) * g;
            orr += (capR[(size_t) a] + f * (capR[(size_t) b] - capR[(size_t) a])) * g;
            if (t >= 1.0)
                spinning = false;
        }
        else if (! capL.empty())
        {
            capL[(size_t) capPos] = ol;
            capR[(size_t) capPos] = orr;
            if (++capPos >= (int) capL.size())
                capPos = 0;
        }
        preL[(size_t) i] = ol;
        preR[(size_t) i] = orr;
        sendL[(size_t) i] = ol * mixS;
        sendR[(size_t) i] = orr * mixS;
        // ECHO: the fading sound goes into the echo in full
        echoSendBuf[(size_t) i] = echoOutLeft > 0 ? 1.0f : echoS;
        if (echoOutLeft > 0)
            --echoOutLeft;
        outL[i] = tailsGain; // (the tails' gain, per sample, until the output is written below)
    }

    // --- reverb (wet only) and echo, the tails' low-pass after the drop, the impact
    reverb.processStereo (sendL.data(), sendR.data(), numSamples);
    const int echoLen = (int) echoL.size();
    const int delay = juce::jlimit (1, echoLen - 2, (int) std::lround (0.75 / juce::jmax (1.0e-9, bps)));
    // ECHO out: the echo's feedback goes up for 4 beats, then back
    echoFeedback += ((echoHoldLeft > 0 ? 0.62f : 0.45f) - echoFeedback) * 0.2f;
    echoHoldLeft = juce::jmax (0, echoHoldLeft - numSamples);
    const float echoLpA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 4000.0f / (float) sampleRate);
    gk::TptSvf::Coeffs tc = tailsC;
    for (int i = 0; i < numSamples; ++i)
    {
        const float tg = outL[i];
        // echo: a dotted eighth, ping-pong, filtered feedback
        int rd = echoPos - delay;
        if (rd < 0)
            rd += echoLen;
        const float el = echoL[(size_t) rd], er = echoR[(size_t) rd];
        echoLpL += echoLpA * (el - echoLpL);
        echoLpR += echoLpA * (er - echoLpR);
        echoL[(size_t) echoPos] = preL[(size_t) i] * echoSendBuf[(size_t) i] + echoFeedback * echoLpR;
        echoR[(size_t) echoPos] = preR[(size_t) i] * echoSendBuf[(size_t) i] + echoFeedback * echoLpL;
        if (++echoPos >= echoLen)
            echoPos = 0;

        float tl = sendL[(size_t) i] + el, tr = sendR[(size_t) i] + er;
        // after the drop, the tails close over two beats (open while building)
        const double since = timing.beatsAt (i) - dropAtBeat;
        const bool dropped = dropAtBeat > -1.0e8 && since >= 0.0;
        const float target = dropped ? (float) (20000.0 * std::pow (0.025, juce::jlimit (0.0, 1.0, since / 2.0))) : 20000.0f;
        const float tcut = sTailsCut.next (target);
        if ((i & 15) == 0)
            tc = gk::TptSvf::Coeffs::make (juce::jlimit (20.0, 0.45 * sampleRate, (double) tcut), sampleRate, 0.707);
        // (always running: no jump when it starts closing; at 20 kHz it only
        // dulls the very top of the reverb)
        tl = (float) tailsLp[0].processLowpass (tl, tc);
        tr = (float) tailsLp[1].processLowpass (tr, tc);
        tl *= tg * duckBuf[(size_t) i]; // the gap's mute after the filter: silence is silence (and PUMP)
        tr *= tg * duckBuf[(size_t) i];
        float il = 0.0f;
        if (impactPos >= 0 && i >= impactFrom)
        {
            il = impactData[impactPos] * 0.9f * impactLin;
            if (++impactPos >= impactLength)
                impactPos = -1;
        }
        // the bus limiter: everything rising at once stays under -1.5 dBFS
        // (instant attack on the peak, 150 ms release; transparent below)
        // (-2.5 dB of headroom first: it only touches the very top)
        float yl = (preL[(size_t) i] + tl + il) * 0.75f, yr = (preR[(size_t) i] + tr + il) * 0.75f;
        const float peak = juce::jmax (std::abs (yl), std::abs (yr));
        limEnv = peak > limEnv ? peak : limEnv * limRelease + (1.0f - limRelease) * peak;
        if (limEnv > limCeiling)
        {
            const float g = limCeiling / limEnv;
            yl *= g;
            yr *= g;
        }
        outL[i] = yl;
        if (outR != nullptr)
            outR[i] = yr;
    }
    hpfC = filterC;
    tailsC = tc;
    for (int ch = 2; ch < numCh; ++ch)
        buffer.clear (ch, 0, numSamples);

    // --- telemetry
    telemetry.sampleClock.store (clock + numSamples, std::memory_order_relaxed);
    telemetry.bpm.store ((float) timing.bpm, std::memory_order_relaxed);
    telemetry.building.store (roll.isActive(), std::memory_order_relaxed);
    telemetry.progress.store ((float) roll.progress(), std::memory_order_relaxed);
    telemetry.build.store ((float) buildValue, std::memory_order_relaxed);
    telemetry.riserHz.store ((float) (16.3516 * std::exp2 (glideSemis / 12.0)), std::memory_order_relaxed);
    telemetry.pressure.store (pressure, std::memory_order_relaxed);
    telemetry.intervalBeats.store ((float) roll.intervalBeats(), std::memory_order_relaxed);
    telemetry.phase.store ((int) phase, std::memory_order_relaxed);
    telemetry.step.store (seqOn && roll.isActive() ? roll.getCurrentStep() % 16 : -1, std::memory_order_relaxed);
    telemetry.seqPattern.store ((seqPattern + roll.getCurrentStep() / 16) % 4, std::memory_order_relaxed);
    {
        const double beat = timing.beatsAt (numSamples);
        float left = -1.0f;
        if (phase == Phase::building && settings.riseBars > 0 && riseLoopLive)
            left = (float) juce::jmax (0.0, (juce::jmax (riseEnd, riseWanted) - beat) / bpb);
        else if (phase == Phase::building && settings.riseBars > 0)
            left = (float) juce::jmax (0.0, (settings.riseBars * bpb - (beat - buildOrigin)) / bpb);
        else if (phase == Phase::pending || phase == Phase::gap)
            left = (float) juce::jmax (0.0, (dropBeat - beat) / bpb);
        else if (phase == Phase::down)
            left = (float) juce::jmax (0.0, (downBarsFor (downLength) * bpb - (beat - buildOrigin)) / bpb);
        telemetry.barsLeft.store (left, std::memory_order_relaxed);
        // AUTO RISE LOOP: the host's loop, or none (8 bars)
        const bool followed = riseLoop && hostLoopOn && timing.isPlaying && timing.beatsAtStart < hostLoopEnd - 1.0e-6;
        telemetry.riseLoop.store (riseLoop ? (followed ? 1 : 2) : 0, std::memory_order_relaxed);
        telemetry.hostLoopBars.store (hostLoopOn ? (float) ((hostLoopEnd - hostLoopStart) / bpb) : 0.0f, std::memory_order_relaxed);
    }
}
} // namespace hu
