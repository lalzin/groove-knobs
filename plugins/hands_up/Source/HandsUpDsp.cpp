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
        {
            patterns[(size_t) a][(size_t) s].store (p[a][s], std::memory_order_relaxed);
            chances[(size_t) a][(size_t) s].store (1.0f, std::memory_order_relaxed);
        }
}

void HandsUpDsp::setChance (int pattern, int step, float chance) noexcept
{
    chances[(size_t) juce::jlimit (0, 3, pattern)][(size_t) juce::jlimit (0, 15, step)].store (juce::jlimit (0.0f, 1.0f, chance),
                                                                                                 std::memory_order_relaxed);
}

float HandsUpDsp::getChance (int pattern, int step) const noexcept
{
    return chances[(size_t) juce::jlimit (0, 3, pattern)][(size_t) juce::jlimit (0, 15, step)].load (std::memory_order_relaxed);
}

void HandsUpDsp::setStep (int pattern, int step, float velocity) noexcept
{
    patterns[(size_t) juce::jlimit (0, 3, pattern)][(size_t) juce::jlimit (0, 15, step)].store (juce::jlimit (0.0f, 1.0f, velocity),
                                                                                                  std::memory_order_relaxed);
}

float HandsUpDsp::getStep (int pattern, int step) const noexcept
{
    return patterns[(size_t) juce::jlimit (0, 3, pattern)][(size_t) juce::jlimit (0, 15, step)].load (std::memory_order_relaxed);
}

void HandsUpDsp::randomisePattern (int pattern, juce::Random& rng) noexcept
{
    generatePattern (pattern, genGroove, rng);
}

void HandsUpDsp::generatePattern (int pattern, int style, juce::Random& rng) noexcept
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
        setStep (pattern, s, v[(size_t) s]);
        setChance (pattern, s, c[(size_t) s]);
    }
}

