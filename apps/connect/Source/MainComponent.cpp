#include "MainComponent.h"
#include "ConnectLocation.h"
#include "DemoData.h"
#include "Platform.h"

#ifndef CONNECT_VERSION_STRING
 #define CONNECT_VERSION_STRING "0.0.0"
#endif

namespace gkc
{
namespace
{
    constexpr int pagePadding = 28, headerHeight = 86, noticeHeight = 46;
    constexpr juce::uint32 installWatchMs = 10 * 60 * 1000;

    /** Only ever open https pages from the catalog. */
    juce::URL safePage (const juce::String& url, const juce::String& fallback)
    {
        return juce::URL (url.startsWithIgnoreCase ("https://") ? url : fallback);
    }
} // namespace

//==============================================================================
MainComponent::MainComponent (Options o) : options (o)
{
    gkc::setLanguage (options.language.isNotEmpty() ? options.language : settings.language());
    setOpaque (true);

    addAndMakeVisible (sidebar);
    viewport.setScrollBarsShown (true, false);
    viewport.setViewedComponent (&holder, false);
    for (auto* page : std::initializer_list<juce::Component*> { &myPage, &updatesPage, &discoverPage, &detailPage, &settingsPage })
    {
        page->setPaintingIsUnclipped (true); // shadows may spill into the padding
        holder.addChildComponent (page);
    }
    myPage.setVisible (true);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);
    addAndMakeVisible (refreshButton);
    addChildComponent (noticeButton);
    refreshButton.onClick = [this]
    {
        detectAll();
        fetchCatalog();
    };
    noticeButton.onClick = [this]
    {
        const bool connectNewer = catalog.connectVersion.isNotEmpty() && compareVersions (catalog.connectVersion, CONNECT_VERSION_STRING) > 0;
        if (offline || catalogFailed)
            fetchCatalog();
        else if (! emailVerified())
            showWelcome();
        else if (connectNewer)
            safePage (os == Os::macos ? catalog.connectMacUrl : catalog.connectWindowsUrl, gkconnect::webFallbackUrl).launchInDefaultBrowser();
    };

    welcome.onSendCode = [this] (const juce::String& e) { sendCode (e); };
    welcome.onVerify = [this] (const juce::String& e, const juce::String& c, bool nl) { verifyCode (e, c, nl); };
    welcome.onLater = [this]
    {
        welcome.setVisible (false);
        pendingActionSlug.clear();
        queue.clear();
        refreshAll();
    };
    addChildComponent (welcome);

    if (options.demo)
    {
        demoInstalled = { { "french-filter", "0.1.12" }, { "boogie-trio", "0.1.11" }, { "backwash", "0.1.11" },
                          { "sing-it-back", "0.1.12" }, { "kick-lock", "0.1.12" },    { "crackle", "0.1.11" },
                          { "head-spin", "0.1.12" },    { "ballroom", "0.1.12" } };
        liveCatalog = true;
        loading = false;
        if (auto c = Catalog::parse (demo::catalogJson (language() == Lang::fr)))
            loadCatalog (*c);
        switch (options.shot)
        {
            case Shot::updates: navigate (View::updates); break;
            case Shot::detail: openDetail ("kick-lock"); break;
            case Shot::installing:
                if (auto* s = stateFor ("backwash"))
                {
                    s->phase = RowState::Phase::downloading;
                    s->progress = 0.42f;
                }
                if (auto* s = stateFor ("crackle"))
                    s->phase = RowState::Phase::waitingInstaller;
                if (auto* s = stateFor ("kick-lock"))
                    s->highlight = 1.0f;
                navigate (View::updates);
                break;
            case Shot::welcome: showWelcome(); break;
            case Shot::welcomeCode:
                showWelcome();
                welcome.showCodeStep ("dj@lalzin.com");
                break;
            case Shot::grid:
            case Shot::none: break;
        }
    }
    else
    {
        platform::registerUrlScheme();
        auto c = Catalog::parse (settings.cachedCatalog());
        if (! c)
            c = Catalog::parse (demo::builtinCatalogJson());
        if (c)
            loadCatalog (*c);
        // installs or updates started before a restart: watch them again
        for (auto& s : states)
            if (settings.hasPending (s->entry.slug))
            {
                watches.push_back ({ s->entry.slug, settings.pendingFrom (s->entry.slug), false,
                                     juce::Time::getMillisecondCounter() + installWatchMs });
                s->phase = RowState::Phase::waitingInstaller;
            }
        fetchCatalog();
        // first launch: the welcome card asks for the e-mail, once
        if (! settings.isVerified() && ! settings.welcomeShown())
        {
            settings.setWelcomeShown();
            showWelcome();
        }
    }

