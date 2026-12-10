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
    HttpResult login (const juce::String& email, const juce::String& lang);
    HttpResult verify (const juce::String& email, const juce::String& code, Os os, const juce::String& device);
    HttpResult postEvent (const juce::String& jsonBody);

    /** A short description of this computer for the site's device list
        (system name only, nothing personal). */
    juce::String deviceDescription();
} // namespace api

/** Downloads an installer with the Bearer token, following the redirect by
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
        unauthorized,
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

    /** onFinished is called on the message thread (unless the Download was
        deleted first). */
    Download (juce::URL url, juce::String token, juce::File destFolder, juce::String fileStem, Os os,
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
    std::function<void (const Result&)> onFinished;
    std::atomic<float> progressValue { 0.0f };
    std::atomic<juce::int64> done { 0 };
    juce::CriticalSection streamLock;
    juce::WebInputStream* stream = nullptr;
    std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>> (true);
};
} // namespace gkc
