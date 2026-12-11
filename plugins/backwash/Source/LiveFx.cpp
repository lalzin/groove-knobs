#include "LiveFx.h"

namespace bw
{
namespace
{
    constexpr double pi = 3.14159265358979323846;
    int pow2AtLeast (int n)
    {
        int s = 1;
        while (s < n)
            s <<= 1;
        return s;
    }
} // namespace

//==============================================================================
void LiveFx::Shifter::prepare (double sampleRate, double grainSeconds)
{
    grain = juce::jmax (64.0, grainSeconds * sampleRate);
    const int size = pow2AtLeast ((int) grain * 2 + 8);
    for (auto& b : buf)
        b.assign ((size_t) size, 0.0f);
    mask = size - 1;
    reset();
}

void LiveFx::Shifter::reset() noexcept
{
    for (auto& b : buf)
        std::fill (b.begin(), b.end(), 0.0f);
    write = 0;
    phase = 0.0;
}

void LiveFx::Shifter::process (float& l, float& r, double ratio) noexcept
{
    write = (write + 1) & mask;
    buf[0][(size_t) write] = l;
    buf[1][(size_t) write] = r;
    // the delay shrinks (ratio > 1) or grows by (ratio - 1) per sample: the
    // taps read at `ratio` times the speed; two taps half a grain apart
    phase += (1.0 - ratio) / grain;
    phase -= std::floor (phase);
    auto read = [this] (int ch, double d)
    {
        const double pos = (double) write - 1.0 - d;
        const double fl = std::floor (pos);
        const float t = (float) (pos - fl);
        const int i0 = (int) fl & mask, i1 = (i0 + 1) & mask;
        const auto& b = buf[(size_t) ch];
        return b[(size_t) i0] + t * (b[(size_t) i1] - b[(size_t) i0]);
    };
    const double p2 = phase + 0.5 - std::floor (phase + 0.5);
    const float w1 = (float) std::pow (std::sin (pi * phase), 2.0), w2 = 1.0f - w1;
    l = w1 * read (0, phase * grain) + w2 * read (0, p2 * grain);
    r = w1 * read (1, phase * grain) + w2 * read (1, p2 * grain);
}

//==============================================================================
void LiveFx::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    maxBlock = juce::jmax (1, maxBlockSize);
    for (auto* v : { &echoL, &echoR, &revL, &revR })
        v->assign ((size_t) maxBlock, 0.0f);
    pitchShifter.prepare (sr, 0.050);
    shimmerShifter.prepare (sr, 0.080);
    const int echoSize = pow2AtLeast ((int) (4.2 * sr));
    for (auto& b : echoBuf)
        b.assign ((size_t) echoSize, 0.0f);
    echoMask = echoSize - 1;
    const float c = (float) (1.0 - std::exp (-1.0 / (0.020 * sr)));
    for (auto* s : { &pitchMix, &filterAmt, &phoneAmt, &driveAmt, &lofiAmt, &echoAmt, &reverbAmt, &rampAmt })
        s->coeff = c;
    tailGate.coeff = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));
    phoneHp = gk::TptSvf::Coeffs::make (400.0, sr, 0.8);
    phoneLp = gk::TptSvf::Coeffs::make (juce::jmin (3000.0, 0.45 * sr), sr, 0.8);
    echoLpCoeffs = gk::TptSvf::Coeffs::make (juce::jmin (0.45 * sr, 3500.0), sr, 0.6);
    plateHpCoeffs = gk::TptSvf::Coeffs::make (250.0, sr, 0.7);
    darkLpCoeffs = gk::TptSvf::Coeffs::make (juce::jmin (0.45 * sr, 2200.0), sr, 0.6);
    reverb.setSampleRate (sr);
    reset();
}

