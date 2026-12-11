#include "Api.h"
#include "Transparent.h"
#include <juce_events/juce_events.h>

#ifndef CONNECT_VERSION_STRING
 #define CONNECT_VERSION_STRING "0.0.0"
#endif

namespace gkc
{
namespace
{
    constexpr int connectTimeoutMs = 10000;
    constexpr size_t maxBodyBytes = 2 * 1024 * 1024;

    juce::String endpoint (const juce::String& path)
    {
        return api::baseUrl() + path;
    }

    HttpResult request (const juce::URL& url, bool post, const juce::String& extraHeaders = {})
    {
        HttpResult r;
        juce::WebInputStream ws (url, post);
        auto headers = "User-Agent: " + api::userAgent() + "\r\nAccept: application/json\r\n";
        if (post)
            headers << "Content-Type: application/json\r\n";
        ws.withExtraHeaders (headers + extraHeaders).withConnectionTimeout (connectTimeoutMs).withNumRedirectsToFollow (3);
        if (! ws.connect (nullptr))
            return r;
        r.connected = true;
        r.status = ws.getStatusCode();
        juce::MemoryOutputStream data;
        char buffer[8192];
        const auto start = juce::Time::getMillisecondCounter();
        for (;;)
        {
            const int n = ws.read (buffer, (int) sizeof (buffer));
            if (n <= 0)
                break;
            data.write (buffer, (size_t) n);
            if (data.getDataSize() > maxBodyBytes || juce::Time::getMillisecondCounter() - start > 30000)
                break; // oversized or stalled answer
        }
        r.body = data.toUTF8();
        return r;
    }

    HttpResult postJson (const juce::String& path, const juce::var& body)
    {
        return request (juce::URL (endpoint (path)).withPOSTData (juce::JSON::toString (body, true)), true);
    }

    /** The value of a response header, any case. */
    juce::String header (const juce::StringPairArray& headers, const juce::String& name)
    {
        for (int i = 0; i < headers.size(); ++i)
            if (headers.getAllKeys()[i].equalsIgnoreCase (name))
                return headers.getAllValues()[i].upToFirstOccurrenceOf (",", false, false).trim();
        return {};
    }

    juce::String hostOf (const juce::String& url)
    {
        return url.fromFirstOccurrenceOf ("://", false, false).upToFirstOccurrenceOf ("/", false, false).toLowerCase();
    }
} // namespace

namespace api
{
    juce::String baseUrl()
    {
        auto base = juce::SystemStats::getEnvironmentVariable ("GK_CONNECT_BASE", {}).trim();
        if (! base.startsWithIgnoreCase ("http://") && ! base.startsWithIgnoreCase ("https://"))
            base = "https://www.lalzin.com";
        return base.trimCharactersAtEnd ("/");
    }

    juce::String userAgent()
    {
        return "GrooveKnobsConnect/" CONNECT_VERSION_STRING " (" + osKey (currentOs()) + ")";
    }

    HttpResult getCatalog (const juce::String& lang)
    {
        return request (juce::URL (endpoint ("/api/connect/catalog")).withParameter ("lang", lang), false);
    }

    HttpResult login (const juce::String& email, const juce::String& lang)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("email", email.trim());
        o->setProperty ("lang", lang);
        return postJson ("/api/connect/login", juce::var (o));
    }

    HttpResult verify (const juce::String& email, const juce::String& code, const juce::String& challenge,
                       const juce::String& lang, bool newsletter)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("email", email.trim());
        o->setProperty ("code", code);
        o->setProperty ("challenge", challenge);
        o->setProperty ("lang", lang);
        o->setProperty ("newsletter", newsletter);
        return postJson ("/api/connect/verify", juce::var (o));
    }

    HttpResult postEvent (const juce::String& jsonBody)
    {
        return request (juce::URL (endpoint ("/api/connect/event")).withPOSTData (jsonBody), true);
    }
} // namespace api

//==============================================================================
Download::Download (juce::URL u, juce::String t, juce::File f, juce::String s, Os o, Payload p,
                    std::function<void (const Result&)> cb)
    : juce::Thread ("Groove Knobs Connect download"), url (std::move (u)), token (std::move (t)), folder (std::move (f)),
      stem (std::move (s)), os (o), payload (p), onFinished (std::move (cb))
{
    startThread();
}

Download::~Download()
{
    alive->store (false);
    cancel();
    stopThread (8000);
}

void Download::cancel()
{
    signalThreadShouldExit();
    const juce::ScopedLock sl (streamLock);
    if (stream != nullptr)
        stream->cancel();
}

