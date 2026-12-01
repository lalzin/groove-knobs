#pragma once

namespace gk
{
/** Settings shared by every Groove Knobs plug-in (all instances, all formats,
    all hosts): a small properties file in the user's application data folder
    ("LALZIN/Groove Knobs.settings"). Several plug-ins may read or write it at
    the same time, so every access goes through an inter-process lock. */
struct SuiteSettings
{
    /** A fresh view of the file (short-lived: read, change, save, drop). */
    static std::unique_ptr<juce::PropertiesFile> open();

    /** "Reduce animations" (right-click on "made by LALZIN"), off by default.
        Read from the file once per process, then cached: cheap enough to ask
        every frame. */
    static bool reduceAnimations();
    static void setReduceAnimations (bool reduce);
};

/** Caps how often something animated is repainted, by time (not by frame
    count: the editor ticks at the screen's refresh rate, 60 to 240 Hz).

        if (limiter.due (dt)) repaint();

    Default 30 fps; 15 fps when "Reduce animations" is on. */
class FrameLimiter
{
public:
    static constexpr double defaultHz = 30.0, reducedHz = 15.0;

    explicit FrameLimiter (double hz = defaultHz) noexcept { setRate (hz); }

    void setRate (double hz) noexcept { rateHz = juce::jmax (1.0, hz); }
    double getRate() const noexcept { return rateHz; }

    /** Adds dt seconds; true when a repaint is due. Follows the suite's
        "Reduce animations" setting. */
    bool due (double dt) { return due (dt, SuiteSettings::reduceAnimations()); }

    /** Same, with the reduced setting given (tests). */
    bool due (double dt, bool reduced) noexcept
    {
        const double interval = 1.0 / (reduced ? juce::jmin (rateHz, reducedHz) : rateHz);
        elapsed += juce::jmax (0.0, dt);
        // 10 % slack: a 60 Hz display whose two vblanks add up to 33.2 ms
        // still gets its 30 fps (instead of 20 every other time); the
        // remainder (possibly negative) is carried, so the average rate is
        // the asked one
        if (elapsed < interval * 0.9)
            return false;
        elapsed = elapsed >= 2.0 * interval ? 0.0 : elapsed - interval;
        return true;
    }

    /** The next due() returns true (a state change to show at once). */
    void trigger() noexcept { elapsed = 1.0e9; }

private:
    double rateHz = defaultHz, elapsed = 1.0e9;
};
} // namespace gk
