#include "FrenchFilterBuild.h"

namespace ff
{
using namespace gk::dspmath;

namespace
{
float num (const juce::var& section, const char* key, float fallback)
{
    const auto v = section.getProperty (key, fallback);
    return v.isDouble() || v.isInt() || v.isInt64() ? (float) (double) v : fallback;
}

double barsPhase (double beats, double bars, double beatsPerBar) noexcept
{
    return frac (beats / (juce::jmax (0.25, beatsPerBar) * juce::jmax (1.0e-3, bars)));
}

/** One-pole low-pass coefficient for a cutoff (Hz). */
float onePole (double hz, double sr) noexcept
{
    return (float) (1.0 - std::exp (-2.0 * pi * juce::jlimit (5.0, 0.45 * sr, hz) / sr));
}

/** A smoother is "off" once it has settled on exactly 0. */
bool isOff (const gk::SmoothParam& s) noexcept { return s.isSettled() && juce::exactlyEqual (s.getCurrent(), 0.0f); }
} // namespace

BuildSettings BuildSettings::fromJson (const juce::var& b)
{
    BuildSettings s;
    if (! b.isObject())
        return s;
    const auto rise = b.getProperty ("rise", {});
    if (rise.isObject())
    {
        s.riseMix = juce::jlimit (0.0f, 1.0f, num (rise, "mix", 0.0f));
        s.riseBars = juce::jlimit (0.25f, 32.0f, num (rise, "bars", s.riseBars));
        s.riseFeedback = juce::jlimit (-0.9f, 0.9f, num (rise, "feedback", s.riseFeedback));
        s.riseMinHz = juce::jlimit (20.0f, 10000.0f, num (rise, "minHz", s.riseMinHz));
        s.riseMaxHz = juce::jlimit (s.riseMinHz * 1.5f, 18000.0f, num (rise, "maxHz", s.riseMaxHz));
        s.riseStart = juce::jlimit (0.0f, 0.95f, num (rise, "start", s.riseStart));
        s.riseDirection = num (rise, "direction", 1.0f) < 0.0f ? -1.0f : 1.0f;
    }
    const auto gate = b.getProperty ("gate", {});
    if (gate.isObject())
    {
        s.gateDepth = juce::jlimit (0.0f, 1.0f, num (gate, "depth", 0.0f));
        s.gateStart = juce::jlimit (0.0f, 0.95f, num (gate, "start", s.gateStart));
        s.gateFromSteps = juce::jlimit (0.25f, 16.0f, num (gate, "fromSteps", s.gateFromSteps));
        s.gateToSteps = juce::jlimit (s.gateFromSteps, 16.0f, num (gate, "toSteps", s.gateToSteps));
        s.gateDuty = juce::jlimit (0.2f, 0.85f, num (gate, "duty", s.gateDuty));
    }
    const auto noise = b.getProperty ("noise", {});
    if (noise.isObject())
    {
        s.noiseLevel = juce::jlimit (0.0f, 1.0f, num (noise, "level", 0.0f));
        s.noiseCurve = juce::jlimit (0.5f, 4.0f, num (noise, "curve", s.noiseCurve));
        s.noiseStart = juce::jlimit (0.0f, 0.95f, num (noise, "start", s.noiseStart));
        s.noiseFollowsInput = (bool) noise.getProperty ("followInput", true);
    }
    const auto delay = b.getProperty ("delay", {});
    if (delay.isObject())
    {
        s.delaySend = juce::jlimit (0.0f, 1.0f, num (delay, "send", 0.0f));
        s.delayFeedback = juce::jlimit (0.0f, 0.85f, num (delay, "feedback", s.delayFeedback));
        s.delayBeats = juce::jlimit (0.0625f, 2.0f, num (delay, "beats", s.delayBeats));
        s.delayLowCutHz = juce::jlimit (20.0f, 2000.0f, num (delay, "lowCutHz", s.delayLowCutHz));
        s.delayHighCutHz = juce::jlimit (1000.0f, 20000.0f, num (delay, "highCutHz", s.delayHighCutHz));
        s.delayStart = juce::jlimit (0.0f, 0.95f, num (delay, "start", s.delayStart));
        s.delayPingPong = (bool) delay.getProperty ("pingPong", false);
    }
    const auto width = b.getProperty ("width", {});
    if (width.isObject())
    {
        s.width = juce::jlimit (0.0f, 1.5f, num (width, "amount", 0.0f));
        s.widthLowCutHz = juce::jlimit (60.0f, 1000.0f, num (width, "lowCutHz", s.widthLowCutHz));
        s.widthStart = juce::jlimit (0.0f, 0.95f, num (width, "start", s.widthStart));
    }
    return s;
}

BuildTargets BuildTargets::compute (const BuildSettings& s, float amount) noexcept
{
    const float a = clamp01 (amount);
    BuildTargets t;
    t.rise = s.riseMix * smoothstep (s.riseStart, 1.0f, a);
    t.gate = s.gateDepth * smoothstep (s.gateStart, 1.0f, a);
    t.gateProgress = clamp01 ((a - s.gateStart) / (1.0f - s.gateStart));
    t.noise = s.noiseLevel * std::pow (smoothstep (s.noiseStart, 1.0f, a), s.noiseCurve);
    const float d = smoothstep (s.delayStart, 1.0f, a);
    t.delaySend = s.delaySend * d;
    t.delayFeedback = s.delayFeedback * std::sqrt (d); // the repeats stretch out first
    t.width = s.width * smoothstep (s.widthStart, 1.0f, a);
    return t;
}

void BuildModules::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate;
    nch = juce::jlimit (1, maxChannels, numChannels);
    for (auto* s : { &riseMix, &gateDepth, &noiseLevel, &delaySend, &delayFeedback, &widthAmount })
        s->prepare (sr, 0.030);
    for (auto& v : voices)
    {
        v.logHz.prepare (sr / controlInterval, 0.004);
        v.weight.prepare (sr / controlInterval, 0.004);
    }
    gateCoeff = (float) (1.0 - std::exp (-1.0 / (0.004 * sr)));
    inputEnv.prepare (sr, 0.005, 0.2);
    noiseScale = (float) std::sqrt (sr / 48000.0); // the same level per Hz at any rate
    const int len = (int) std::ceil (maxDelaySeconds * sr) + 8;
    for (auto& l : line)
        l.assign ((size_t) len, 0.0f);
    delayGlide = 1.0 - std::exp (-1.0 / (0.05 * sr));
    haasDelay = juce::jmax (1, (int) std::round (0.012 * sr));
    haas.assign ((size_t) haasDelay + 1, 0.0f);
    reset();
}