    retranslate();
    setSize (defaultWidth, defaultHeight);
    if (options.shot == Shot::none)
        startTimerHz (10);
}

MainComponent::~MainComponent()
{
    stopTimer();
    download.reset();
    pool.removeAllJobs (true, 12000);
}

//==============================================================================
bool MainComponent::emailVerified() const
{
    if (options.demo)
        return options.shot != Shot::welcome && options.shot != Shot::welcomeCode;
    return settings.isVerified();
}

juce::String MainComponent::verifiedEmail() const
{
    return options.demo ? juce::String ("dj@lalzin.com") : settings.email();
}

int MainComponent::updateCount() const
{
    int n = 0;
    for (auto& s : states)
        if (s->status == Status::updateAvailable && s->entry.availableOn (os))
            ++n;
    return n;
}

double MainComponent::animationTime() const
{
    return options.shot != Shot::none ? 0.3 : juce::Time::getMillisecondCounterHiRes() / 1000.0;
}

void MainComponent::runAsync (std::function<HttpResult()> workFn, std::function<void (const HttpResult&)> doneFn)
{
    juce::Component::SafePointer<MainComponent> safe (this);
    pool.addJob ([safe, work = std::move (workFn), done = std::move (doneFn)]
                 {
                     auto result = work();
                     juce::MessageManager::callAsync ([safe, done, result]
                                                      {
                                                          if (safe != nullptr && done)
                                                              done (result);
                                                      });
                 });
}

void MainComponent::sendEvent (const juce::String& slug, const juce::String& from, const juce::String& to, const juce::String& kind)
{
    if (options.demo)
        return;
    // anonymous: the plug-in, versions and OS only (no token, no id, no e-mail)
    const auto body = eventBody (slug, from, to, os, kind);
    pool.addJob ([body] { api::postEvent (body); });
}

//==============================================================================
void MainComponent::fetchCatalog()
{
    if (options.demo)
        return;
    loading = true;
    const auto lang = languageCode();
    runAsync ([lang] { return api::getCatalog (lang); },
              [this] (const HttpResult& r)
              {
                  loading = false;
                  if (r.ok())
                      if (auto c = Catalog::parse (r.body))
                      {
                          offline = catalogFailed = false;
                          liveCatalog = true;
                          settings.setCachedCatalog (r.body);
                          loadCatalog (*c);
                          return;
                      }
                  // offline or a bad answer: the installed versions only
                  offline = ! r.connected;
                  catalogFailed = r.connected;
                  catalogError = r.connected ? tr (Txt::serverError, juce::String (r.status)) : tr (Txt::offline);
                  refreshAll();
              });
}

void MainComponent::loadCatalog (const Catalog& c)
{
    catalog = c;
    // keep the per-plug-in state (phase, messages) of plug-ins still listed
    std::vector<std::unique_ptr<RowState>> next;
    for (const auto& entry : catalog.plugins)
    {
        std::unique_ptr<RowState> st;
        for (auto& old : states)
            if (old != nullptr && old->entry.slug == entry.slug)
                st = std::move (old);
        if (st == nullptr)
            st = std::make_unique<RowState>();
        st->entry = entry;
        next.push_back (std::move (st));
    }
    // the pages hold references to the old states: drop their cards first
    states.swap (next);
    for (auto& s : states)
        detectRow (*s);
    for (auto* p : { &myPage, &updatesPage, &discoverPage })
        p->rebuild();
    refreshAll();
    applyFocus();
}

void MainComponent::detectRow (RowState& st)
{
    if (options.demo)
    {
        st.installed = {};
        if (auto it = demoInstalled.find (st.entry.slug); it != demoInstalled.end())
        {
            st.installed.version = it->second;
            st.installed.copies.push_back ({ juce::File(), it->second });
            if (st.entry.slug != "kick-lock")
                st.installed.copies.push_back ({ juce::File(), it->second }); // VST3 + AU
        }
    }
    else
    {
        st.installed = detectInstalled (st.entry, defaultPluginFolders (os), os, platform::binaryVersion);
    }
    st.status = computeStatus (st.entry, st.installed.version, st.installed.isInstalled(), os);
    // without a live catalog the latest versions are unknown: no "update" claims
    if (! liveCatalog && st.entry.version.isEmpty())
        st.status = st.installed.isInstalled() ? Status::upToDate : Status::notInstalled;
}

