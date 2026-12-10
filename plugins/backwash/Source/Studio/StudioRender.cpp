#include "StudioRender.h"

JUCE_BEGIN_IGNORE_WARNINGS_GCC_LIKE ("-Wshadow", "-Wshadow-field", "-Wconversion", "-Wsign-conversion", "-Wfloat-equal", "-Wimplicit-float-conversion",
                                     "-Wfloat-conversion", "-Wshorten-64-to-32", "-Wunused-parameter", "-Wextra-semi", "-Wzero-as-null-pointer-constant",
                                     "-Wcast-align", "-Wdeprecated", "-Wunused-variable", "-Wsign-compare", "-Wimplicit-int-conversion")
JUCE_BEGIN_IGNORE_WARNINGS_MSVC (4244 4267 4305 4100 4456 4457 4458 4459 4127 4389 4018)
#include <signalsmith-stretch/signalsmith-stretch.h>
JUCE_END_IGNORE_WARNINGS_MSVC
JUCE_END_IGNORE_WARNINGS_GCC_LIKE

namespace bw::studio
{
namespace
{
    constexpr double pi = 3.14159265358979323846;

    std::vector<float> channelOf (const Take& take, Span s, int ch)
    {
        std::vector<float> v ((size_t) juce::jmax (0, s.length()));
        const float* x = take.audio.getReadPointer (juce::jmin (ch, take.audio.getNumChannels() - 1));
        std::copy (x + s.start, x + s.end, v.begin());
        return v;
    }

    Span clampSpan (const Take& take, Span s)
    {
        s.start = juce::jlimit (0, take.audio.getNumSamples(), s.start);
        s.end = juce::jlimit (s.start, take.audio.getNumSamples(), s.end);
        if (s.isEmpty())
            s = { 0, take.audio.getNumSamples() };
        return s;
    }

    float peakOf (const juce::AudioBuffer<float>& b, int start, int num)
    {
        float p = 0.0f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            p = juce::jmax (p, b.findMinMax (ch, start, num).getEnd(), -b.findMinMax (ch, start, num).getStart());
        return p;
    }

    /** Places the selection on the downbeat (LAND), with 2 ms fades. */
    void land (juce::AudioBuffer<float>& out, int at, const Take& take, Span sel)
    {
        const int n = juce::jmin (sel.length(), out.getNumSamples() - at);
        const int fade = juce::jmax (1, juce::jmin (n / 4, (int) (0.002 * take.sampleRate)));
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* x = take.audio.getReadPointer (juce::jmin (ch, take.audio.getNumChannels() - 1)) + sel.start;
            float* y = out.getWritePointer (ch) + at;
            for (int i = 0; i < n; ++i)
            {
                const float g = i < fade ? (float) i / (float) fade : (i >= n - fade ? (float) (n - 1 - i) / (float) fade : 1.0f);
                y[i] += x[i] * g;
            }
        }
    }

    /** Output length: the lead-in (whole bars) + the landed selection (whole bars). */
    Render frame (const Take& take, int leadSamples, int landSamples, const juce::String& mode)
    {
        Render r;
        r.sampleRate = take.sampleRate;
        r.bpm = take.bpm;
        r.mode = mode;
        const double bar = take.samplesPerBar();
        // (a few samples over a bar line are rounding, not another bar)
        const int leadBars = juce::jmax (1, (int) std::ceil (((double) leadSamples - 4.0) / bar));
        const int landBars = landSamples > 0 ? juce::jmax (1, (int) std::ceil (((double) landSamples - 4.0) / bar)) : 0;
        r.bars = leadBars + landBars;
        r.downbeat = (int) std::llround (leadBars * bar);
        r.audio.setSize (2, (int) std::llround (r.bars * bar));
        r.audio.clear();
        return r;
    }

    /** The whole render under 0 dBFS (-0.3 dB), nothing else changed. */
    void safety (Render& r)
    {
        const float p = peakOf (r.audio, 0, r.audio.getNumSamples());
        if (p > 0.966f)
            r.audio.applyGain (0.966f / p);
    }

    float readLinear (const std::vector<float>& v, double pos) noexcept
    {
        if (pos < 0.0)
            return 0.0f;
        const auto i = (size_t) pos;
        if (i + 1 >= v.size())
            return i < v.size() ? v[i] : 0.0f;
        const float f = (float) (pos - (double) i);
        return v[i] + f * (v[i + 1] - v[i]);
    }
} // namespace