void LiveFx::reset()
{
    pitchShifter.reset();
    shimmerShifter.reset();
    for (auto& b : echoBuf)
        std::fill (b.begin(), b.end(), 0.0f);
    echoWrite = 0;
    for (auto* f : { &filterSvf, &tapeLp, &echoLp, &plateHp, &darkLp })
        for (auto& s : *f)
            s.reset();
    for (auto& s : phoneSvf)
        s.reset();
    dcIn = dcOut = {};
    holdL = holdR = 0.0f;
    holdPhase = 0.0;
    reverb.reset();
    for (auto* s : { &pitchMix, &filterAmt, &phoneAmt, &driveAmt, &lofiAmt, &echoAmt, &reverbAmt, &rampAmt, &tailGate })
        s->value = 0.0f;
    lastFilter = 0.0f;
    filterCoeffs = gk::TptSvf::Coeffs::make (1000.0, sr, 0.9);
    idle = true;
    silentSamples = 0;
}

void LiveFx::setSettings (const studio::FxSettings& fx, double samplesPerBeat) noexcept
{
    target = fx;
    spb = juce::jmax (1.0, samplesPerBeat);
    if (! fx.isNeutral())
    {
        idle = false;
        silentSamples = 0;
    }
    if (fx.reverbType != reverbTypeSet)
    {
        reverbTypeSet = fx.reverbType;
        juce::Reverb::Parameters p;
        p.wetLevel = 1.0f;
        p.dryLevel = 0.0f;
        switch (fx.reverbType)
        {
            case studio::FxSettings::room: p.roomSize = 0.45f; p.damping = 0.6f; p.width = 0.7f; break;
            case studio::FxSettings::plate: p.roomSize = 0.78f; p.damping = 0.05f; p.width = 1.0f; break;
            case studio::FxSettings::shimmer: p.roomSize = 0.88f; p.damping = 0.35f; p.width = 1.0f; break;
            case studio::FxSettings::dark: p.roomSize = 0.9f; p.damping = 0.9f; p.width = 1.0f; break;
            default: p.roomSize = 0.88f; p.damping = 0.4f; p.width = 1.0f; break; // hall
        }
        reverb.setParameters (p);
    }
}