void MainComponent::detectAll()
{
    for (auto& s : states)
        detectRow (*s);
    for (auto* p : { &myPage, &updatesPage, &discoverPage })
        p->rebuild();
    refreshAll();
}

void MainComponent::refreshAll()
{
    sidebar.setCurrent (view);
    for (auto* p : { &myPage, &updatesPage, &discoverPage })
        p->refresh();
    detailPage.refresh();
    settingsPage.refresh();
    const auto notice = noticeText();
    noticeButton.setVisible (notice.isNotEmpty() && view != View::detail);
    noticeButton.setButtonText (offline || catalogFailed ? tr (Txt::refresh) : ! emailVerified() ? tr (Txt::verifyEmail) : tr (Txt::download));
    noticeButton.setStyle (offline || catalogFailed || emailVerified() ? ActionButton::Style::secondary : ActionButton::Style::primary);
    refreshButton.setVisible (view != View::detail && view != View::settings);
    refreshButton.setTooltip (tr (Txt::refresh));
    resized();
    repaint();
}

juce::String MainComponent::noticeText() const
{
    if (offline || catalogFailed)
        return catalogError;
    if (! emailVerified() && ! options.demo)
        return tr (Txt::needEmail);
    if (catalog.connectVersion.isNotEmpty() && compareVersions (catalog.connectVersion, CONNECT_VERSION_STRING) > 0)
        return tr (Txt::newConnect, catalog.connectVersion);
    return {};
}

RowState* MainComponent::stateFor (const juce::String& slug)
{
    for (auto& s : states)
        if (s->entry.slug == slug)
            return s.get();
    return nullptr;
}

juce::Component* MainComponent::currentPage()
{
    switch (view)
    {
        case View::myPlugins: return &myPage;
        case View::updates: return &updatesPage;
        case View::discover: return &discoverPage;
        case View::settings: return &settingsPage;
        case View::detail: return &detailPage;
    }
    return &myPage;
}

//==============================================================================
void MainComponent::navigate (View v)
{
    if (v == View::myPlugins && view == View::detail)
        v = lastGridView; // the detail page's "back"
    if (v != View::detail && v != View::settings)
        lastGridView = v;
    const bool changed = v != view;
    view = v;
    auto* page = currentPage();
    for (auto* c : holder.getChildren())
        c->setVisible (c == page);
    if (changed)
    {
        viewport.setViewPosition (0, 0);
        if (isShowing())
            juce::Desktop::getInstance().getAnimator().fadeIn (page, 160);
    }
    refreshAll();
}

void MainComponent::openDetail (const juce::String& slug)
{
    if (stateFor (slug) == nullptr)
        return;
    detailPage.show (slug);
    navigate (View::detail);
}

void MainComponent::focusPlugin (const juce::String& slug)
{
    pendingFocus = slug;
    applyFocus();
}

void MainComponent::applyFocus()
{
    if (pendingFocus.isEmpty())
        return;
    if (auto* st = stateFor (pendingFocus))
    {
        st->highlight = 1.0f;
        openDetail (pendingFocus);
        pendingFocus.clear();
    }
}

void MainComponent::windowActivated()
{
    if (! options.demo)
        detectAll();
    pollWatches();
}

//==============================================================================
void MainComponent::timerCallback()
{
    ++tick;
    if (download != nullptr)
        if (auto* st = stateFor (downloadSlug); st != nullptr && st->phase == RowState::Phase::downloading)
        {
            st->progress = download->progress();
            st->bytes = download->bytesDone();
        }
    for (auto& s : states)
        if (s->highlight > 0.0f && tick > 25) // lit 2.5 s, then fades
        {
            s->highlight = juce::jmax (0.0f, s->highlight - 0.04f);
            if (auto* c = (view == View::updates ? updatesPage : view == View::discover ? discoverPage : myPage).cardFor (s->entry.slug))
                c->repaint();
        }
    if (tick % 20 == 0 && ! watches.empty())
        pollWatches();
}