//==============================================================================
std::vector<float> convolve (const std::vector<float>& x, const std::vector<float>& h)
{
    if (x.empty() || h.empty())
        return {};
    const size_t outLen = x.size() + h.size() - 1;
    int order = 1;
    while (((size_t) 1 << order) < outLen)
        ++order;
    const size_t n = (size_t) 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<float> a (2 * n, 0.0f), b (2 * n, 0.0f);
    std::copy (x.begin(), x.end(), a.begin());
    std::copy (h.begin(), h.end(), b.begin());
    fft.performRealOnlyForwardTransform (a.data(), true);
    fft.performRealOnlyForwardTransform (b.data(), true);
    for (size_t k = 0; k <= n / 2; ++k)
    {
        const float ar = a[2 * k], ai = a[2 * k + 1], br = b[2 * k], bi = b[2 * k + 1];
        a[2 * k] = ar * br - ai * bi;
        a[2 * k + 1] = ar * bi + ai * br;
    }
    // (the inverse wants the whole spectrum: mirror the conjugate half)
    for (size_t k = n / 2 + 1; k < n; ++k)
    {
        a[2 * k] = a[2 * (n - k)];
        a[2 * k + 1] = -a[2 * (n - k) + 1];
    }
    fft.performRealOnlyInverseTransform (a.data());
    a.resize (outLen);
    return a;
}

//==============================================================================
double RiserSettings::beatsFor (int index, double bpb) noexcept
{
    const double b[] = { 1.0, 2.0, bpb, 2.0 * bpb, 4.0 * bpb, 8.0 * bpb };
    return b[juce::jlimit (0, 5, index)];
}

namespace
{
    int riserLength (const Take& take, const RiserSettings& s)
    {
        return juce::jmax (64, (int) std::llround (RiserSettings::beatsFor (s.lengthIndex, take.beatsPerBar) * take.samplesPerBeat()));
    }

    /** The riser, ending at `D` (its last sample at D - 1). */
    void riserInto (Render& r, int D, const Take& take, Span sel, const RiserSettings& s)
    {
    const double spb = take.samplesPerBeat();
    const int m = riserLength (take, s);
    const double sr = take.sampleRate;

    // the impulse response: decaying noise, its decay sharper with CURVE (reversed: the rise)
    const double k = 2.0 + 10.0 * juce::jlimit (0.0f, 1.0f, s.curve);
    std::array<std::vector<float>, 2> ir;
    juce::Random rng (0x42574153);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& h = ir[(size_t) ch];
        h.resize ((size_t) m);
        float lp = 0.0f;
        const float a = (float) (1.0 - std::exp (-2.0 * pi * 9000.0 / sr));
        for (int i = 0; i < m; ++i)
        {
            const double t = (double) i / m;
            lp += a * ((rng.nextFloat() * 2.0f - 1.0f) - lp);
            h[(size_t) i] = lp * (float) (std::exp (-k * t) * (1.0 - t));
        }
    }

    // reverse the selection, convolve, reverse again: the swell ends where the selection starts
    std::array<std::vector<float>, 2> swell;
    for (int ch = 0; ch < 2; ++ch)
    {
        auto x = channelOf (take, sel, ch);
        std::reverse (x.begin(), x.end());
        auto wet = convolve (x, ir[(size_t) ch]);
        std::reverse (wet.begin(), wet.end());
        wet.resize ((size_t) m); // up to the downbeat
        swell[(size_t) ch] = std::move (wet);
    }

    // REWIND: read with a rate rising to 1 at the downbeat (lower pitch before)
    if (s.rewind > 0.001f)
    {
        const double semis = 12.0 * juce::jlimit (0.0f, 1.0f, s.rewind);
        for (auto& v : swell)
        {
            std::vector<float> outv ((size_t) m, 0.0f);
            double pos = (double) (m - 1);
            for (int u = m - 1; u >= 0; --u)
            {
                outv[(size_t) u] = readLinear (v, pos);
                const double p = (double) u / m;
                pos -= std::exp2 (-semis * (1.0 - p) * (1.0 - p) / 12.0);
            }
            v = std::move (outv);
        }
    }