void BuildModules::reset() noexcept
{
    for (auto* s : { &riseMix, &gateDepth, &noiseLevel, &delaySend, &delayFeedback, &widthAmount })
        s->invalidate();
    for (auto& v : voices)
    {
        for (auto& ap : v.ap)
            ap.reset();
        v.logHz.invalidate();
        v.weight.invalidate();
        for (auto& g : v.g)
            g.invalidate();
        v.w.invalidate();
    }
    riseRunning = delayRunning = widthRunning = active = false;
    gateGain = { 1.0f, 1.0f };
    rng = gk::testsignals::Rng (0x2545f491u);
    for (auto& f : noiseHpF)
        f.reset();
    for (auto& f : noiseLpF)
        f.reset();
    inputEnv.reset();
    for (auto& l : line)
        std::fill (l.begin(), l.end(), 0.0f);
    writePos = 0;
    delaySamples = -1.0;
    fbLp = {};
    fbHp = {};
    std::fill (haas.begin(), haas.end(), 0.0f);
    haasPos = 0;
    sideLp = midLp = 0.0f;
    counter = 0;
}

void BuildModules::processMain (juce::AudioBuffer<float>& buffer, int numSamples, const BuildSettings& s, const float* amount,
                                const gk::BlockTiming& timing, const float* const* input, bool lowSide) noexcept
{
    const int channels = juce::jmin (nch, buffer.getNumChannels());
    widthLowCut = s.widthLowCutHz;
    // nothing in this side and nothing still sounding: the buffer is not touched
    const bool gateIdle = isOff (gateDepth) && juce::exactlyEqual (gateGain[0], 1.0f);
    if (! s.any() && isOff (riseMix) && gateIdle && isOff (noiseLevel) && ! delayRunning && isOff (widthAmount))
    {
        active = widthRunning;
        return;
    }
    active = true;

    const bool riseOn = s.hasRise() || ! isOff (riseMix);
    const bool gateOn = s.hasGate() || ! gateIdle;
    const bool noiseOn = s.hasNoise() || ! isOff (noiseLevel);
    const bool delayOn = s.hasDelay() || delayRunning || ! isOff (delaySend);
    if (riseOn && ! riseRunning)
    {
        for (auto& v : voices)
            for (auto& ap : v.ap)
                ap.reset();
        riseRunning = true;
    }
    if (delayOn && ! delayRunning)
        delayRunning = true;

    const double logMin = std::log ((double) s.riseMinHz), logMax = std::log ((double) s.riseMaxHz);
    const double bpm = juce::jmax (20.0, timing.bpm);
    const double delayTarget = juce::jlimit (1.0, (double) line[0].size() - 4.0, s.delayBeats * 60.0 / bpm * sr);
    if (delaySamples < 0.0)
        delaySamples = delayTarget;
    const float aLp = onePole (s.delayHighCutHz, sr), aHp = onePole (s.delayLowCutHz, sr);
    const int len = (int) line[0].size();
    // the noise band (from the side's sweep): every block is enough under noise
    noiseHpC = gk::TptSvf::Coeffs::make (juce::jlimit (20.0, 0.45 * sr, noiseHp), sr, 0.7071);
    noiseLpC = gk::TptSvf::Coeffs::make (juce::jlimit (40.0, 0.45 * sr, noiseLp), sr, 0.7071);
    const float levels = (float) std::round (std::log2 ((double) s.gateToSteps / s.gateFromSteps)) + 1.0f;
    float gateProgress = 0.0f, peak = 0.0f;
    juce::ignoreUnused (lowSide);

    for (int i = 0; i < numSamples; ++i)
    {
        if ((counter++ % (std::uint32_t) controlInterval) == 0)
        {
            const auto t = BuildTargets::compute (s, amount[i]);
            riseMix.setTarget (t.rise);
            gateDepth.setTarget (t.gate);
            noiseLevel.setTarget (t.noise * noiseScale);
            delaySend.setTarget (t.delaySend);
            delayFeedback.setTarget (t.delayFeedback);
            widthAmount.setTarget (t.width);
            gateProgress = t.gateProgress;
            if (riseOn)
            {
                // three voices a third of a cycle apart, each rising (or falling)
                // across the range and fading in / out at its ends
                double p = barsPhase (timing.beatsAt (i), s.riseBars, timing.beatsPerBar);
                if (s.riseDirection < 0.0f)
                    p = 1.0 - p;
                for (int k = 0; k < riseVoices; ++k)
                {
                    auto& v = voices[(size_t) k];
                    const double q = frac (p + (double) k / riseVoices);
                    const double sn = std::sin (pi * q);
                    v.logHz.setTarget ((float) (logMin + q * (logMax - logMin)));
                    v.weight.setTarget ((float) (sn * sn * 2.0 / riseVoices));
                    const double gain = gk::AllpassPhaser<4>::gainForFrequency (std::exp ((double) v.logHz.next()), sr);
                    for (auto& g : v.g)
                        g.retarget (gain, controlInterval);
                    v.w.retarget (v.weight.next(), controlInterval);
                }
            }
        }

        // RISE: x + mix · (weighted allpass voices − x)
        if (riseOn)
        {
            const float mix = riseMix.next();
            std::array<double, riseVoices> w {};
            for (int k = 0; k < riseVoices; ++k)
                w[(size_t) k] = voices[(size_t) k].w.next();
            for (int c = 0; c < channels; ++c)
            {
                float* d = buffer.getWritePointer (c);
                const float x = d[i];
                double sum = 0.0;
                for (int k = 0; k < riseVoices; ++k)
                {
                    auto& v = voices[(size_t) k];
                    auto& ap = v.ap[(size_t) c];
                    ap.setGain (v.g[(size_t) c].next());
                    ap.setFeedback (s.riseFeedback);
                    sum += w[(size_t) k] * ap.process (x, 1.0f);
                }
                d[i] = x + mix * ((float) sum - x);
            }
        }

        // GATE: steps per beat doubling along the knob, soft edges, smoothed
        if (gateOn)
        {
            const float depth = gateDepth.next();
            const float level = juce::jmin (levels - 1.0f, std::floor (gateProgress * levels));
            const double steps = s.gateFromSteps * std::exp2 ((double) level);
            const float ph = (float) frac (timing.beatsAt (i) * steps);
            const float edge = 0.08f;
            const float open = smoothstep (0.0f, edge, ph) * (1.0f - smoothstep (s.gateDuty, s.gateDuty + edge, ph));
            const float target = 1.0f - depth * (1.0f - open);
            for (int c = 0; c < channels; ++c)
            {
                auto& g = gateGain[(size_t) c];
                g += gateCoeff * (target - g);
                if (std::abs (g - 1.0f) < 1.0e-7f && juce::exactlyEqual (target, 1.0f))
                    g = 1.0f;
                buffer.getWritePointer (c)[i] *= g;
            }
        }

        // NOISE: the side's band, where the music is (or everywhere)
        if (noiseOn)
        {
            const float level = noiseLevel.next();
            float follow = 1.0f;
            if (s.noiseFollowsInput && input != nullptr)
            {
                float mono = 0.0f;
                for (int c = 0; c < channels; ++c)
                    mono += input[c][i];
                const float env = inputEnv.process (mono / (float) channels);
                follow = clamp01 ((gainToDb (env) + 60.0f) / 30.0f);
            }
            for (int c = 0; c < channels; ++c)
            {
                const double n = rng.bipolar();
                const double f = noiseLpF[(size_t) c].processLowpass (noiseHpF[(size_t) c].processHighpass (n, noiseHpC), noiseLpC);
                if (noiseEnabled)
                    buffer.getWritePointer (c)[i] += level * follow * (float) f;
            }
        }

        // DELAY: tempo time (gliding on tempo / preset changes), band-limited repeats
        if (delayOn)
        {
            const float send = delaySend.next(), fb = delayFeedback.next();
            delaySamples += (delayTarget - delaySamples) * delayGlide;
            const double readPos = (double) writePos - delaySamples;
            const double rp = readPos < 0.0 ? readPos + len : readPos;
            const int i0 = (int) rp;
            const float frac0 = (float) (rp - i0);
            const int i1 = (i0 + 1) % len;
            std::array<float, maxChannels> rep {};
            for (int c = 0; c < channels; ++c)
            {
                const auto& l = line[(size_t) c];
                const float r = l[(size_t) i0] + frac0 * (l[(size_t) i1] - l[(size_t) i0]);
                fbLp[(size_t) c] += aLp * (r - fbLp[(size_t) c]);
                fbHp[(size_t) c] += aHp * (fbLp[(size_t) c] - fbHp[(size_t) c]);
                rep[(size_t) c] = (float) (fbLp[(size_t) c] - fbHp[(size_t) c]);
                peak = juce::jmax (peak, std::abs (rep[(size_t) c]));
            }
            float* d0 = buffer.getWritePointer (0);
            if (channels == 2 && s.delayPingPong)
            {
                float* d1 = buffer.getWritePointer (1);
                line[0][(size_t) writePos] = send * 0.5f * (d0[i] + d1[i]) + fb * rep[1];
                line[1][(size_t) writePos] = fb * rep[0];
                d0[i] += rep[0];
                d1[i] += rep[1];
            }
            else
                for (int c = 0; c < channels; ++c)
                {
                    float* d = buffer.getWritePointer (c);
                    line[(size_t) c][(size_t) writePos] = send * d[i] + fb * rep[(size_t) c];
                    d[i] += rep[(size_t) c];
                }
            writePos = (writePos + 1) % len;
        }
    }

    if (riseOn && ! s.hasRise() && isOff (riseMix))
        riseRunning = false;
    if (delayOn && ! s.hasDelay() && isOff (delaySend) && peak < 1.0e-6f)
    {
        // rung out: empty line, the next start is clean
        for (auto& l : line)
            std::fill (l.begin(), l.end(), 0.0f);
        fbLp = {};
        fbHp = {};
        delaySamples = -1.0;
        delayRunning = false;
    }
}