void LiveFx::process (float* L, float* R, const float* progress, int numSamples) noexcept
{
    if (idle)
        return;
    for (int start = 0; start < numSamples; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, numSamples - start);
        float* l = L + start;
        float* r = R + start;
        const float* prog = progress + start;
        const auto& fx = target;

        const double ratio = std::exp2 ((double) juce::jlimit (-12.0f, 12.0f, fx.pitch) / 12.0);
        const float driveGain = 1.0f + 14.0f * fx.drive * fx.drive;
        const auto tapeCoeffs = gk::TptSvf::Coeffs::make (juce::jmin (0.45 * sr, 12000.0 - 6000.0 * fx.drive), sr, 0.6);
        const int d = juce::jlimit (1, echoMask - 1, (int) std::llround (studio::FxSettings::echoBeats (fx.echoGridIndex) * spb));
        const bool pitchOn = std::abs (fx.pitch) >= 0.01f;

        for (int i = 0; i < n; ++i)
        {
            float xl = l[i], xr = r[i];

            // PITCH (crossfaded in and out)
            if (const float pm = pitchMix.next (pitchOn ? 1.0f : 0.0f); pm > 0.0005f)
            {
                float pl = xl, pr = xr;
                pitchShifter.process (pl, pr, ratio);
                xl += pm * (pl - xl);
                xr += pm * (pr - xr);
            }
            // FILTER: low-pass under 0, high-pass over
            if (const float f = filterAmt.next (fx.filter); std::abs (f) > 0.001f)
            {
                if (std::abs (f - lastFilter) > 0.002f)
                {
                    lastFilter = f;
                    const double hz = f < 0.0f ? 20000.0 * std::pow (250.0 / 20000.0, (double) -f) : 20.0 * std::pow (4000.0 / 20.0, (double) f);
                    filterCoeffs = gk::TptSvf::Coeffs::make (juce::jmin (hz, 0.45 * sr), sr, 0.9);
                }
                xl = (float) (f < 0.0f ? filterSvf[0].processLowpass (xl, filterCoeffs) : filterSvf[0].processHighpass (xl, filterCoeffs));
                xr = (float) (f < 0.0f ? filterSvf[1].processLowpass (xr, filterCoeffs) : filterSvf[1].processHighpass (xr, filterCoeffs));
            }
            // PHONE: mono, 400 Hz - 3 kHz twice, a little grit, mixed in
            if (const float ph = phoneAmt.next (fx.phone); ph > 0.0005f)
            {
                double v = 0.5 * (xl + xr);
                v = phoneSvf[0].processHighpass (v, phoneHp);
                v = phoneSvf[1].processHighpass (v, phoneHp);
                v = phoneSvf[2].processLowpass (v, phoneLp);
                v = phoneSvf[3].processLowpass (v, phoneLp);
                const float t = std::tanh (3.0f * (float) v) * 0.6f;
                xl += ph * (t - xl);
                xr += ph * (t - xr);
            }
            // DRIVE (its amount crossfaded: the curve is the target's)
            if (const float dr = driveAmt.next (fx.drive); dr > 0.0005f)
            {
                float yl, yr;
                if (fx.driveType == studio::FxSettings::fuzz)
                {
                    const float bias = 0.15f * fx.drive, norm = 1.0f / juce::jlimit (0.3f, 1.0f, driveGain * 0.6f);
                    float y[2] { juce::jlimit (-0.6f, 0.6f, driveGain * xl + bias) * norm, juce::jlimit (-0.6f, 0.6f, driveGain * xr + bias) * norm };
                    for (int c = 0; c < 2; ++c)
                    {
                        dcOut[(size_t) c] = y[c] - dcIn[(size_t) c] + 0.9995f * dcOut[(size_t) c];
                        dcIn[(size_t) c] = y[c];
                        y[c] = dcOut[(size_t) c];
                    }
                    yl = y[0];
                    yr = y[1];
                }
                else if (fx.driveType == studio::FxSettings::tapeDrive)
                {
                    const float k = 0.6f * driveGain, norm = 1.0f / std::tanh (k);
                    yl = (float) tapeLp[0].processLowpass (std::tanh (k * xl) * norm, tapeCoeffs);
                    yr = (float) tapeLp[1].processLowpass (std::tanh (k * xr) * norm, tapeCoeffs);
                }
                else
                {
                    const float norm = 1.0f / std::tanh (driveGain);
                    yl = std::tanh (driveGain * xl) * norm;
                    yr = std::tanh (driveGain * xr) * norm;
                }
                const float m = juce::jmin (1.0f, dr / juce::jmax (0.001f, fx.drive));
                xl += m * (yl - xl);
                xr += m * (yr - xr);
            }
            // LO-FI: sample and hold, fewer bits
            if (const float lf = lofiAmt.next (fx.lofi); lf > 0.0005f)
            {
                const double hold = 1.0 + 15.0 * std::pow ((double) lf, 1.5);
                const float steps = std::exp2 (15.0f - 11.0f * lf);
                if ((holdPhase += 1.0) >= hold)
                {
                    holdPhase -= hold;
                    holdL = std::round (xl * steps) / steps;
                    holdR = std::round (xr * steps) / steps;
                }
                xl = holdL;
                xr = holdR;
            }
            // ECHO: the repeats apart (gated with the tails later)
            {
                const float e = echoAmt.next (fx.echo);
                const float fb = 0.3f + 0.45f * e;
                const int rd = (echoWrite - d) & echoMask;
                float yl = echoBuf[0][(size_t) rd], yr = echoBuf[1][(size_t) rd];
                echoWrite = (echoWrite + 1) & echoMask;
                const float inL = e > 0.0005f ? xl : 0.0f, inR = e > 0.0005f ? xr : 0.0f;
                if (fx.echoType == studio::FxSettings::pingPong)
                {
                    echoBuf[0][(size_t) echoWrite] = 0.5f * (inL + inR) + fb * yr;
                    echoBuf[1][(size_t) echoWrite] = fb * yl;
                }
                else
                {
                    if (fx.echoType == studio::FxSettings::tape)
                    {
                        yl = std::tanh ((float) echoLp[0].processLowpass (yl, echoLpCoeffs) * 1.2f) / 1.2f;
                        yr = std::tanh ((float) echoLp[1].processLowpass (yr, echoLpCoeffs) * 1.2f) / 1.2f;
                    }
                    echoBuf[0][(size_t) echoWrite] = inL + fb * yl;
                    echoBuf[1][(size_t) echoWrite] = inR + fb * yr;
                }
                echoL[(size_t) i] = 0.8f * e * yl;
                echoR[(size_t) i] = 0.8f * e * yr;
            }
            // the reverb's input
            {
                float il = xl, ir = xr;
                if (fx.reverbType == studio::FxSettings::plate)
                {
                    il = (float) plateHp[0].processHighpass (il, plateHpCoeffs);
                    ir = (float) plateHp[1].processHighpass (ir, plateHpCoeffs);
                }
                revL[(size_t) i] = il;
                revR[(size_t) i] = ir;
            }
            l[i] = xl;
            r[i] = xr;
        }

        // REVERB (the block at once)
        const bool reverbOn = fx.reverb > 0.0005f || reverbAmt.value > 0.0005f;
        if (reverbOn)
        {
            reverb.processStereo (revL.data(), revR.data(), n);
            for (int i = 0; i < n; ++i)
            {
                float wl = revL[(size_t) i], wr = revR[(size_t) i];
                if (fx.reverbType == studio::FxSettings::dark)
                {
                    wl = (float) darkLp[0].processLowpass (wl, darkLpCoeffs);
                    wr = (float) darkLp[1].processLowpass (wr, darkLpCoeffs);
                }
                else if (fx.reverbType == studio::FxSettings::shimmer)
                {
                    float ul = wl, ur = wr;
                    shimmerShifter.process (ul, ur, 2.0);
                    wl += 0.7f * ul;
                    wr += 0.7f * ur;
                }
                revL[(size_t) i] = wl;
                revR[(size_t) i] = wr;
            }
        }

        // mix: the swell, the echo, the reverb; RAMP into the hit; the tails
        // stop on the hit unless ON HIT
        float energy = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float p = prog[i];
            const float rv = reverbAmt.next (fx.reverb);
            const float gate = tailGate.next (fx.onDrop || p > 0.0f ? 1.0f : 0.0f);
            float yl = l[i] * (1.0f - 0.35f * rv) + gate * (echoL[(size_t) i] + (reverbOn ? 0.9f * rv * revL[(size_t) i] : 0.0f));
            float yr = r[i] * (1.0f - 0.35f * rv) + gate * (echoR[(size_t) i] + (reverbOn ? 0.9f * rv * revR[(size_t) i] : 0.0f));
            if (const float rp = rampAmt.next (fx.ramp); rp > 0.0005f && p > 0.0f)
            {
                const float g = 1.0f - rp + rp * std::pow (p, 1.0f + 2.0f * rp);
                yl *= g;
                yr *= g;
            }
            l[i] = yl;
            r[i] = yr;
            energy = juce::jmax (energy, std::abs (echoL[(size_t) i]), std::abs (reverbOn ? revL[(size_t) i] : 0.0f));
        }

        // back to idle: every effect off and the tails gone (4 s of silence)
        if (fx.isNeutral())
        {
            silentSamples = energy < 1.0e-5f ? silentSamples + n : 0;
            if (silentSamples > (int) (4.0 * sr) && pitchMix.value < 0.001f && filterAmt.value * filterAmt.value < 1.0e-6f)
                reset();
        }
    }
}
} // namespace bw