    // the level: the swell's peak = the selection's peak
    float selPeak = 0.0f, swellPeak = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* x = take.audio.getReadPointer (juce::jmin (ch, take.audio.getNumChannels() - 1));
        for (int i = sel.start; i < sel.end; ++i)
            selPeak = juce::jmax (selPeak, std::abs (x[i]));
        for (float v : swell[(size_t) ch])
            swellPeak = juce::jmax (swellPeak, std::abs (v));
    }
    const float gain = swellPeak > 1.0e-9f ? juce::jmax (selPeak, 0.05f) / swellPeak : 0.0f;

    // TONE (a low-pass opening), CHOP (the grid, faster towards the downbeat), WIDTH, 3 ms out
    const float tone = juce::jlimit (0.0f, 1.0f, s.tone), chop = juce::jlimit (0.0f, 1.0f, s.chop);
    std::array<gk::TptSvf, 2> lp;
    gk::TptSvf::Coeffs c = gk::TptSvf::Coeffs::make (18000.0, sr, 0.707);
    const int fadeOut = (int) (0.003 * sr);
    float chopGate = 1.0f;
    const float chopSmooth = (float) (1.0 - std::exp (-1.0 / (0.002 * sr)));
    float* L = r.audio.getWritePointer (0);
    float* R = r.audio.getWritePointer (1);
    const int start = D - m;
    for (int u = 0; u < m; ++u)
    {
        const double p = (double) u / m;
        if (tone > 0.0f && (u & 31) == 0)
            c = gk::TptSvf::Coeffs::make (juce::jmin (0.45 * sr, 18000.0 * std::pow (250.0 / 18000.0, std::pow (1.0 - p, 1.5) * tone)), sr, 0.707);
        float l = swell[0][(size_t) u] * gain, rr = swell[1][(size_t) u] * gain;
        if (tone > 0.0f)
        {
            l = (float) lp[0].processLowpass (l, c);
            rr = (float) lp[1].processLowpass (rr, c);
        }
        if (chop > 0.0f)
        {
            // the step halves as the downbeat nears: 1/4 beat, then 1/8 (last beat), 1/16, 1/32;
            // each step sounds in its first half (counted from a grid line), 2 ms edges
            const double toDown = (double) (m - u) / spb;
            const double period = toDown < 0.25 ? 0.03125 : (toDown < 0.5 ? 0.0625 : (toDown < 1.0 ? 0.125 : 0.25));
            const double ph = std::fmod (toDown, period) / period; // just under 1 right after a grid line
            const float target = ph >= 0.5 || ph < 1.0e-9 ? 1.0f : 0.0f;
            chopGate += (target - chopGate) * chopSmooth;
            const float g = 1.0f - chop * (1.0f - chopGate);
            l *= g;
            rr *= g;
        }
        const float mid = 0.5f * (l + rr), side = 0.5f * (l - rr) * juce::jlimit (0.0f, 1.5f, s.width);
        float g = 1.0f;
        if (u >= m - fadeOut)
            g = (float) (m - u) / (float) fadeOut;
        if (start + u >= 0)
        {
            L[start + u] += (mid + side) * g;
            R[start + u] += (mid - side) * g;
        }
    }
    }
} // namespace

Render renderRiser (const Take& take, Span selection, const RiserSettings& s)
{
    if (take.isEmpty())
        return {};
    const Span sel = clampSpan (take, selection);
    auto r = frame (take, riserLength (take, s), s.land ? sel.length() + (int) (0.25 * take.samplesPerBeat()) : 0, "Riser");
    riserInto (r, r.downbeat, take, sel, s);
    if (s.land)
        land (r.audio, r.downbeat, take, sel);
    safety (r);
    return r;
}

//==============================================================================
int StutterSettings::repeatsFor (int index) noexcept { return 1 << juce::jlimit (0, 4, index); }

