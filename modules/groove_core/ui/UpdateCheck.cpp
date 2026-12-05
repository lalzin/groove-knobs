namespace gk
{
namespace
{
    /** The open UpdateChecks of this binary (message thread only). */
    std::vector<UpdateCheck*>& openChecks()
    {
        static std::vector<UpdateCheck*> checks;
        return checks;
    }

    /** The one fetch of this binary, shared by all its editors. Outlives them:
        closing an editor never waits for the network. It is deleted (and the
        fetch cancelled) when JUCE shuts down, i.e. when the plug-in is
        unloaded. */
    class UpdateFetcher final : public juce::Thread, private juce::DeletedAtShutdown
    {
    public:
        static UpdateFetcher& get() // message thread
        {
            if (instance == nullptr)
                instance = new UpdateFetcher();
            return *instance;
        }

        ~UpdateFetcher() override
        {
            signalThreadShouldExit();
            {
                const juce::ScopedLock sl (streamLock);
                if (stream != nullptr)
                    stream->cancel();
            }
            stopThread (4000);
            if (instance == this)
                instance = nullptr;
        }

        /** Starts a fetch unless one is running (everyone gets its answer). */
        void request (const juce::String& url, const juce::String& userAgent)
        {
            if (isThreadRunning())
                return;
            jsonUrl = url;
            agent = userAgent;
            startThread (juce::Thread::Priority::low);
        }

    private:
        UpdateFetcher() : juce::Thread ("Groove Knobs update check") {}

        static constexpr size_t maxBytes = 512 * 1024;
        static constexpr juce::uint32 maxReadMs = 10000;

        void run() override
        {
            // only the plug-in's name and version go out (User-Agent), nothing else
            juce::WebInputStream ws (juce::URL (jsonUrl), false);
            ws.withExtraHeaders ("User-Agent: " + agent).withConnectionTimeout (2500).withNumRedirectsToFollow (3);
            {
                const juce::ScopedLock sl (streamLock);
                stream = &ws;
            }
            bool answered = false;
            juce::String json;
            if (! threadShouldExit() && ws.connect (nullptr))
            {
                answered = true;
                if (ws.getStatusCode() == 200)
                {
                    // read in chunks: stops when asked to, and on a stalled or
                    // oversized answer (the connection timeout does not cover it)
                    juce::MemoryOutputStream data;
                    char buffer[4096];
                    const auto start = juce::Time::getMillisecondCounter();
                    while (! threadShouldExit())
                    {
                        const int n = ws.read (buffer, (int) sizeof (buffer));
                        if (n <= 0)
                            break;
                        data.write (buffer, (size_t) n);
                        if (data.getDataSize() > maxBytes || juce::Time::getMillisecondCounter() - start > maxReadMs)
                        {
                            data.reset();
                            break;
                        }
                    }
                    json = data.toUTF8();
                }
            }
            {
                const juce::ScopedLock sl (streamLock);
                stream = nullptr;
            }
            if (threadShouldExit() || ! answered)
                return; // offline (or unloading): try again next time

            // the server answered (even "not found"): that was today's check
            const bool valid = juce::JSON::parse (json).isObject();
            {
                auto st = SuiteSettings::open();
                st->setValue ("lastCheckMs", juce::Time::currentTimeMillis());
                if (valid)
                    st->setValue ("versionsJson", json);
                st->saveIfNeeded();
            }
            if (valid)
                juce::MessageManager::callAsync ([json] { UpdateCheck::broadcast (json); });
        }

        static inline UpdateFetcher* instance = nullptr;
        juce::CriticalSection streamLock;
        juce::WebInputStream* stream = nullptr;
        juce::String jsonUrl, agent;
    };
} // namespace

bool UpdateCheck::isEnabled()
{
    if (juce::SystemStats::getEnvironmentVariable ("GK_NO_UPDATE_CHECK", {}).isNotEmpty())
        return false;
    return SuiteSettings::open()->getBoolValue ("updateCheck", true);
}

void UpdateCheck::setEnabled (bool enabled)
{
    auto s = SuiteSettings::open();
    s->setValue ("updateCheck", enabled);
    s->saveIfNeeded();
}

int UpdateCheck::compareVersions (const juce::String& a, const juce::String& b)
{
    auto pa = juce::StringArray::fromTokens (a.trim(), ".", ""), pb = juce::StringArray::fromTokens (b.trim(), ".", "");
    for (int i = 0; i < juce::jmax (pa.size(), pb.size()); ++i)
    {
        const int x = i < pa.size() ? pa[i].getIntValue() : 0, y = i < pb.size() ? pb[i].getIntValue() : 0;
        if (x != y)
            return x < y ? -1 : 1;
    }
    return 0;
}

std::optional<UpdateCheck::Result> UpdateCheck::newerIn (const juce::String& json, const juce::String& slug, const juce::String& currentVersion)
{
    const auto root = juce::JSON::parse (json);
    const auto entry = root.getProperty ("plugins", {}).getProperty (slug, {});
    const auto latest = entry.getProperty ("version", {}).toString();
    if (latest.isEmpty() || compareVersions (latest, currentVersion) <= 0)
        return std::nullopt;
    auto url = entry.getProperty ("url", {}).toString();
    if (! url.startsWithIgnoreCase ("https://"))
        url = "https://www.lalzin.com/plugins/" + slug; // only ever open an https page
    return Result { latest, url };
}

UpdateCheck::UpdateCheck (juce::String s, juce::String v, juce::String u, std::function<void (const Result&)> cb)
    : slug (std::move (s)), currentVersion (std::move (v)), jsonUrl (std::move (u)), onNewer (std::move (cb))
{
    openChecks().push_back (this);
    if (slug.isEmpty() || currentVersion.isEmpty() || ! jsonUrl.startsWithIgnoreCase ("https://") || ! isEnabled())
        return;
    // the last answer at once (offline too), then a fresh one if it is old
    auto st = SuiteSettings::open();
    const auto known = st->getValue ("versionsJson");
    deliver (known);
    // an update already found (and shown): nothing more to learn until it is installed
    if (newerIn (known, slug, currentVersion).has_value())
        return;
    const auto last = st->getValue ("lastCheckMs").getLargeIntValue();
    const auto attempt = st->getValue ("lastAttemptMs").getLargeIntValue();
    st.reset();
    if (isDue (juce::Time::currentTimeMillis(), last, attempt))
        startFetch();
}

UpdateCheck::~UpdateCheck()
{
    // never waits for the fetch: it carries on (or not) without us
    alive->store (false);
    auto& checks = openChecks();
    checks.erase (std::remove (checks.begin(), checks.end(), this), checks.end());
}

void UpdateCheck::checkNow()
{
    startFetch();
}

void UpdateCheck::startFetch()
{
    if (slug.isEmpty() || currentVersion.isEmpty() || ! jsonUrl.startsWithIgnoreCase ("https://"))
        return;
    {
        // written before the request: the suite's other plug-ins see it at once
        auto st = SuiteSettings::open();
        st->setValue ("lastAttemptMs", juce::Time::currentTimeMillis());
        st->saveIfNeeded();
    }
    UpdateFetcher::get().request (jsonUrl, "GrooveKnobs/" + slug + "/" + currentVersion);
}

void UpdateCheck::broadcast (const juce::String& json)
{
    const auto checks = openChecks(); // a callback may close an editor
    for (auto* c : checks)
        if (std::find (openChecks().begin(), openChecks().end(), c) != openChecks().end() && c->slug.isNotEmpty())
            if (const auto r = newerIn (json, c->slug, c->currentVersion); r && c->onNewer)
                c->onNewer (*r);
}

void UpdateCheck::deliver (const juce::String& json)
{
    if (json.isEmpty())
        return;
    if (const auto r = newerIn (json, slug, currentVersion))
    {
        auto flag = alive;
        auto cb = onNewer;
        juce::MessageManager::callAsync ([flag, cb, res = *r]
                                         {
                                             if (flag->load() && cb)
                                                 cb (res);
                                         });
    }
}
} // namespace gk
