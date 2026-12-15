#pragma once

#include "Api.h"
#include "AppSettings.h"
#include "ConnectViews.h"
#include "Transparent.h"

namespace gkc
{
/** The main window's content and the app's logic: catalog, detection,
    install / update / uninstall, the one-time e-mail verification, events. The pages
    (ConnectViews.h) draw the state and call back through Controller. */
class MainComponent final : public juce::Component, public Controller, private juce::Timer
{
public:
    enum class Shot
    {
        none,
        grid,
        updates,
        detail,
        installing,
        welcome,
        welcomeCode
    };

    struct Options
    {
        /** Fake catalog and installed versions, no network, no disk changes. */
        bool demo = false;
        /** Demo only: a fixed state for a screenshot. */
        Shot shot = Shot::none;
        /** "fr" / "en" to force the language (screenshots), else the setting. */
        juce::String language;
    };

    explicit MainComponent (Options options);
    ~MainComponent() override;

    /** Opens a plug-in's page and highlights it (now, or once the catalog
        is there): "--plugin <slug>", gkconnect://plugin/<slug>. */
    void focusPlugin (const juce::String& slug);
    /** The window came to the front: the user may have finished an
        installer, look at the disk again. */
    void windowActivated();

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int defaultWidth = 1080, defaultHeight = 700;

    // Controller
    const std::vector<std::unique_ptr<RowState>>& rowStates() const override { return states; }
    Os system() const override { return os; }
    bool emailVerified() const override;
    juce::String verifiedEmail() const override;
    juce::String languageSetting() const override { return settings.language(); }
    int updateCount() const override;
    double animationTime() const override;
    void navigate (View v) override;
    void openDetail (const juce::String& slug) override;
    void primaryAction (const juce::String& slug) override;
    void cancelDownload (const juce::String& slug) override;
    void showRowMenu (const juce::String& slug, juce::Component* target) override;
    void confirmUninstall (const juce::String& slug) override;
    void openPage (const juce::String& slug) override;
    void revealFiles (const juce::String& slug) override;
    void updateAll() override;
    void requestEmail() override { showWelcome(); }
    void setLanguageSetting (const juce::String& setting) override;

private:
    struct Watch
    {
        juce::String slug, from;
        bool uninstall = false;
        juce::uint32 deadline = 0;
    };

    void timerCallback() override;

    // catalog and disk
    void loadCatalog (const Catalog& c);
    void fetchCatalog();
    void detectAll();
    void detectRow (RowState& st);
    void applyFocus();
    void refreshAll();
    void layoutPage();
    void retranslate();
    RowState* stateFor (const juce::String& slug);
    juce::Component* currentPage();

    // actions
    void startInstall (const juce::String& slug);
    void onDownloadFinished (const juce::String& slug, const Download::Result& result);
    void startNextInQueue();
    void uninstall (const juce::String& slug);

    // transparent updates (macOS) and checksums (see Transparent.h)
    /** The zip of bundles can be used: signed manifest entry for this
        version, no copy in /Library, no forced installer. */
    bool canInstallTransparently (const RowState& st) const;
    /** The installer matches its signed SHA-256 (required on Windows once a
        key is embedded: no Authenticode signature there yet). */
    bool installerMatchesManifest (const juce::String& slug, const juce::File& file) const;
    void installDownloadedBundles (const juce::String& slug, const juce::File& zip, const juce::String& from);
    void onBundlesInstalled (const juce::String& slug, const juce::String& from, const tx::InstallResult& r);
    void offerInstallerFallback (const juce::String& slug, const juce::String& reason);
    // one-time move of /Library copies to ~/Library
    juce::Array<juce::File> systemBundles() const;
    bool migrationOffered() const;
    void confirmMigration();
    void runMigration();
    void pollWatches();
    void sendEvent (const juce::String& slug, const juce::String& from, const juce::String& to, const juce::String& kind);

    // Connect updating itself: its installer, checked against the signed
    // manifest ("connect <version> <os> installer ..."), then Connect quits
    bool connectNewer() const;
    void startSelfUpdate();
    void onSelfDownloadFinished (const Download::Result& result);
    void openConnectPage() const;

    // one-time e-mail verification
    void showWelcome (const juce::String& error = {});
    void sendCode (const juce::String& email);
    void verifyCode (const juce::String& email, const juce::String& code, bool newsletter);

    /** Runs `work` on the pool, `done` on the message thread if we still exist. */
    void runAsync (std::function<HttpResult()> work, std::function<void (const HttpResult&)> done);

    /** What the notice strip says (empty = hidden). */
    juce::String noticeText() const;

    Options options;
    AppSettings settings;
    Os os = currentOs();
    Catalog catalog;
    bool liveCatalog = false, offline = false, loading = true, catalogFailed = false;
    juce::String catalogError, pendingFocus, pendingActionSlug;
    /** The signed challenge from /login, sent back with the code. */
    juce::String challenge;

    std::vector<std::unique_ptr<RowState>> states;
    View view = View::myPlugins, lastGridView = View::myPlugins;

    Sidebar sidebar { *this };
    GridPage myPage { *this, View::myPlugins }, updatesPage { *this, View::updates }, discoverPage { *this, View::discover };
    DetailPage detailPage { *this };
    SettingsPage settingsPage { *this };
    juce::Viewport viewport;
    juce::Component holder; // the viewport's content: the current page, inset
    IconButton refreshButton { icons::refresh() };
    ActionButton noticeButton { {}, ActionButton::Style::secondary };
    WelcomeOverlay welcome;
    juce::Rectangle<int> headerArea, noticeArea;
    juce::SharedResourcePointer<juce::TooltipWindow> tooltips;

    std::unique_ptr<Download> download;
    juce::String downloadSlug;
    /** The download of Connect's own installer (self-update), and its last error. */
    std::unique_ptr<Download> selfDownload;
    juce::String selfError;
    bool downloadIsBundles = false;
    tx::RsaPublicKey manifestKey;
    /** The catalog's manifest, only when its signature is valid. */
    std::optional<tx::Manifest> manifest;
    /** Plug-ins whose next install uses the installer (after a failed transparent one). */
    juce::StringArray forceInstaller;
    bool migrating = false, migrationDismissed = false;
    juce::StringArray queue;
    std::vector<Watch> watches;
    std::map<juce::String, juce::String> demoInstalled;
    int tick = 0;

    juce::ThreadPool pool { 2 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
} // namespace gkc