double StutterSettings::divisionBeats (int index) noexcept
{
    const double d[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
    return d[juce::jlimit (0, 5, index)];
}

namespace
{
    double stutterSpan (const Take& take, const StutterSettings& s)
    {
        return StutterSettings::repeatsFor (s.repeatsIndex) * StutterSettings::divisionBeats (s.divisionIndex) * take.samplesPerBeat();
    }

    /** The repeats, the last one ending at `D`. */
    void stutterInto (Render& r, int D, const Take& take, Span sel, const StutterSettings& s)
    {
    const double sr = take.sampleRate;
    const int reps = StutterSettings::repeatsFor (s.repeatsIndex);
    const double step = StutterSettings::divisionBeats (s.divisionIndex) * take.samplesPerBeat();
    const double span = reps * step;

    // the steps: equal, or shrinking (ACCEL: the last one 1 / (1 + 3 accel) of the first), always filling the span
    std::vector<double> widths ((size_t) reps, step);
    if (reps > 1 && s.accel > 0.001f)
    {
        const double q = std::pow (1.0 / (1.0 + 3.0 * juce::jlimit (0.0f, 1.0f, s.accel)), 1.0 / (reps - 1));
        double sum = 0.0;
        for (int i = 0; i < reps; ++i)
            sum += std::pow (q, i);
        for (int i = 0; i < reps; ++i)
            widths[(size_t) i] = span * std::pow (q, i) / sum;
    }

    std::array<std::vector<float>, 2> word { channelOf (take, sel, 0), channelOf (take, sel, 1) };
    const int fadeIn = juce::jmax (1, (int) (0.001 * sr));
    double t = (double) D - span;
    std::array<gk::TptSvf, 2> hp;
    for (int k = 0; k < reps; ++k)
    {
        const double w = widths[(size_t) k];
        const double rate = std::exp2 (juce::jlimit (-24.0, 24.0, (double) juce::jlimit (-12.0f, 12.0f, s.pitch) * k) / 12.0); // (2 octaves at most)
        const int len = juce::jmax (8, (int) juce::jmin (w * juce::jlimit (0.1f, 1.0f, s.gate), (double) sel.length() / rate));
        const int fadeOut = juce::jmax (1, juce::jmin (len / 4, (int) (0.005 * sr)));
        const float gain = reps > 1 ? 1.0f - juce::jlimit (0.0f, 1.0f, s.fadeIn) * (1.0f - (float) k / (float) (reps - 1)) : 1.0f;
        const double cut = reps > 1 ? 20.0 * std::pow (100.0, juce::jlimit (0.0f, 1.0f, s.filter) * (double) k / (reps - 1)) : 20.0;
        const auto c = gk::TptSvf::Coeffs::make (juce::jmin (cut, 0.45 * sr), sr, 0.707);
        const bool backwards = s.reverse && (k & 1) == 1;
        const int at = (int) std::llround (t);
        for (int ch = 0; ch < 2; ++ch)
        {
            float* y = r.audio.getWritePointer (ch);
            hp[(size_t) ch].reset();
            for (int i = 0; i < len && at + i < r.audio.getNumSamples(); ++i)
            {
                if (at + i < 0)
                    continue;
                const double pos = (backwards ? (len - 1 - i) : i) * rate;
                float v = readLinear (word[(size_t) ch], pos);
                if (s.filter > 0.001f)
                    v = (float) hp[(size_t) ch].processHighpass (v, c);
                const float env = juce::jmin (1.0f, (float) i / (float) fadeIn, (float) (len - 1 - i) / (float) fadeOut);
                y[at + i] += v * env * gain;
            }
        }
        t += w;
    }
    }
} // namespace

Render renderStutter (const Take& take, Span selection, const StutterSettings& s)
{
    if (take.isEmpty())
        return {};
    const Span sel = clampSpan (take, selection);
    auto r = frame (take, (int) std::ceil (stutterSpan (take, s)), s.land ? sel.length() + (int) (0.25 * take.samplesPerBeat()) : 0, "Stutter");
    stutterInto (r, r.downbeat, take, sel, s);
    if (s.land)
        land (r.audio, r.downbeat, take, sel);
    safety (r);
    return r;
}

//==============================================================================
Render renderChain (const Take& take, Span selection, const RiserSettings& riser, const StutterSettings& stutter)
{
    if (take.isEmpty())
        return {};
    const Span sel = clampSpan (take, selection);
    const int S = (int) std::llround (stutterSpan (take, stutter)), m = riserLength (take, riser);
    auto r = frame (take, m + S, stutter.land ? sel.length() + (int) (0.25 * take.samplesPerBeat()) : 0, "Chain");
    // the riser rises into the first repeat (no word of its own there)
    riserInto (r, r.downbeat - S, take, sel, riser);
    stutterInto (r, r.downbeat, take, sel, stutter);
    if (stutter.land)
        land (r.audio, r.downbeat, take, sel);
    safety (r);
    return r;
}

//==============================================================================
int ThrowSettings::barsFor (int index) noexcept { return 1 << juce::jlimit (0, 3, index); }

double ThrowSettings::gridBeats (int index) noexcept
{
    const double b[] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 1.0 / 3.0 };
    return b[juce::jlimit (0, 6, index)];
}