void MainComponent::pollWatches()
{
    if (watches.empty())
        return;
    const auto now = juce::Time::getMillisecondCounter();
    bool changed = false;
    for (auto it = watches.begin(); it != watches.end();)
    {
        auto* st = stateFor (it->slug);
        if (st == nullptr)
        {
            it = watches.erase (it);
            continue;
        }
        detectRow (*st);
        bool finished = false;
        if (it->uninstall)
        {
            if (! st->installed.isInstalled())
            {
                sendEvent (it->slug, it->from, {}, "uninstalled");
                st->message = tr (Txt::uninstalledOk, st->entry.name);
                finished = true;
            }
        }
        else if (st->installed.isInstalled() && st->installed.version.isNotEmpty()
                 && (it->from.isEmpty() || compareVersions (st->installed.version, it->from) != 0))
        {
            // the new version is on disk: that is what the site counts
            const bool fresh = it->from.isEmpty();
            sendEvent (it->slug, it->from, st->installed.version, fresh ? "install_installed" : "update_installed");
            st->message = fresh ? tr (Txt::installedOk, st->entry.name, st->installed.version)
                                : tr (Txt::updatedOk, st->entry.name, st->installed.version);
            finished = true;
        }
        if (! finished && (int) (now - it->deadline) >= 0)
        {
            st->message = tr (Txt::installerTimeout);
            finished = true;
        }
        if (finished)
        {
            changed = true;
            st->messageIsError = false;
            st->phase = RowState::Phase::idle;
            if (! it->uninstall)
                settings.clearPending (it->slug);
            it = watches.erase (it);
        }
        else
        {
            ++it;
        }
    }
    if (changed)
        detectAll();
}

//==============================================================================
void MainComponent::primaryAction (const juce::String& slug)
{
    startInstall (slug);
}

void MainComponent::showRowMenu (const juce::String& slug, juce::Component* target)
{
    auto* st = stateFor (slug);
    if (st == nullptr)
        return;
    juce::PopupMenu m;
    const bool idle = st->phase == RowState::Phase::idle;
    m.addItem (tr (Txt::details), [this, slug] { openDetail (slug); });
    if (st->status == Status::updateAvailable)
        m.addItem (tr (Txt::update), idle && ! options.demo, false, [this, slug] { startInstall (slug); });
    m.addItem (tr (Txt::openPage), [this, slug] { openPage (slug); });
    if (st->installed.isInstalled())
    {
        m.addItem (os == Os::macos ? tr (Txt::revealMac) : tr (Txt::revealWin), ! options.demo, false, [this, slug] { revealFiles (slug); });
        m.addSeparator();
        m.addItem (tr (Txt::uninstall), idle && ! options.demo, false, [this, slug] { confirmUninstall (slug); });
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target).withParentComponent (this));
}

void MainComponent::openPage (const juce::String& slug)
{
    if (auto* st = stateFor (slug))
        safePage (st->entry.page, "https://www.lalzin.com/plugins/" + slug).launchInDefaultBrowser();
}

void MainComponent::revealFiles (const juce::String& slug)
{
    if (auto* st = stateFor (slug); st != nullptr && ! st->installed.copies.empty() && st->installed.copies.front().file != juce::File())
        st->installed.copies.front().file.revealToUser();
}

void MainComponent::startInstall (const juce::String& slug)
{
    auto* st = stateFor (slug);
    if (st == nullptr || ! st->entry.availableOn (os) || options.demo)
        return;
    if (! settings.isVerified())
    {
        pendingActionSlug = slug;
        showWelcome();
        return;
    }
    if (download != nullptr)
    {
        if (downloadSlug != slug && ! queue.contains (slug))
            queue.add (slug);
        return;
    }
    const auto kind = downloadKind (st->status);
    const auto from = kind == "update" ? st->installed.version : juce::String();
    const auto url = downloadUrl (api::baseUrl(), slug, os, kind, from);
    const auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GrooveKnobsConnect");
    const auto stem = st->entry.name.removeCharacters (" ") + "-" + (st->entry.version.isNotEmpty() ? st->entry.version : "latest");

    st->phase = RowState::Phase::downloading;
    st->progress = 0.0f;
    st->bytes = 0;
    st->message.clear();
    st->messageIsError = false;
    downloadSlug = slug;
    download = std::make_unique<Download> (url, settings.token(), folder, stem, os,
                                           [this, slug] (const Download::Result& r) { onDownloadFinished (slug, r); });
    refreshAll();
}