void Download::run()
{
    auto result = fetch();
    if (threadShouldExit() && result.outcome != Outcome::done)
        result.outcome = Outcome::cancelled;
    if (result.outcome != Outcome::done)
        result.file.deleteFile();
    auto flag = alive;
    auto* self = this;
    juce::MessageManager::callAsync ([flag, self, result]
                                     {
                                         if (! flag->load() || ! self->onFinished)
                                             return;
                                         // a copy: the callback may delete this Download
                                         auto cb = self->onFinished;
                                         cb (result);
                                     });
}

Download::Result Download::fetch()
{
    Result r;
    folder.createDirectory();
    const auto apiHost = hostOf (api::baseUrl());
    auto current = url;
    for (int hop = 0; hop < 6 && ! threadShouldExit(); ++hop)
    {
        const auto target = current.toString (true);
        juce::String headers = "User-Agent: " + api::userAgent() + "\r\n";
        // the token goes to the API only, never to the storage the file is redirected to
        if (hostOf (target) == apiHost)
            headers << "Authorization: Bearer " << token << "\r\n";

        juce::WebInputStream ws (current, false);
        ws.withExtraHeaders (headers).withConnectionTimeout (connectTimeoutMs).withNumRedirectsToFollow (0);
        {
            const juce::ScopedLock sl (streamLock);
            stream = &ws;
        }
        const bool connected = ! threadShouldExit() && ws.connect (nullptr);
        auto unhook = [this]
        {
            const juce::ScopedLock sl (streamLock);
            stream = nullptr;
        };
        if (! connected)
        {
            unhook();
            r.outcome = threadShouldExit() ? Outcome::cancelled : Outcome::offline;
            return r;
        }
        r.status = ws.getStatusCode();
        if (r.status == 301 || r.status == 302 || r.status == 303 || r.status == 307 || r.status == 308)
        {
            auto location = header (ws.getResponseHeaders(), "Location");
            unhook();
            if (location.startsWith ("/"))
                location = target.upToFirstOccurrenceOf ("://", true, false) + hostOf (target) + location;
            // https only (http allowed when testing against a local GK_CONNECT_BASE)
            if (! location.startsWithIgnoreCase ("https://") && ! (api::baseUrl().startsWithIgnoreCase ("http://") && location.startsWithIgnoreCase ("http://")))
            {
                r.outcome = Outcome::serverError;
                return r;
            }
            current = juce::URL (location);
            continue;
        }
        if (r.status == 401 || r.status == 403 || r.status == 429)
        {
            unhook();
            r.outcome = r.status == 401 ? Outcome::unauthorized : r.status == 403 ? Outcome::blocked : Outcome::tooManyRequests;
            return r;
        }
        if (r.status == 404)
        {
            unhook();
            r.outcome = Outcome::notFound;
            return r;
        }
        if (r.status != 200)
        {
            unhook();
            r.outcome = Outcome::serverError;
            return r;
        }

        r.file = folder.getNonexistentChildFile (stem, payload == Payload::bundlesZip ? juce::String (".zip") : installerExtension (os), false);
        const auto total = ws.getTotalLength();
        progressValue = total > 0 ? 0.0f : -1.0f;
        {
            juce::FileOutputStream out (r.file);
            if (! out.openedOk())
            {
                unhook();
                r.outcome = Outcome::badFile;
                return r;
            }
            juce::HeapBlock<char> buffer (64 * 1024);
            juce::int64 got = 0;
            auto lastData = juce::Time::getMillisecondCounter();
            while (! threadShouldExit() && ! ws.isExhausted())
            {
                const int n = ws.read (buffer.get(), 64 * 1024);
                if (n < 0)
                    break;
                if (n == 0)
                {
                    if (juce::Time::getMillisecondCounter() - lastData > 60000)
                        break; // stalled for a minute
                    juce::Thread::sleep (20);
                    continue;
                }
                lastData = juce::Time::getMillisecondCounter();
                out.write (buffer.get(), (size_t) n);
                got += n;
                done = got;
                if (total > 0)
                    progressValue = (float) juce::jlimit (0.0, 1.0, (double) got / (double) total);
            }
            out.flush();
            unhook();
            if (threadShouldExit())
            {
                r.outcome = Outcome::cancelled;
                return r;
            }
            if (total > 0 && got != total)
            {
                r.outcome = Outcome::offline; // cut off
                return r;
            }
        }
        const bool looksRight = payload == Payload::bundlesZip ? tx::looksLikeZip (r.file) : looksLikeInstaller (r.file, os);
        r.outcome = looksRight ? Outcome::done : Outcome::badFile;
        return r;
    }
    r.outcome = threadShouldExit() ? Outcome::cancelled : Outcome::serverError;
    return r;
}
} // namespace gkc