Render renderThrow (const Take& take, Span selection, const ThrowSettings& s)
{
    if (take.isEmpty())
        return {};
    const Span sel = clampSpan (take, selection);
    const double sr = take.sampleRate, spb = take.samplesPerBeat(), bar = take.samplesPerBar();
    // the file starts on the bar line before the selection: drop it on that bar, the word is where it was
    const int base = (int) std::llround (std::floor ((sel.start + 1.0) / bar) * bar);
    const int o = juce::jmax (0, sel.start - base), len = sel.length();
    Render r;
    r.sampleRate = sr;
    r.bpm = take.bpm;
    r.mode = "Throw";
    r.downbeat = 0; // (no drop: the throw follows the word)
    r.bars = juce::jmax (1, (int) std::ceil (((double) (o + len) - 4.0) / bar)) + ThrowSettings::barsFor (s.lengthIndex);
    const int n = (int) std::llround (r.bars * bar);
    r.audio.setSize (2, n);
    r.audio.clear();
    if (s.dry)
        land (r.audio, o, take, sel);

    std::array<std::vector<float>, 2> word { channelOf (take, sel, 0), channelOf (take, sel, 1) };
    float wordPeak = 1.0e-6f;
    for (auto& v : word)
        for (float x : v)
            wordPeak = juce::jmax (wordPeak, std::abs (x));
    const float fb = juce::jlimit (0.0f, 0.97f, s.feedback), tone = juce::jlimit (0.0f, 1.0f, s.tone);
    const float drift = juce::jlimit (0.0f, 1.0f, s.drift), width = juce::jlimit (0.0f, 1.0f, s.width), mix = juce::jlimit (0.0f, 1.0f, s.mix);

    if (s.type == ThrowSettings::echo)
    {
        // discrete repeats on the grid: each one darker (TONE), lower (DRIFT), quieter (FEEDBACK), left / right (WIDTH)
        const double d = ThrowSettings::gridBeats (s.gridIndex) * spb;
        const auto c = gk::TptSvf::Coeffs::make (juce::jmin (0.45 * sr, 16000.0 * std::pow (700.0 / 16000.0, (double) tone)), sr, 0.6);
        auto cur = word;
        float g = mix * (0.55f + 0.45f * fb);
        for (int k = 1; k < 256 && g > 0.001f; ++k)
        {
            const int at = o + (int) std::llround (k * d);
            if (at >= n)
                break;
            for (auto& v : cur)
            {
                if (tone > 0.001f)
                {
                    gk::TptSvf f;
                    for (auto& x : v)
                        x = (float) f.processLowpass (x, c);
                }
                if (drift > 0.001f)
                {
                    const double rate = std::exp2 (-0.6 * drift / 12.0); // up to -0.6 semitone a repeat
                    std::vector<float> w ((size_t) ((double) v.size() / rate));
                    for (size_t i = 0; i < w.size(); ++i)
                        w[i] = readLinear (v, (double) i * rate);
                    v = std::move (w);
                }
                // (only what fits in the file: DRIFT lengthens every repeat)
                if ((int) v.size() > n - at)
                    v.resize ((size_t) (n - at));
            }
            const float side = (k & 1) == 1 ? 1.0f : -1.0f; // first repeat left
            const float gl = g * (1.0f + side * width) * 0.5f * 1.4142f, gr = g * (1.0f - side * width) * 0.5f * 1.4142f;
            for (int ch = 0; ch < 2; ++ch)
            {
                float* y = r.audio.getWritePointer (ch);
                const auto& v = cur[(size_t) ch];
                const float gg = ch == 0 ? gl : gr;
                for (int i = 0; i < (int) v.size() && at + i < n; ++i)
                    y[at + i] += v[(size_t) i] * gg;
            }
            g *= fb;
        }
    }
    else
    {
        // FREEZE: the word in a long reverb that holds (FEEDBACK) and darkens (TONE), sliding down (DRIFT)
        const int T = juce::jmax (64, n - o);
        const double k = 0.3 + 9.0 * (1.0 - fb);
        juce::Random rng (0x46524545);
        const float a = (float) (1.0 - std::exp (-2.0 * pi * (9000.0 * std::pow (500.0 / 9000.0, (double) tone)) / sr));
        std::array<std::vector<float>, 2> tail;
        for (int ch = 0; ch < 2; ++ch)
        {
            std::vector<float> h ((size_t) T);
            float lp = 0.0f;
            const int attack = (int) (0.03 * sr);
            for (int i = 0; i < T; ++i)
            {
                lp += a * ((rng.nextFloat() * 2.0f - 1.0f) - lp);
                const double t = (double) i / T;
                h[(size_t) i] = lp * (float) (std::exp (-k * t) * juce::jmin (1.0, (double) i / attack));
            }
            auto wet = convolve (word[(size_t) ch], h);
            wet.resize ((size_t) T);
            if (drift > 0.001f) // slows down: up to an octave lower at the end
            {
                std::vector<float> w ((size_t) T);
                double pos = 0.0;
                for (int i = 0; i < T; ++i)
                {
                    w[(size_t) i] = readLinear (wet, pos);
                    pos += std::exp2 (-drift * (double) i / T);
                }
                wet = std::move (w);
            }
            tail[(size_t) ch] = std::move (wet);
        }
        float peak = 1.0e-9f;
        for (auto& v : tail)
            for (float x : v)
                peak = juce::jmax (peak, std::abs (x));
        const float g = mix * wordPeak / peak;
        for (int i = 0; i < T && o + i < n; ++i)
        {
            const float l = tail[0][(size_t) i] * g, rr = tail[1][(size_t) i] * g;
            const float mid = 0.5f * (l + rr), side = 0.5f * (l - rr) * (0.3f + 1.2f * width);
            r.audio.getWritePointer (0)[o + i] += mid + side;
            r.audio.getWritePointer (1)[o + i] += mid - side;
        }
    }
    // the end: faded over the last quarter of the tail (nothing cut)
    {
        const int fadeStart = o + len + (int) (0.75 * (n - o - len));
        for (int ch = 0; ch < 2; ++ch)
        {
            float* y = r.audio.getWritePointer (ch);
            for (int i = juce::jmax (0, fadeStart); i < n; ++i)
            {
                const float t = (float) (n - i) / (float) juce::jmax (1, n - fadeStart);
                y[i] *= t * t;
            }
        }
    }
    safety (r);
    return r;
}

//==============================================================================
double FxSettings::echoBeats (int index) noexcept
{
    const double b[] = { 0.25, 0.5, 0.75, 1.0, 1.5, 2.0 };
    return b[juce::jlimit (0, 5, index)];
}

bool FxSettings::isNeutral() const noexcept
{
    return std::abs (pitch) < 0.01f && std::abs (filter) < 0.001f && phone < 0.001f && drive < 0.001f && lofi < 0.001f && echo < 0.001f && reverb < 0.001f
           && ramp < 0.001f;
}

