#pragma once

// The lalzin.com Connect API (see apps/connect/README.md). Every call is
// blocking: run them on a background thread (ThreadPool / Thread), never on
// the message thread.

#include "ConnectCore.h"

namespace gkc
{
struct HttpResult
{
    bool connected = false; // false = offline / timeout / DNS
    int status = 0;
    juce::String body;

    bool ok() const { return connected && status >= 200 && status < 300; }
};

namespace api
{
    /** https://www.lalzin.com, or GK_CONNECT_BASE (local testing). */
    juce::String baseUrl();
    juce::String userAgent();

    HttpResult getCatalog (const juce::String& lang);
    /** Sends the 6-digit code; the answer carries a signed "challenge" to
        send back with the code (the server keeps nothing). */
    HttpResult login (const juce::String& email, const juce::String& lang);
    /** The answer carries the long-lived "token" (it only holds a hash of
        the e-mail). */
    HttpResult verify (const juce::String& email, const juce::String& code, const juce::String& challenge,
                       const juce::String& lang, bool newsletter);
    HttpResult postEvent (const juce::String& jsonBody);
} // namespace api

/** Downloads an installer (or a zip of bundles) with the Bearer token, following the redirect by
    hand (the token is only sent to the API host, never to the file host),
    into a temp folder. Progress and cancel from any thread. */
class Download final : public juce::Thread
{
public:
    enum class Outcome
    {
        running,
        done,
        cancelled,
        offline,
        unauthorized,    // 401: token missing / expired -> verify the e-mail again
        blocked,         // 403: token blocked by the site
        tooManyRequests, // 429: download limits
        notFound,
        serverError,
        badFile
    };

    struct Result
    {
        Outcome outcome = Outcome::running;
        int status = 0;
        juce::File file;
    };

    /** What is downloaded: the installer (.pkg / .exe, checked by its magic)
        or the zip of signed bundles (macOS transparent update, "PK"). */
    enum class Payload
    {
        installer,
        bundlesZip
    };

    /** onFinished is called on the message thread (unless the Download was
        deleted first). */
    Download (juce::URL url, juce::String token, juce::File destFolder, juce::String fileStem, Os os, Payload payload,
              std::function<void (const Result&)> onFinished);
    ~Download() override;

    /** 0..1, or < 0 when the size is unknown. */
    float progress() const { return progressValue.load(); }
    juce::int64 bytesDone() const { return done.load(); }
    void cancel();

private:
    void run() override;
    Result fetch();

    juce::URL url;
    juce::String token;
    juce::File folder;
    juce::String stem;
    Os os;
    Payload payload;
    std::function<void (const Result&)> onFinished;
    std::atomic<float> progressValue { 0.0f };
    std::atomic<juce::int64> done { 0 };
    juce::CriticalSection streamLock;
    juce::WebInputStream* stream = nullptr;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
};
} // namespace gkc