void BuildModules::processWidth (juce::AudioBuffer<float>& buffer, int numSamples) noexcept
{
    if (nch < 2 || buffer.getNumChannels() < 2)
        return;
    if (isOff (widthAmount))
    {
        widthRunning = false;
        return;
    }
    if (! widthRunning)
    {
        std::fill (haas.begin(), haas.end(), 0.0f);
        sideLp = midLp = 0.0f;
        widthRunning = true;
    }
    const float a = onePole (widthLowCut, sr);
    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    const int len = (int) haas.size();
    for (int i = 0; i < numSamples; ++i)
    {
        const float w = widthAmount.next();
        const float m = 0.5f * (l[i] + r[i]), sd = 0.5f * (l[i] - r[i]);
        // the side above the low cut, louder; plus the mid ~12 ms later
        // (decorrelated: a mono source widens too) — both in the side only
        sideLp += a * (sd - sideLp);
        const float delayed = haas[(size_t) ((haasPos + 1) % len)];
        haas[(size_t) haasPos] = m;
        haasPos = (haasPos + 1) % len;
        midLp += a * (delayed - midLp);
        const float s2 = sd + w * (0.8f * (sd - sideLp) + 0.5f * (delayed - midLp));
        l[i] = m + s2;
        r[i] = m - s2;
    }
}
} // namespace ff