namespace
{
    /** In place, the length kept (false: too short, left as it is). */
    bool pitchBuffer (juce::AudioBuffer<float>& b, double sampleRate, float semitones)
    {
        const int n = b.getNumSamples();
        if (n < 64)
            return false;
        juce::AudioBuffer<float> out (b.getNumChannels(), n);
        out.clear();
        signalsmith::stretch::SignalsmithStretch<float> st;
        st.presetDefault (b.getNumChannels(), (float) sampleRate);
        st.setTransposeSemitones (semitones);
        if (! st.exact (b.getArrayOfReadPointers(), n, out.getArrayOfWritePointers(), n))
            return false;
        b = std::move (out);
        return true;
    }
} // namespace

void pitchSelection (Take& take, Span sel, float semitones)
{
    sel = clampSpan (take, sel);
    const int n = sel.length();
    if (std::abs (semitones) < 0.01f || n < 64)
        return;
    juce::AudioBuffer<float> in (2, n), out (2, n);
    for (int ch = 0; ch < 2; ++ch)
        in.copyFrom (ch, 0, take.audio, juce::jmin (ch, take.audio.getNumChannels() - 1), sel.start, n);
    out.clear();
    signalsmith::stretch::SignalsmithStretch<float> st;
    st.presetDefault (2, (float) take.sampleRate);
    st.setTransposeSemitones (juce::jlimit (-12.0f, 12.0f, semitones));
    if (! st.exact (in.getArrayOfReadPointers(), n, out.getArrayOfWritePointers(), n))
        return; // too short for its windows: left as it is
    for (int ch = 0; ch < 2; ++ch)
        take.audio.copyFrom (ch, sel.start, out, ch, 0, n);
}