void MainComponent::onDownloadFinished (const juce::String& slug, const Download::Result& result)
{
    download.reset();
    downloadSlug.clear();
    auto* st = stateFor (slug);
    if (st == nullptr)
        return;
    st->phase = RowState::Phase::idle;
    st->messageIsError = true;
    using O = Download::Outcome;
    switch (result.outcome)
    {
        case O::done:
        {
            const auto from = st->installed.isInstalled() ? st->installed.version : juce::String();
            st->messageIsError = false;
            if (platform::openInstaller (result.file))
            {
                st->phase = RowState::Phase::waitingInstaller;
                settings.setPending (slug, from);
                watches.erase (std::remove_if (watches.begin(), watches.end(), [&] (const Watch& w) { return w.slug == slug; }),
                               watches.end());
                watches.push_back ({ slug, from, false, juce::Time::getMillisecondCounter() + installWatchMs });
            }
            else
            {
                st->message = tr (Txt::openFailed, result.file.getFullPathName());
                st->messageIsError = true;
                result.file.revealToUser();
            }
            break;
        }
        case O::cancelled:
            st->message.clear();
            queue.clear();
            break;
        case O::unauthorized:
            // token expired or refused: verify the e-mail again, then resume
            settings.clearToken();
            st->message = tr (Txt::sessionExpired);
            queue.clear();
            pendingActionSlug = slug;
            showWelcome (tr (Txt::sessionExpired));
            break;
        case O::blocked:
            st->message = tr (Txt::blockedMsg);
            queue.clear();
            break;
        case O::tooManyRequests:
            st->message = tr (Txt::downloadQuota);
            queue.clear();
            break;
        case O::offline: st->message = tr (Txt::netError); break;
        case O::notFound:
        case O::serverError: st->message = tr (Txt::serverError, juce::String (result.status)); break;
        case O::badFile: st->message = tr (Txt::badFile); break;
        case O::running: break;
    }
    refreshAll();
    startNextInQueue();
}

void MainComponent::cancelDownload (const juce::String& slug)
{
    if (download != nullptr && downloadSlug == slug)
        download->cancel(); // onDownloadFinished follows
}

void MainComponent::updateAll()
{
    if (options.demo)
        return;
    for (auto& s : states)
        if (s->status == Status::updateAvailable && s->phase == RowState::Phase::idle && s->entry.availableOn (os)
            && s->entry.slug != downloadSlug && ! queue.contains (s->entry.slug))
            queue.add (s->entry.slug);
    if (! settings.isVerified())
    {
        if (! queue.isEmpty())
            pendingActionSlug = "*";
        showWelcome();
        return;
    }
    startNextInQueue();
}

void MainComponent::startNextInQueue()
{
    if (download != nullptr || queue.isEmpty() || ! settings.isVerified())
        return;
    const auto next = queue[0];
    queue.remove (0);
    startInstall (next);
}

void MainComponent::confirmUninstall (const juce::String& slug)
{
    auto* st = stateFor (slug);
    if (st == nullptr || options.demo)
        return;
    juce::Component::SafePointer<MainComponent> safe (this);
    auto opts = juce::MessageBoxOptions()
                    .withIconType (juce::MessageBoxIconType::QuestionIcon)
                    .withTitle (tr (Txt::confirmUninstallTitle, st->entry.name))
                    .withMessage (os == Os::macos ? tr (Txt::confirmUninstallMac) : tr (Txt::confirmUninstallWin))
                    .withButton (tr (Txt::uninstall))
                    .withButton (tr (Txt::cancel))
                    .withAssociatedComponent (this);
    juce::AlertWindow::showAsync (opts,
                                  [safe, slug] (int result)
                                  {
                                      if (safe != nullptr && result == 1)
                                          safe->uninstall (slug);
                                  });
}

