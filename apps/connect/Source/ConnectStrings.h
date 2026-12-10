#pragma once

// UI text, French and English (generated table in ConnectStrings.cpp: non-ASCII
// characters as \x UTF-8 escapes, see the repo rules in DECISIONS.md).

#include <juce_core/juce_core.h>

namespace gkc
{
enum class Lang
{
    fr,
    en
};

enum class Txt
{
    notInstalled,
    upToDate,
    updateAvailable,
    unavailable,
    install,
    update,
    uninstall,
    updateAll,
    refresh,
    settings,
    installedCol,
    latestCol,
    statusCol,
    changelog,
    hideChangelog,
    noChangelog,
    verifyEmail,
    welcomeText,
    emailLabel,
    sendCode,
    codeLabel,
    verify,
    later,
    changeEmail,
    codeSent,
    badEmail,
    badCode,
    wrongCode,
    quota,
    netError,
    serverError,
    offline,
    verifiedAs,
    needEmail,
    downloading,
    cancel,
    waitingInstaller,
    installedOk,
    updatedOk,
    badFile,
    openFailed,
    sessionExpired,
    confirmUninstallTitle,
    confirmUninstallMac,
    confirmUninstallWin,
    uninstallFailedMac,
    uninstallFailedWin,
    uninstallerOpened,
    uninstalledOk,
    showFolder,
    duplicates,
    newConnect,
    download,
    language,
    langAuto,
    close,
    openPage,
    revealMac,
    revealWin,
    loading,
    allUpToDate,
    updatesCount,
    updatesOne,
    busy,
    ok,
    version,
    installerTimeout,
    anonymousStats,
    more,
    navMyPlugins,
    navUpdates,
    navDiscover,
    myPluginsSub,
    updatesSub,
    discoverSub,
    settingsSub,
    details,
    back,
    inInstaller,
    emptyMyTitle,
    emptyMyText,
    emptyUpdatesTitle,
    emptyUpdatesText,
    emptyDiscoverTitle,
    emptyDiscoverText,
    updatesBannerText,
    infoTitle,
    releaseNotes,
    installedLabel,
    latestLabel,
    copiesLabel,
    systemsLabel,
    about,
    latestBadge,
    seeAll,
    openSite,
    webPage,
    promoTitle,
    promoText,
    welcomeTitle,
    welcomeKicker,
    privacyLine,
    newsletterOptIn,
    emailCardTitle,
    notVerified,
    changeEmailSetting,
    blockedMsg,
    downloadQuota,
    sidebarUpdatesOne,
    sidebarUpdates,
    installedNone,
    installedOne,
    installedMany,
    statusLabel,
};

/** The language of the UI: "fr", "en" or "auto" (the system's: French if
    the system language is French, else English). */
void setLanguage (const juce::String& setting);
Lang language();
/** "fr" / "en" (for the server's ?lang= and the e-mail verification). */
juce::String languageCode();

juce::String tr (Txt id);
/** tr(id) with each %s replaced by the next argument. */
juce::String tr (Txt id, const juce::String& a, const juce::String& b = {});
} // namespace gkc