void applyFx (Render& r, const Take& take, const FxSettings& fx)
{
    const int n = r.audio.getNumSamples();
    if (n == 0 || fx.isNeutral())
        return;
    const double sr = r.sampleRate, spb = take.samplesPerBeat();
    const int D = juce::jlimit (0, n, r.downbeat);
    juce::AudioBuffer<float> dry;
    if (! fx.onDrop && D > 0 && D < n) // (no downbeat, as in THROW: everywhere)
        dry.makeCopyOf (r.audio);
    float* L = r.audio.getWritePointer (0);
    float* R = r.audio.getWritePointer (1);

    // FILTER: low-pass under 0, high-pass over
    if (std::abs (fx.filter) > 0.001f)
    {
        const double f = juce::jlimit (-1.0f, 1.0f, fx.filter);
        const double hz = f < 0.0 ? 20000.0 * std::pow (250.0 / 20000.0, -f) : 20.0 * std::pow (4000.0 / 20.0, f);
        const auto c = gk::TptSvf::Coeffs::make (juce::jmin (hz, 0.45 * sr), sr, 0.9);
        std::array<gk::TptSvf, 2> svf;
        for (int i = 0; i < n; ++i)
        {
            L[i] = (float) (f < 0.0 ? svf[0].processLowpass (L[i], c) : svf[0].processHighpass (L[i], c));
            R[i] = (float) (f < 0.0 ? svf[1].processLowpass (R[i], c) : svf[1].processHighpass (R[i], c));
        }
    }
    // PHONE: mono, band-passed twice (400 Hz - 3 kHz), a little grit, mixed in
    if (fx.phone > 0.001f)
    {
        const auto hp = gk::TptSvf::Coeffs::make (400.0, sr, 0.8), lp = gk::TptSvf::Coeffs::make (juce::jmin (3000.0, 0.45 * sr), sr, 0.8);
        std::array<gk::TptSvf, 4> f;
        const float mix = juce::jlimit (0.0f, 1.0f, fx.phone);
        for (int i = 0; i < n; ++i)
        {
            double v = 0.5 * (L[i] + R[i]);
            v = f[0].processHighpass (v, hp);
            v = f[1].processHighpass (v, hp);
            v = f[2].processLowpass (v, lp);
            v = f[3].processLowpass (v, lp);
            const float t = std::tanh (3.0f * (float) v) * 0.6f; // (the band alone sounds quieter: a little up)
            L[i] += mix * (t - L[i]);
            R[i] += mix * (t - R[i]);
        }
    }
    // DRIVE: tanh, its level at full scale kept
    if (fx.drive > 0.001f)
    {
        const float g = 1.0f + 14.0f * fx.drive * fx.drive;
        if (fx.driveType == FxSettings::fuzz)
        {
            // hard clipped, a little lopsided (even harmonics), DC removed after
            const float bias = 0.15f * fx.drive;
            const float norm = 1.0f / juce::jlimit (0.3f, 1.0f, g * 0.6f);
            for (float* x : { L, R })
            {
                float dcIn = 0.0f, dcOut = 0.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float y = juce::jlimit (-0.6f, 0.6f, g * x[i] + bias) * norm;
                    dcOut = y - dcIn + 0.9995f * dcOut; // (DC blocker)
                    dcIn = y;
                    x[i] = dcOut;
                }
            }
        }
        else
        {
            const float norm = 1.0f / std::tanh (g);
            // TAPE: softer curve, then the highs rolled off (12 kHz down to 6 kHz)
            const bool tapeCurve = fx.driveType == FxSettings::tapeDrive;
            const auto lp = gk::TptSvf::Coeffs::make (juce::jmin (0.45 * sr, 12000.0 - 6000.0 * fx.drive), sr, 0.6);
            std::array<gk::TptSvf, 2> f;
            for (int i = 0; i < n; ++i)
            {
                float l = tapeCurve ? std::tanh (0.6f * g * L[i]) / std::tanh (0.6f * g) : std::tanh (g * L[i]) * norm;
                float rr = tapeCurve ? std::tanh (0.6f * g * R[i]) / std::tanh (0.6f * g) : std::tanh (g * R[i]) * norm;
                if (tapeCurve)
                {
                    l = (float) f[0].processLowpass (l, lp);
                    rr = (float) f[1].processLowpass (rr, lp);
                }
                L[i] = l;
                R[i] = rr;
            }
        }
    }
    // LO-FI: sample and hold (down to 1/16 of the rate), fewer bits (down to 4)
    if (fx.lofi > 0.001f)
    {
        const double hold = 1.0 + 15.0 * std::pow ((double) fx.lofi, 1.5);
        const float steps = std::exp2 (15.0f - 11.0f * fx.lofi);
        double phase = hold;
        float hl = 0.0f, hr = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            if ((phase += 1.0) >= hold)
            {
                phase -= hold;
                hl = std::round (L[i] * steps) / steps;
                hr = std::round (R[i] * steps) / steps;
            }
            L[i] = hl;
            R[i] = hr;
        }
    }
    // ECHO: ping-pong on the grid, the feedback with the level
    if (fx.echo > 0.001f)
    {
        const int d = juce::jmax (1, (int) std::llround (FxSettings::echoBeats (fx.echoGridIndex) * spb));
        const float mix = 0.8f * fx.echo, fb = 0.3f + 0.45f * fx.echo;
        std::vector<float> eL ((size_t) n, 0.0f), eR ((size_t) n, 0.0f);
        if (fx.echoType == FxSettings::pingPong)
            for (int i = d; i < n; ++i)
            {
                eL[(size_t) i] = 0.5f * (L[i - d] + R[i - d]) + fb * eR[(size_t) (i - d)];
                eR[(size_t) i] = fb * eL[(size_t) (i - d)];
            }
        else
        {
            // STRAIGHT: each side echoes itself; TAPE: the same, each pass darker and a little saturated
            const bool tapeEcho = fx.echoType == FxSettings::tape;
            const auto c = gk::TptSvf::Coeffs::make (juce::jmin (0.45 * sr, 3500.0), sr, 0.6);
            std::array<gk::TptSvf, 2> f;
            for (int i = d; i < n; ++i)
            {
                float l = L[i - d] + fb * eL[(size_t) (i - d)], rr = R[i - d] + fb * eR[(size_t) (i - d)];
                if (tapeEcho)
                {
                    l = std::tanh ((float) f[0].processLowpass (l, c) * 1.2f) / 1.2f;
                    rr = std::tanh ((float) f[1].processLowpass (rr, c) * 1.2f) / 1.2f;
                }
                eL[(size_t) i] = l;
                eR[(size_t) i] = rr;
            }
        }
        for (int i = 0; i < n; ++i)
        {
            L[i] += mix * eL[(size_t) i];
            R[i] += mix * eR[(size_t) i];
        }
    }
    // REVERB: a big room, mixed in
    if (fx.reverb > 0.001f)
    {
        // the wet signal alone, then mixed in
        auto wetOf = [sr, n] (const juce::AudioBuffer<float>& in, float size, float damping, float width)
        {
            juce::AudioBuffer<float> w;
            w.makeCopyOf (in);
            juce::Reverb rev;
            rev.setSampleRate (sr);
            juce::Reverb::Parameters p;
            p.roomSize = size;
            p.damping = damping;
            p.wetLevel = 1.0f;
            p.dryLevel = 0.0f;
            p.width = width;
            rev.setParameters (p);
            for (int i = 0; i < n; i += 512)
                rev.processStereo (w.getWritePointer (0, i), w.getWritePointer (1, i), juce::jmin (512, n - i));
            return w;
        };
        juce::AudioBuffer<float> wet;
        switch (fx.reverbType)
        {
            case FxSettings::room: wet = wetOf (r.audio, 0.45f, 0.6f, 0.7f); break;
            case FxSettings::plate:
            {
                // bright and dense: no damping, the lows kept out of the tank
                juce::AudioBuffer<float> in;
                in.makeCopyOf (r.audio);
                const auto hp = gk::TptSvf::Coeffs::make (250.0, sr, 0.7);
                for (int ch = 0; ch < 2; ++ch)
                {
                    gk::TptSvf f;
                    float* x = in.getWritePointer (ch);
                    for (int i = 0; i < n; ++i)
                        x[i] = (float) f.processHighpass (x[i], hp);
                }
                wet = wetOf (in, 0.78f, 0.05f, 1.0f);
                break;
            }
            case FxSettings::shimmer:
            {
                // a hall, plus that hall an octave up through the hall again
                wet = wetOf (r.audio, 0.88f, 0.35f, 1.0f);
                juce::AudioBuffer<float> up;
                up.makeCopyOf (wet);
                if (pitchBuffer (up, sr, 12.0f))
                {
                    auto upWet = wetOf (up, 0.9f, 0.3f, 1.0f);
                    for (int ch = 0; ch < 2; ++ch)
                        wet.addFrom (ch, 0, upWet, ch, 0, n, 0.7f);
                }
                break;
            }
            case FxSettings::dark:
            {
                wet = wetOf (r.audio, 0.9f, 0.9f, 1.0f);
                const auto lp = gk::TptSvf::Coeffs::make (juce::jmin (0.45 * sr, 2200.0), sr, 0.6);
                for (int ch = 0; ch < 2; ++ch)
                {
                    gk::TptSvf f;
                    float* x = wet.getWritePointer (ch);
                    for (int i = 0; i < n; ++i)
                        x[i] = (float) f.processLowpass (x[i], lp);
                }
                break;
            }
            default: wet = wetOf (r.audio, 0.88f, 0.4f, 1.0f); break; // hall
        }
        // (the wet at about the dry's level whatever the type)
        float dryPeak = 1.0e-9f, wetPeak = 1.0e-9f;
        for (int ch = 0; ch < 2; ++ch)
        {
            dryPeak = juce::jmax (dryPeak, r.audio.getMagnitude (ch, 0, n));
            wetPeak = juce::jmax (wetPeak, wet.getMagnitude (ch, 0, n));
        }
        const float wetGain = 0.9f * fx.reverb * juce::jmin (4.0f, dryPeak / wetPeak), dryGain = 1.0f - 0.35f * fx.reverb;
        for (int ch = 0; ch < 2; ++ch)
        {
            r.audio.applyGain (ch, 0, n, dryGain);
            r.audio.addFrom (ch, 0, wet, ch, 0, n, wetGain);
        }
    }
    // RAMP: from silence to full level at the downbeat
    if (fx.ramp > 0.001f && D > 0)
    {
        const double curve = 1.0 + 2.0 * fx.ramp;
        for (int i = 0; i < D; ++i)
        {
            const float g = (float) (1.0 - fx.ramp + fx.ramp * std::pow ((double) i / D, curve));
            L[i] *= g;
            R[i] *= g;
        }
    }
    // not on the drop: the FX stop at the downbeat (5 ms), the landing as it was
    if (dry.getNumSamples() > 0)
    {
        const int fade = juce::jmax (1, (int) (0.005 * sr));
        for (int ch = 0; ch < 2; ++ch)
        {
            float* y = r.audio.getWritePointer (ch);
            const float* x = dry.getReadPointer (ch);
            for (int i = D; i < n; ++i)
            {
                const float w = i - D < fade ? (float) (i - D) / (float) fade : 1.0f;
                y[i] = (1.0f - w) * y[i] + w * x[i];
            }
        }
    }
    safety (r);
}