void MainComponent::uninstall (const juce::String& slug)
{
    auto* st = stateFor (slug);
    if (st == nullptr || options.demo)
        return;
    detectRow (*st);
    const auto from = st->installed.version;
    const auto result = platform::uninstall (st->entry, st->installed);
    if (result.uninstallerStarted)
    {
        st->phase = RowState::Phase::waitingUninstall;
        st->message = tr (Txt::uninstallerOpened, st->entry.name);
        st->messageIsError = false;
        watches.push_back ({ slug, from, true, juce::Time::getMillisecondCounter() + installWatchMs });
    }
    else
    {
        detectRow (*st);
        if (! st->installed.isInstalled())
        {
            sendEvent (slug, from, {}, "uninstalled");
            st->message = tr (Txt::uninstalledOk, st->entry.name);
            st->messageIsError = false;
        }
        if (! result.failed.isEmpty())
        {
            st->message = os == Os::macos ? tr (Txt::uninstallFailedMac) : tr (Txt::uninstallFailedWin);
            st->messageIsError = true;
            const auto folder = result.failed.getFirst();
            juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                              .withIconType (juce::MessageBoxIconType::WarningIcon)
                                              .withTitle (st->entry.name)
                                              .withMessage (st->message)
                                              .withButton (tr (Txt::showFolder))
                                              .withButton (tr (Txt::close))
                                              .withAssociatedComponent (this),
                                          [folder] (int r)
                                          {
                                              if (r == 1)
                                                  folder.revealToUser();
                                          });
        }
    }
    detectAll();
}

//==============================================================================
void MainComponent::showWelcome (const juce::String& error)
{
    welcome.showEmailStep (settings.email());
    welcome.setError (error);
    welcome.setVisible (true);
    welcome.toFront (true);
}

void MainComponent::sendCode (const juce::String& email)
{
    if (options.demo)
        return welcome.showCodeStep (email);
    welcome.setBusy (true);
    const auto lang = languageCode();
    runAsync ([email, lang] { return api::login (email, lang); },
              [this, email] (const HttpResult& r)
              {
                  welcome.setBusy (false);
                  const auto ch = r.ok() ? juce::JSON::parse (r.body).getProperty ("challenge", {}).toString() : juce::String();
                  if (ch.isNotEmpty())
                  {
                      challenge = ch;
                      welcome.showCodeStep (email);
                  }
                  else if (! r.connected)
                      welcome.setError (tr (Txt::netError));
                  else if (r.status == 429)
                      welcome.setError (tr (Txt::quota));
                  else if (r.status == 400)
                      welcome.setError (tr (Txt::badEmail));
                  else
                      welcome.setError (tr (Txt::serverError, juce::String (r.status)));
              });
}

void MainComponent::verifyCode (const juce::String& email, const juce::String& code, bool newsletter)
{
    if (options.demo)
        return welcome.setVisible (false);
    welcome.setBusy (true);
    const auto lang = languageCode();
    const auto ch = challenge;
    runAsync ([email, code, ch, lang, newsletter] { return api::verify (email, code, ch, lang, newsletter); },
              [this, email] (const HttpResult& r)
              {
                  welcome.setBusy (false);
                  const auto token = r.ok() ? juce::JSON::parse (r.body).getProperty ("token", {}).toString() : juce::String();
                  if (token.isNotEmpty())
                  {
                      // verified once: the token is kept, the e-mail is never asked again
                      settings.setVerified (email, token);
                      challenge.clear();
                      welcome.setVisible (false);
                      refreshAll();
                      const auto resume = pendingActionSlug;
                      pendingActionSlug.clear();
                      if (resume == "*")
                          startNextInQueue();
                      else if (resume.isNotEmpty())
                          startInstall (resume);
                      return;
                  }
                  if (! r.connected)
                      welcome.setError (tr (Txt::netError));
                  else if (r.status == 401 || r.status == 400 || r.ok())
                      welcome.setError (tr (Txt::wrongCode));
                  else if (r.status == 429)
                      welcome.setError (tr (Txt::quota));
                  else
                      welcome.setError (tr (Txt::serverError, juce::String (r.status)));
              });
}

void MainComponent::setLanguageSetting (const juce::String& lang)
{
    settings.setLanguage (lang);
    gkc::setLanguage (lang);
    retranslate();
    // taglines and release notes come in the catalog's language
    if (options.demo)
    {
        if (auto c = Catalog::parse (demo::catalogJson (language() == Lang::fr)))
            loadCatalog (*c);
    }
    else
    {
        fetchCatalog();
    }
}

