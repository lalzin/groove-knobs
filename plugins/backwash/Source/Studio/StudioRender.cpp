#include "StudioRender.h"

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

Render renderRiser (const Take& take, Span selection, const RiserSettings& s)
{
    if (take.isEmpty())
        return {};
    const Span sel = clampSpan (take, selection);
    const double spb = take.samplesPerBeat();
    const int m = juce::jmax (64, (int) std::llround (RiserSettings::beatsFor (s.lengthIndex, take.beatsPerBar) * spb));
    auto r = frame (take, m, s.land ? sel.length() + (int) (0.25 * spb) : 0, "Riser");
    const int D = r.downbeat;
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
    if (s.land)
        land (r.audio, D, take, sel);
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

Render renderStutter (const Take& take, Span selection, const StutterSettings& s)
{
    if (take.isEmpty())
        return {};
    const Span sel = clampSpan (take, selection);
    const double spb = take.samplesPerBeat(), sr = take.sampleRate;
    const int reps = StutterSettings::repeatsFor (s.repeatsIndex);
    const double step = StutterSettings::divisionBeats (s.divisionIndex) * spb;
    const double span = reps * step;
    auto r = frame (take, (int) std::ceil (span), s.land ? sel.length() + (int) (0.25 * spb) : 0, "Stutter");
    const int D = r.downbeat;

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
        const double rate = std::exp2 ((double) juce::jlimit (-12.0f, 12.0f, s.pitch) * k / 12.0);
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
    if (s.land)
        land (r.audio, D, take, sel);
    safety (r);
    return r;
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