//==============================================================================
bool writeWav (const Render& r, const juce::File& file)
{
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
    if (static_cast<juce::FileOutputStream*> (stream.get())->failedToOpen())
        return false;
    juce::WavAudioFormat wav;
    auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                              .withSampleRate (r.sampleRate)
                                              .withNumChannels (r.audio.getNumChannels())
                                              .withBitsPerSample (24));
    return w != nullptr && w->writeFromAudioSampleBuffer (r.audio, 0, r.audio.getNumSamples());
}

juce::File nextFile (const juce::File& folder, const Render& r)
{
    const bool whole = std::abs (r.bpm - std::round (r.bpm)) < 0.005;
    const auto bpm = whole ? juce::String (juce::roundToInt (r.bpm)) : juce::String (r.bpm, 2).replaceCharacter ('.', '_');
    const auto base = "Backwash_" + r.mode + "_" + bpm + "bpm_" + juce::String (r.bars) + (r.bars > 1 ? "bars" : "bar");
    for (int i = 1; i < 10000; ++i)
    {
        auto f = folder.getChildFile (base + "_" + juce::String (i).paddedLeft ('0', 2) + ".wav");
        if (! f.exists())
            return f;
    }
    return folder.getChildFile (base + ".wav");
}
} // namespace bw::studio