void MainComponent::retranslate()
{
    welcome.retranslate();
    refreshAll();
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Theme::window());
    // a faint warm glow in the top right corner of the main area
    const auto main = getLocalBounds().withTrimmedLeft (Sidebar::width).toFloat();
    juce::ColourGradient glow (Theme::coral().withAlpha (0.07f), main.getRight(), main.getY(), Theme::coral().withAlpha (0.0f),
                               main.getRight() - 520.0f, main.getY() + 380.0f, true);
    g.setGradientFill (glow);
    g.fillRect (main);

    if (! noticeArea.isEmpty())
    {
        const auto n = noticeArea.toFloat();
        const bool bad = offline || catalogFailed;
        g.setColour (bad ? juce::Colour (0xff3a2326) : Theme::card());
        g.fillRoundedRectangle (n, 10.0f);
        g.setColour (bad ? juce::Colour (0xffff8a80).withAlpha (0.3f) : Theme::coral().withAlpha (0.35f));
        g.drawRoundedRectangle (n.reduced (0.5f), 10.0f, 1.0f);
        g.setColour (bad ? juce::Colour (0xffff8a80) : Theme::coral());
        g.fillEllipse (n.getX() + 16.0f, n.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::ui (13.5f, true));
        g.drawFittedText (noticeText(), noticeArea.withTrimmedLeft (36).withTrimmedRight (noticeButton.isVisible() ? 170 : 12),
                          juce::Justification::centredLeft, 1, 0.9f);
    }

    if (! headerArea.isEmpty())
    {
        auto h = headerArea.toFloat();
        juce::String title, sub;
        switch (view)
        {
            case View::myPlugins: title = tr (Txt::navMyPlugins); sub = tr (Txt::myPluginsSub); break;
            case View::updates: title = tr (Txt::navUpdates); sub = tr (Txt::updatesSub); break;
            case View::discover: title = tr (Txt::navDiscover); sub = tr (Txt::discoverSub); break;
            case View::settings: title = tr (Txt::settings); sub = tr (Txt::settingsSub); break;
            case View::detail: break;
        }
        g.setColour (Theme::text());
        g.setFont (ConnectFonts::heading (27.0f));
        g.drawText (title, h.removeFromTop (44.0f).withTrimmedTop (8.0f), juce::Justification::bottomLeft);
        g.setColour (Theme::dim());
        g.setFont (ConnectFonts::ui (14.0f));
        g.drawText (sub, h.removeFromTop (24.0f).withTrimmedRight (60.0f), juce::Justification::centredLeft, true);
    }
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    sidebar.setBounds (r.removeFromLeft (Sidebar::width));
    r = r.reduced (pagePadding, 0);
    r.removeFromTop (18);
    noticeArea = {};
    if (noticeText().isNotEmpty() && view != View::detail)
    {
        noticeArea = r.removeFromTop (noticeHeight - 8);
        r.removeFromTop (8);
        noticeButton.setBounds (noticeArea.withTrimmedLeft (noticeArea.getWidth() - 160).reduced (5));
    }
    headerArea = {};
    if (view != View::detail)
    {
        headerArea = r.removeFromTop (headerHeight - 18);
        refreshButton.setBounds (headerArea.getRight() - 40, headerArea.getY() + 16, 40, 40);
    }
    // the viewport spans the padding so the cards' shadows are not cut
    viewport.setBounds (r.expanded (pagePadding, 0).withTrimmedTop (2));
    layoutPage();
    welcome.setBounds (getLocalBounds());
}

void MainComponent::layoutPage()
{
    // the cards carry a margin for their shadow: grids start that much to the left
    const bool grid = view == View::myPlugins || view == View::updates || view == View::discover;
    const int inset = grid ? PluginCard::margin : 0;
    const int w = viewport.getWidth() - 2 * pagePadding - viewport.getScrollBarThickness() + 2 * inset;
    if (w <= 0)
        return;
    int h = 0;
    switch (view)
    {
        case View::myPlugins: h = myPage.layoutFor (w); break;
        case View::updates: h = updatesPage.layoutFor (w); break;
        case View::discover: h = discoverPage.layoutFor (w); break;
        case View::settings: h = settingsPage.layoutFor (w); break;
        case View::detail: h = detailPage.layoutFor (w); break;
    }
    juce::ignoreUnused (h);
    auto* page = currentPage();
    page->setTopLeftPosition (pagePadding - inset, 6);
    const int total = page->getBottom() + 24;
    holder.setSize (viewport.getWidth() - (total > viewport.getHeight() ? viewport.getScrollBarThickness() : 0), total);
}
} // namespace gkc
