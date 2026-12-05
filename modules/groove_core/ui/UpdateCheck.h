#pragma once

namespace gk
{
/** "Is there a newer version?" — the small publishers' way: the plug-in
    reads a versions file on the website (OneKnobConfig::updateUrl) as
    rarely as possible: at most once a week for the whole suite (every
    plug-in shares the answer), only when a plug-in window opens, and never
    again while the update it already found is not installed, in the background (never on the audio thread, 2.5 s timeout,
    nothing happens offline), keeps the answer in the suite's settings file
    (SuiteSettings), and the editor shows a badge with a link to the download
    page. Nothing is downloaded or installed by the plug-in.

    One fetch at a time per plug-in binary, shared by all its open editors;
    closing an editor never waits for it (the fetch only stops, at most a few
    seconds, when the plug-in itself is unloaded).

    versions.json: { "plugins": { "<slug>": { "version": "0.2.0", "url": "https://..." }, ... } }

    Can be turned off (right-click on "made by LALZIN"; stored for every
    Groove Knobs plug-in) or with the environment variable GK_NO_UPDATE_CHECK
    (screenshots, CI). */
class UpdateCheck final
{
public:
    struct Result
    {
        juce::String latest, url;
    };

    UpdateCheck (juce::String slug, juce::String currentVersion, juce::String jsonUrl, std::function<void (const Result&)> onNewer);
    ~UpdateCheck();

    /** Fetches now (the menu's "check now"), whatever the last check. */
    void checkNow();

    static bool isEnabled();
    static void setEnabled (bool enabled);
    /** < 0 when a is older than b, 0 when equal, > 0 when newer ("0.10.1" > "0.9"). */
    static int compareVersions (const juce::String& a, const juce::String& b);
    /** The newer version for `slug` in a versions file, if any. */
    static std::optional<Result> newerIn (const juce::String& json, const juce::String& slug, const juce::String& currentVersion);

    static constexpr juce::int64 checkEveryMs = 7 * 24 * 60 * 60 * 1000;
    /** After an attempt that got no answer (offline, timeout, server down):
        no new automatic try before this, whatever the number of plug-in
        windows opened. Every attempt is written to the settings file before
        it starts, so the other plug-ins of the suite (other binaries, other
        hosts) see it and do not ask at the same time. */
    static constexpr juce::int64 retryAfterMs = 24 * 60 * 60 * 1000;
    /** Should an editor opening now ask the website? (the last answer, the last attempt) */
    static bool isDue (juce::int64 now, juce::int64 lastAnswerMs, juce::int64 lastAttemptMs) noexcept
    {
        return now - lastAnswerMs > checkEveryMs && now - lastAttemptMs > retryAfterMs;
    }

    /** Called on the message thread with a fresh versions file (all the
        open UpdateChecks of this binary). */
    static void broadcast (const juce::String& json);

private:
    void deliver (const juce::String& json);
    void startFetch();

    juce::String slug, currentVersion, jsonUrl;
    std::function<void (const Result&)> onNewer;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);

    JUCE_DECLARE_NON_COPYABLE (UpdateCheck)
};
} // namespace gk
