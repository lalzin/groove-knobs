#pragma once
// SING IT BACK — LISTEN: the key and scale of the music, heard.
//
// The input (mono) is gathered for a few bars; every 16384-sample frame (more
// at higher rates: ~0.34 s, half overlapping) its spectrum is folded onto the 12 pitch classes
// (a chroma vector: each note C3 .. B6 by the sum of its first partials, louder
// frames weigh more), and the sum is
// compared with the 24 major / minor key profiles of Krumhansl and Kessler
// (1982, published listener ratings): the best correlation gives the key.
// The audio thread only copies samples into a FIFO; the analysis runs on the
// message thread (SingItBackProcessor's timer), or directly (tests).

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

namespace sib
{
class KeyListener
{
public:
    struct Result
    {
        int key = 0;        // pitch class of the tonic, 0 = C
        bool minor = false; // the scale: Major (false) or Minor (true)
        double confidence = 0.0; // the best correlation (-1..1)
        bool valid = false;
    };

    /** Message thread (with the processor's prepareToPlay): allocates. */
    void prepare (double sampleRate)
    {
        rate = sampleRate;
        order = sampleRate <= 50000.0 ? 14 : sampleRate <= 100000.0 ? 15 : 16; // (bins of 3 Hz at most: C3 apart from B2 and C#3)
        size = 1 << order;
        fft = std::make_unique<juce::dsp::FFT> (order);
        window.resize ((size_t) size);
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) size);
        work.assign ((size_t) (2 * size), 0.0f);
        frame.assign ((size_t) size, 0.0f);
        fifoData.assign ((size_t) fifoSize, 0.0f);
        fifo.reset();
        filled = 0;
        prepared = true;
    }

    /** Message thread: listens for `seconds` (the previous result kept until a new one). */
    void start (double seconds)
    {
        chroma.fill (0.0);
        filled = 0;
        heard = 0;
        target = (std::int64_t) (juce::jlimit (2.0, 60.0, seconds) * rate);
        fifo.reset();
        listening = true;
    }
    void cancel() { listening = false; }
    bool isListening() const noexcept { return listening.load(); }
    /** 0..1 while listening. */
    float progress() const noexcept { return target > 0 ? juce::jlimit (0.0f, 1.0f, (float) heardShown.load() / (float) target) : 0.0f; }

    /** Audio thread: the input (mono), copied for the analysis while listening. */
    void push (const float* x, int n) noexcept
    {
        if (! listening.load (std::memory_order_relaxed) || ! prepared)
            return;
        const auto scope = fifo.write (n); // (full: the rest is skipped)
        if (scope.blockSize1 > 0)
            std::copy (x, x + scope.blockSize1, fifoData.data() + scope.startIndex1);
        if (scope.blockSize2 > 0)
            std::copy (x + scope.blockSize1, x + scope.blockSize1 + scope.blockSize2, fifoData.data() + scope.startIndex2);
    }

    /** Message thread: analyses what arrived; true when the listening is
        over (the result then ready in result()). */
    bool pump()
    {
        if (! listening)
            return false;
        const auto scope = fifo.read (fifo.getNumReady());
        if (scope.blockSize1 > 0)
            analyse (fifoData.data() + scope.startIndex1, scope.blockSize1);
        if (scope.blockSize2 > 0)
            analyse (fifoData.data() + scope.startIndex2, scope.blockSize2);
        if (heard < target)
            return false;
        listening = false;
        last = estimate (chroma);
        return true;
    }

    /** Analyses samples directly (tests; pump() on the message thread). */
    void analyse (const float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            frame[(size_t) filled++] = x[i];
            if (filled == size)
            {
                addFrame();
                // hop: half a frame
                std::copy (frame.begin() + size / 2, frame.end(), frame.begin());
                filled = size / 2;
            }
        }
        heard += n;
        heardShown = heard;
    }

    Result result() const noexcept { return last; }
    const std::array<double, 12>& getChroma() const noexcept { return chroma; }

    /** The key of a chroma vector (Krumhansl-Kessler profiles, Pearson correlation). */
    static Result estimate (const std::array<double, 12>& c)
    {
        static const double majorProfile[12] { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
        static const double minorProfile[12] { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };
        Result best;
        double total = 0.0;
        for (double v : c)
            total += v;
        if (total <= 1.0e-9)
            return best; // nothing heard
        best.confidence = -2.0;
        for (int mode = 0; mode < 2; ++mode)
            for (int tonic = 0; tonic < 12; ++tonic)
            {
                const double* prof = mode == 0 ? majorProfile : minorProfile;
                double mx = 0.0, my = 0.0;
                for (int k = 0; k < 12; ++k)
                {
                    mx += c[(size_t) ((tonic + k) % 12)];
                    my += prof[k];
                }
                mx /= 12.0;
                my /= 12.0;
                double sxy = 0.0, sxx = 0.0, syy = 0.0;
                for (int k = 0; k < 12; ++k)
                {
                    const double dx = c[(size_t) ((tonic + k) % 12)] - mx, dy = prof[k] - my;
                    sxy += dx * dy;
                    sxx += dx * dx;
                    syy += dy * dy;
                }
                const double r = sxy / std::sqrt (std::max (1.0e-12, sxx * syy));
                if (r > best.confidence)
                {
                    best.confidence = r;
                    best.key = tonic;
                    best.minor = mode == 1;
                }
            }
        best.valid = true;
        return best;
    }

private:
    void addFrame()
    {
        std::fill (work.begin(), work.end(), 0.0f);
        double energy = 0.0;
        for (int i = 0; i < size; ++i)
        {
            work[(size_t) i] = frame[(size_t) i] * window[(size_t) i];
            energy += (double) frame[(size_t) i] * frame[(size_t) i];
        }
        if (energy / size < 1.0e-8) // (-80 dBFS: silence does not vote)
            return;
        fft->performFrequencyOnlyForwardTransform (work.data(), true);
        // each note C3 .. B6 by its harmonic sum (its partials 1..4, weighted
        // 1, 1/2, 1/3, 1/4, each the strongest bin within a quarter tone):
        // a note's own partials (its fifth, an octave and a fifth up) do not
        // vote for other keys as much as the plain spectrum would
        std::array<double, 12> c {};
        const double binHz = rate / size;
        auto peak = [this, binHz] (double f)
        {
            const int lo = juce::jmax (1, (int) std::floor (f * 0.9857 / binHz)), hi = juce::jmin (size / 2 - 1, (int) std::ceil (f * 1.0145 / binHz));
            float m = 0.0f;
            for (int b = lo; b <= hi; ++b)
                m = juce::jmax (m, work[(size_t) b]);
            return (double) m;
        };
        for (int note = 48; note < 96; ++note)
        {
            const double f = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            double sal = 0.0;
            for (int h = 1; h <= 4; ++h)
                sal += peak (f * h) / h;
            c[(size_t) (note % 12)] += sal;
        }
        for (int k = 0; k < 12; ++k)
            chroma[(size_t) k] += c[(size_t) k];
    }

    static constexpr int fifoSize = 1 << 17;
    double rate = 48000.0;
    int order = 12, size = 4096, filled = 0;
    bool prepared = false;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, work, frame, fifoData;
    juce::AbstractFifo fifo { fifoSize };
    std::array<double, 12> chroma {};
    std::int64_t heard = 0, target = 0;
    std::atomic<std::int64_t> heardShown { 0 };
    std::atomic<bool> listening { false };
    Result last;
};
} // namespace sib