void HandsUpDsp::fillPattern (int pattern, bool on) noexcept
{
    for (int s = 0; s < 16; ++s)
    {
        setStep (pattern, s, on ? 1.0f : 0.0f);
        setChance (pattern, s, 1.0f);
    }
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
    settings.riseBars = riseBarsFor (ch (riseChoice, 4));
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
    for (int e = 0; e < 5; ++e)
        curves[(size_t) e] = juce::jlimit (0, 2, ch (hpfCurveChoice + e, e == 0 || e == 3 ? 1 : 0));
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

void HandsUpDsp::triggerHit (float velocity, double) noexcept
{
    for (int p = 0; p < numPads; ++p)
    {
        if ((padMask & (1 << p)) == 0)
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
    // 30 ms of lateness still counts as on the grid
    roll.start (beat, playing, 0.030 * lastBpm / 60.0, 0x48550000u + (std::uint32_t) note);
    buildOrigin = roll.getBuildOrigin();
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
    sourceTarget = 0.0f;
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
        noteKey = note % 12; // the riser's note when KEY is NOTE
        const bool live = (phase == Phase::building && ! down) || (phase == Phase::down && down);
        if (! live || numHeld == 0)
            startBuild (beat, playing, down, note);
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
                held[(size_t) i] = held[(size_t) --numHeld];
                found = true;
                break;
            }
        if (! found || numHeld > 0)
            return;
        if (phase == Phase::building)
            release (beat, bps, sampleNow);
        else if (phase == Phase::down)
        {
            roll.stop(); // the downlifter lets its hits ring
            phase = Phase::tails;
        }
    }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    {
        numHeld = 0;
        roll.stop();
        phase = Phase::idle;
        if (m.isAllSoundOff())
            for (auto& v : voices)
                v.data = nullptr;
    }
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
    for (int s = 0; s < seqLength; ++s)
    {
        const auto a = (size_t) ((seqPattern + s / 16) % 4), b = (size_t) (s % 16);
        stepCopy[(size_t) s] = patterns[a][b].load (std::memory_order_relaxed);
        chanceCopy[(size_t) s] = chances[a][b].load (std::memory_order_relaxed);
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
        const float room = (float) juce::jlimit (0.0, 0.98, juce::jmap (hype::shape (v, hype::curveFromIndex (curves[2])),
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
    live.chances = chanceCopy.data();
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

    const int key = riserKey == 0 ? noteKey : riserKey - 1;
    const double riserBase = 16.3516 * std::exp2 ((double) riserOctave + key / 12.0); // the KEY's note in OCTAVE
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
        if (rising)
        {
            const float h = juce::jlimit (0.0f, 1.0f, amount[i]);
            if (settings.riseBars > 0)
            {
                const double p = juce::jlimit (0.0, 1.0, (beat - buildOrigin) / (settings.riseBars * bpb));
                buildValue = juce::jmax ((double) h, hype::shape (p, hype::curveFromIndex (riseShape)));
            }
            else
                buildValue = h;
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
            if (hit.fired)
            {
                triggerHit (hit.velocity, 1.0);
                pumpEnv = 1.0f;
                gateEnv = 1.0f;
                telemetry.hits.fetch_add (1, std::memory_order_relaxed);
                telemetry.lastVelocity.store (hit.velocity, std::memory_order_relaxed);
                if (hitLog != nullptr && hitLog->size() < hitLog->capacity())
                    hitLog->push_back ({ now, hit.velocity, roll.intervalBeats(), padMask });
            }
        }

        // --- the five effects' targets
        const bool sounding = rising || phase == Phase::down;
        const double x = buildValue;
        const bool down = phase == Phase::down || (downMode && phase == Phase::tails);
        const double up = down ? 1.0 - x : x; // how far the downlifter went
        auto cv = [&] (int e, double v) { return hype::shape (v, hype::curveFromIndex (curves[(size_t) e])); };
        const float fCut = fxOn[0] ? (float) (down ? 20000.0 * std::pow (0.015, cv (0, up) * hpfAmount) : hype::highPassHz (cv (0, x) * hpfAmount))
                                   : (down ? 20000.0f : 20.0f);
        const float pitchSt = fxOn[1] ? (float) (down ? -cv (1, up) * pitchDepth : hype::pitchSemitones (cv (1, x), pitchDepth)) : 0.0f;
        const float mix = fxOn[2] ? (float) hype::reverbMix (cv (2, down ? up : x) * reverbAmount) : 0.0f;
        const float echo = fxOn[2] ? (float) (0.35 * cv (2, down ? up : x) * reverbAmount) : 0.0f;
        const float nGain = fxOn[3] && sounding ? (float) hype::noiseGain (cv (3, x) * noiseAmount) : 0.0f;
        const float nCut = (float) hype::noiseCutoffHz (cv (3, x));
        const float rGain = fxOn[4] && sounding ? (float) hype::riserGain (cv (4, x) * riserAmount) : 0.0f;
        const float rRatio = (float) (down ? std::exp2 (-cv (4, up)) : hype::riserRatio (cv (4, x)));
        const float rCut = (float) hype::riserCutoffHz (cv (4, x));

        const float cutoff = sHpf.next (fCut);
        const float pitchRatio = std::exp2 (sPitch.next (pitchSt) / 12.0f);
        const float mixS = sMix.next (mix), echoS = sEcho.next (echo);
        const float noiseG = sNoise.next (nGain), noiseC = sNoiseCut.next (nCut);
        const float riserG = sRiser.next (rGain), riserR = sRiserRatio.next (rRatio), riserC = sRiserCut.next (rCut);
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
            v.pos += v.rate * pitchRatio;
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
            // SIREN: a vibrato that speeds up with the build (3 to 14 Hz, 0.8 semitone)
            double vib = 1.0;
            if (riserType == riserSiren)
            {
                sirenPhase += (3.0 + 11.0 * x) / sr;
                sirenPhase -= std::floor (sirenPhase);
                vib = std::exp2 (0.8 / 12.0 * std::sin (juce::MathConstants<double>::twoPi * sirenPhase));
            }
            float rl = 0.0f, rr = 0.0f;
            for (int k = 0; k < nRiser; ++k)
            {
                const double spread = nRiser == 1 ? 0.0 : (2.0 * k / (nRiser - 1) - 1.0);
                const double hz = riserBase * riserR * vib * std::exp2 (spread * riserDetune * 0.4 / 12.0);
                const double dt = hz / sr;
                auto& ph = riserPhase[(size_t) k];
                ph += dt;
                ph -= std::floor (ph);
                float osc;
                if (riserType == riserSquare)
                {
                    double ph2 = ph + 0.5;
                    ph2 -= std::floor (ph2);
                    osc = (ph < 0.5 ? 0.8f : -0.8f) + 0.8f * (polyBlep (ph, dt) - polyBlep (ph2, dt));
                }
                else if (riserType == riserSine)
                    osc = 1.4f * (float) std::sin (juce::MathConstants<double>::twoPi * ph);
                else
                    osc = (float) (2.0 * ph - 1.0) - polyBlep (ph, dt);
                const float pan = (float) spread * 0.7f;
                rl += osc * (1.0f - juce::jmax (0.0f, pan));
                rr += osc * (1.0f + juce::jmin (0.0f, pan));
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
                const float fc = noiseType == noiseDark ? (float) (150.0 * std::pow (16.0, cv (3, x))) : noiseC;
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

        // --- the 5 ms ramps (cut, gap)
        if (sourceGain < sourceTarget)
            sourceGain = juce::jmin (sourceTarget, sourceGain + rampStep);
        else if (sourceGain > sourceTarget)
            sourceGain = juce::jmax (sourceTarget, sourceGain - rampStep);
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

        preL[(size_t) i] = l * sourceGain;
        preR[(size_t) i] = r * sourceGain;
        sendL[(size_t) i] = preL[(size_t) i] * mixS;
        sendR[(size_t) i] = preR[(size_t) i] * mixS;
        echoSendBuf[(size_t) i] = echoS;
        outL[i] = tailsGain; // (the tails' gain, per sample, until the output is written below)
    }

    // --- reverb (wet only) and echo, the tails' low-pass after the drop, the impact
    reverb.processStereo (sendL.data(), sendR.data(), numSamples);
    const int echoLen = (int) echoL.size();
    const int delay = juce::jlimit (1, echoLen - 2, (int) std::lround (0.75 / juce::jmax (1.0e-9, bps)));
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
        echoL[(size_t) echoPos] = preL[(size_t) i] * echoSendBuf[(size_t) i] + 0.45f * echoLpR;
        echoR[(size_t) echoPos] = preR[(size_t) i] * echoSendBuf[(size_t) i] + 0.45f * echoLpL;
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
            il = impactData[impactPos] * 0.9f;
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
    telemetry.intervalBeats.store ((float) roll.intervalBeats(), std::memory_order_relaxed);
    telemetry.phase.store ((int) phase, std::memory_order_relaxed);
    telemetry.step.store (seqOn && roll.isActive() ? roll.getCurrentStep() % 16 : -1, std::memory_order_relaxed);
    telemetry.seqPattern.store ((seqPattern + roll.getCurrentStep() / 16) % 4, std::memory_order_relaxed);
    {
        const double beat = timing.beatsAt (numSamples);
        float left = -1.0f;
        if (phase == Phase::building && settings.riseBars > 0)
            left = (float) juce::jmax (0.0, (settings.riseBars * bpb - (beat - buildOrigin)) / bpb);
        else if (phase == Phase::pending || phase == Phase::gap)
            left = (float) juce::jmax (0.0, (dropBeat - beat) / bpb);
        else if (phase == Phase::down)
            left = (float) juce::jmax (0.0, (downBarsFor (downLength) * bpb - (beat - buildOrigin)) / bpb);
        telemetry.barsLeft.store (left, std::memory_order_relaxed);
    }
}
} // namespace hu
