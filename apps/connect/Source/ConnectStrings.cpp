// Generated table: keep every literal ASCII (\x UTF-8 escapes).
#include "ConnectStrings.h"

namespace gkc
{
namespace
{
    std::atomic<int> currentLang { (int) Lang::en };

    struct Entry
    {
        const char* fr;
        const char* en;
    };

    const Entry table[] = {
        { "Non install\xc3\xa9", "Not installed" }, // notInstalled
        { "\xc3\x80 jour", "Up to date" }, // upToDate
        { "Mise \xc3\xa0 jour dispo", "Update available" }, // updateAvailable
        { "Non disponible sur cet OS", "Not available on this OS" }, // unavailable
        { "Installer", "Install" }, // install
        { "Mettre \xc3\xa0 jour", "Update" }, // update
        { "D\xc3\xa9sinstaller", "Uninstall" }, // uninstall
        { "Tout mettre \xc3\xa0 jour", "Update all" }, // updateAll
        { "Actualiser", "Refresh" }, // refresh
        { "R\xc3\xa9glages", "Settings" }, // settings
        { "Install\xc3\xa9", "Installed" }, // installedCol
        { "Derni\xc3\xa8re", "Latest" }, // latestCol
        { "\xc3\x89tat", "Status" }, // statusCol
        { "Nouveaut\xc3\xa9s", "What's new" }, // changelog
        { "Masquer", "Hide" }, // hideChangelog
        { "Pas encore de notes de version.", "No release notes yet." }, // noChangelog
        { "V\xc3\xa9rifier mon e-mail", "Verify my e-mail" }, // verifyEmail
        { "Pour installer et mettre \xc3\xa0 jour les plugins, v\xc3\xa9rifie ton e-mail une seule fois : tu re\xc3\xa7ois un code \xc3\xa0 6 chiffres. Pas de compte, pas de mot de passe.", "To install and update the plug-ins, verify your e-mail once: you get a 6-digit code. No account, no password." }, // welcomeText
        { "Ton e-mail", "Your e-mail" }, // emailLabel
        { "Recevoir le code", "Send me a code" }, // sendCode
        { "Code re\xc3\xa7u par e-mail", "Code from the e-mail" }, // codeLabel
        { "Valider", "Verify" }, // verify
        { "Plus tard", "Later" }, // later
        { "Changer d'e-mail", "Change e-mail" }, // changeEmail
        { "Code envoy\xc3\xa9 \xc3\xa0 %s. Regarde aussi dans les ind\xc3\xa9sirables.", "Code sent to %s. Check your spam folder too." }, // codeSent
        { "Cette adresse e-mail ne semble pas valide.", "This e-mail address does not look valid." }, // badEmail
        { "Le code fait 6 chiffres.", "The code has 6 digits." }, // badCode
        { "Code incorrect ou expir\xc3\xa9.", "Wrong or expired code." }, // wrongCode
        { "Trop de demandes : r\xc3\xa9" "essaie dans quelques minutes.", "Too many requests: try again in a few minutes." }, // quota
        { "Impossible de joindre lalzin.com. V\xc3\xa9rifie ta connexion.", "Cannot reach lalzin.com. Check your connection." }, // netError
        { "Le serveur a r\xc3\xa9pondu une erreur (%s). R\xc3\xa9" "essaie plus tard.", "The server answered with an error (%s). Try again later." }, // serverError
        { "Hors ligne : seules les versions install\xc3\xa9" "es sont affich\xc3\xa9" "es.", "Offline: only the installed versions are shown." }, // offline
        { "V\xc3\xa9rifi\xc3\xa9" "e : %s", "Verified: %s" }, // verifiedAs
        { "V\xc3\xa9rifie ton e-mail une seule fois pour installer et mettre \xc3\xa0 jour les plugins.", "Verify your e-mail once to install and update the plug-ins." }, // needEmail
        { "T\xc3\xa9l\xc3\xa9" "chargement\xe2\x80\xa6 %s", "Downloading\xe2\x80\xa6 %s" }, // downloading
        { "Annuler", "Cancel" }, // cancel
        { "Termine l'installation dans l'installateur\xe2\x80\xa6", "Finish in the installer\xe2\x80\xa6" }, // waitingInstaller
        { "%s est install\xc3\xa9 (%s).", "%s is installed (%s)." }, // installedOk
        { "%s est \xc3\xa0 jour (%s).", "%s is up to date (%s)." }, // updatedOk
        { "Le fichier t\xc3\xa9l\xc3\xa9" "charg\xc3\xa9 est invalide. R\xc3\xa9" "essaie plus tard.", "The downloaded file is invalid. Try again later." }, // badFile
        { "Impossible d'ouvrir l'installateur. Il est ici : %s", "Could not open the installer. It is here: %s" }, // openFailed
        { "V\xc3\xa9rifie \xc3\xa0 nouveau ton e-mail pour continuer.", "Please verify your e-mail again to continue." }, // sessionExpired
        { "D\xc3\xa9sinstaller %s ?", "Uninstall %s?" }, // confirmUninstallTitle
        { "Les fichiers du plug-in (VST3, Audio Unit, application) vont \xc3\xa0 la corbeille. Tes projets ne sont pas modifi\xc3\xa9s.", "The plug-in's files (VST3, Audio Unit, app) go to the Trash. Your projects are not changed." }, // confirmUninstallMac
        { "Le plug-in est retir\xc3\xa9 du dossier VST3 (et son application). Tes projets ne sont pas modifi\xc3\xa9s.", "The plug-in is removed from the VST3 folder (with its app). Your projects are not changed." }, // confirmUninstallWin
        { "Certains fichiers sont dans /Library et demandent les droits administrateur. Ouvre le dossier et mets-les \xc3\xa0 la corbeille depuis le Finder.", "Some files are in /Library and need administrator rights. Open the folder and move them to the Trash in the Finder." }, // uninstallFailedMac
        { "Windows refuse la suppression sans droits administrateur. D\xc3\xa9sinstalle depuis Param\xc3\xa8tres > Applications, ou supprime le dossier \xc3\xa0 la main.", "Windows refuses the deletion without administrator rights. Uninstall from Settings > Apps, or delete the folder by hand." }, // uninstallFailedWin
        { "Le programme de d\xc3\xa9sinstallation de %s est ouvert.", "The uninstaller of %s is open." }, // uninstallerOpened
        { "%s est d\xc3\xa9sinstall\xc3\xa9.", "%s is uninstalled." }, // uninstalledOk
        { "Afficher le dossier", "Show the folder" }, // showFolder
        { "Plusieurs copies trouv\xc3\xa9" "es (le logiciel peut charger l'ancienne)", "Several copies found (your DAW may load the old one)" }, // duplicates
        { "Une nouvelle version de Groove Knobs Connect (%s) est disponible.", "A new version of Groove Knobs Connect (%s) is available." }, // newConnect
        { "T\xc3\xa9l\xc3\xa9" "charger", "Download" }, // download
        { "Langue", "Language" }, // language
        { "Automatique (syst\xc3\xa8me)", "Automatic (system)" }, // langAuto
        { "Fermer", "Close" }, // close
        { "Voir la page du plug-in", "Open the plug-in's page" }, // openPage
        { "Afficher dans le Finder", "Show in Finder" }, // revealMac
        { "Afficher dans l'Explorateur", "Show in Explorer" }, // revealWin
        { "Chargement du catalogue\xe2\x80\xa6", "Loading the catalog\xe2\x80\xa6" }, // loading
        { "Tout est \xc3\xa0 jour.", "Everything is up to date." }, // allUpToDate
        { "%s mises \xc3\xa0 jour disponibles", "%s updates available" }, // updatesCount
        { "1 mise \xc3\xa0 jour disponible", "1 update available" }, // updatesOne
        { "Une installation est d\xc3\xa9j\xc3\xa0 en cours.", "An installation is already running." }, // busy
        { "OK", "OK" }, // ok
        { "version", "version" }, // version
        { "Rien de nouveau sur le disque apr\xc3\xa8s 10 minutes : clique sur Actualiser une fois l'installation finie.", "Nothing new on disk after 10 minutes: click Refresh once the installation is done." }, // installerTimeout
        { "Connect envoie des statistiques anonymes (installations, mises \xc3\xa0 jour), sans ton e-mail.", "Connect sends anonymous statistics (installs, updates), without your e-mail." }, // anonymousStats
        { "Plus", "More" }, // more
        { "Mes plugins", "My plug-ins" }, // navMyPlugins
        { "Mises \xc3\xa0 jour", "Updates" }, // navUpdates
        { "D\xc3\xa9" "couvrir", "Discover" }, // navDiscover
        { "Les plugins Groove Knobs install\xc3\xa9s sur cet ordinateur.", "The Groove Knobs plug-ins installed on this computer." }, // myPluginsSub
        { "Les nouvelles versions de tes plugins.", "New versions of your plug-ins." }, // updatesSub
        { "Les plugins de la suite que tu n'as pas encore. Gratuits, un knob chacun.", "The suite's plug-ins you don't have yet. Free, one knob each." }, // discoverSub
        { "Langue, e-mail et confidentialit\xc3\xa9.", "Language, e-mail and privacy." }, // settingsSub
        { "D\xc3\xa9tails", "Details" }, // details
        { "Retour", "Back" }, // back
        { "Dans l'installateur\xe2\x80\xa6", "In the installer\xe2\x80\xa6" }, // inInstaller
        { "Aucun plugin install\xc3\xa9 pour l'instant", "No plug-in installed yet" }, // emptyMyTitle
        { "Onze plugins gratuits pour la funky house et la disco, un knob chacun.", "Eleven free plug-ins for funky house and disco, one knob each." }, // emptyMyText
        { "Tout est \xc3\xa0 jour", "Everything is up to date" }, // emptyUpdatesTitle
        { "Tes plugins sont \xc3\xa0 la derni\xc3\xa8re version. Reviens quand une nouveaut\xc3\xa9 sort !", "Your plug-ins are on the latest version. Come back when something new is out!" }, // emptyUpdatesText
        { "Tu as toute la suite !", "You have the whole suite!" }, // emptyDiscoverTitle
        { "Tous les plugins Groove Knobs sont install\xc3\xa9s sur cet ordinateur.", "Every Groove Knobs plug-in is installed on this computer." }, // emptyDiscoverText
        { "Une mise \xc3\xa0 jour garde tes r\xc3\xa9glages et tes projets. Les notes de version sont dans chaque plugin.", "Updating keeps your settings and projects. The release notes are in each plug-in." }, // updatesBannerText
        { "Informations", "Information" }, // infoTitle
        { "Notes de version", "Release notes" }, // releaseNotes
        { "Version install\xc3\xa9" "e", "Installed version" }, // installedLabel
        { "Derni\xc3\xa8re version", "Latest version" }, // latestLabel
        { "Fichiers", "Files" }, // copiesLabel
        { "Syst\xc3\xa8mes", "Systems" }, // systemsLabel
        { "\xc3\x80 propos", "About" }, // about
        { "Nouveau", "New" }, // latestBadge
        { "Voir tout", "See all" }, // seeAll
        { "Ouvrir lalzin.com", "Open lalzin.com" }, // openSite
        { "Page web", "Web page" }, // webPage
        { "La suite compl\xc3\xa8te", "The whole suite" }, // promoTitle
        { "Onze plugins gratuits, un knob chacun.", "Eleven free plug-ins, one knob each." }, // promoText
        { "Bienvenue dans Connect", "Welcome to Connect" }, // welcomeTitle
        { "Groove Knobs Connect", "Groove Knobs Connect" }, // welcomeKicker
        { "Ton adresse sert uniquement \xc3\xa0 te pr\xc3\xa9venir des nouveaut\xc3\xa9s si tu le veux, et \xc3\xa0 prot\xc3\xa9ger les t\xc3\xa9l\xc3\xa9" "chargements.", "Your address is only used to tell you about new releases if you want, and to protect the downloads." }, // privacyLine
        { "Me pr\xc3\xa9venir par e-mail des nouveaux plugins", "E-mail me about new plug-ins" }, // newsletterOptIn
        { "Adresse e-mail", "E-mail address" }, // emailCardTitle
        { "Pas encore v\xc3\xa9rifi\xc3\xa9" "e : elle te sera demand\xc3\xa9" "e \xc3\xa0 la premi\xc3\xa8re installation.", "Not verified yet: you will be asked at the first install." }, // notVerified
        { "Changer d'adresse e-mail", "Change e-mail address" }, // changeEmailSetting
        { "Les t\xc3\xa9l\xc3\xa9" "chargements sont bloqu\xc3\xa9s pour cette adresse. \xc3\x89" "cris-nous depuis lalzin.com.", "Downloads are blocked for this address. Contact us on lalzin.com." }, // blockedMsg
        { "Limite de t\xc3\xa9l\xc3\xa9" "chargements atteinte : r\xc3\xa9" "essaie dans une heure (ou demain pour ce plugin).", "Download limit reached: try again in an hour (or tomorrow for this plug-in)." }, // downloadQuota
        { "1 mise \xc3\xa0 jour", "1 update" }, // sidebarUpdatesOne
        { "%s mises \xc3\xa0 jour", "%s updates" }, // sidebarUpdates
        { "Aucun plugin install\xc3\xa9", "No plug-in installed" }, // installedNone
        { "1 plugin install\xc3\xa9", "1 plug-in installed" }, // installedOne
        { "%s plugins install\xc3\xa9s", "%s plug-ins installed" }, // installedMany
        { "Ta suite", "Your suite" }, // statusLabel
        { "Installation\xe2\x80\xa6", "Installing\xe2\x80\xa6" }, // installingBundles
        { "Red\xc3\xa9marre ton DAW pour charger la nouvelle version (%s est ouvert).", "Restart your DAW to load the new version (%s is open)." }, // restartDaw
        { "La mise \xc3\xa0 jour directe de %s n'a pas abouti", "The direct update of %s did not go through" }, // transparentFailedTitle
        { "Rien n'a chang\xc3\xa9 sur le disque (%s). Tu peux utiliser l'installateur \xc3\xa0 la place.", "Nothing changed on disk (%s). You can use the installer instead." }, // transparentFailed
        { "Installer avec l'installateur", "Use the installer" }, // useInstaller
        { "D\xc3\xa9placer mes plugins dans mon dossier (mot de passe demand\xc3\xa9 une seule fois) : ensuite, plus d'installateur pour les mises \xc3\xa0 jour.", "Move my plug-ins to my folder (password asked once): then updates need no installer." }, // migrateNotice
        { "D\xc3\xa9placer", "Move" }, // move
        { "D\xc3\xa9placer les plugins Groove Knobs dans ton dossier ?", "Move the Groove Knobs plug-ins to your folder?" }, // migrateConfirmTitle
        { "%s bundles passent de /Library/Audio/Plug-Ins \xc3\xa0 ~/Library/Audio/Plug-Ins. macOS demande ton mot de passe une seule fois. Ferme ton DAW avant, puis relance son scan des plugins.", "%s bundles move from /Library/Audio/Plug-Ins to ~/Library/Audio/Plug-Ins. macOS asks for your password once. Quit your DAW first, then let it rescan its plug-ins." }, // migrateConfirm
        { "Groove Knobs Connect d\xc3\xa9place les plugins Groove Knobs de /Library vers ton dossier, pour les mettre \xc3\xa0 jour sans installateur.", "Groove Knobs Connect moves the Groove Knobs plug-ins from /Library to your folder, to update them without an installer." }, // migratePrompt
        { "Plugins d\xc3\xa9plac\xc3\xa9s dans ton dossier : les mises \xc3\xa0 jour se feront sans installateur.", "Plug-ins moved to your folder: updates will need no installer." }, // migrateDone
        { "Le d\xc3\xa9placement n'a pas abouti (%s).", "The move did not go through (%s)." }, // migrateFailed
        { "Le fichier t\xc3\xa9l\xc3\xa9" "charg\xc3\xa9 ne correspond pas \xc3\xa0 l'empreinte sign\xc3\xa9" "e : installation refus\xc3\xa9" "e.", "The downloaded file does not match the signed checksum: not installed." }, // badChecksum
        { "Installation en cours\xe2\x80\xa6 Windows demande seulement ton autorisation.", "Installing\xe2\x80\xa6 Windows only asks for your permission." }, // waitingSilent
        { "Mettre \xc3\xa0 jour", "Update" }, // updateConnect
        { "T\xc3\xa9l\xc3\xa9" "chargement de Groove Knobs Connect %s\xe2\x80\xa6 %s", "Downloading Groove Knobs Connect %s\xe2\x80\xa6 %s" }, // connectDownloading
        { "Mise \xc3\xa0 jour de Connect impossible : %s", "Connect could not update: %s" }, // connectUpdateFailed
    };
} // namespace

void setLanguage (const juce::String& setting)
{
    if (setting == "fr" || setting == "en")
    {
        currentLang = (int) (setting == "fr" ? Lang::fr : Lang::en);
        return;
    }
    const auto sys = juce::SystemStats::getDisplayLanguage().toLowerCase();
    currentLang = (int) (sys.startsWith ("fr") ? Lang::fr : Lang::en);
}

Lang language() { return (Lang) currentLang.load(); }

juce::String languageCode() { return language() == Lang::fr ? "fr" : "en"; }

juce::String tr (Txt id)
{
    const auto i = (size_t) id;
    if (i >= std::size (table))
        return {};
    return juce::String::fromUTF8 (language() == Lang::fr ? table[i].fr : table[i].en);
}

juce::String tr (Txt id, const juce::String& a, const juce::String& b)
{
    auto s = tr (id);
    const auto first = s.indexOf ("%s");
    if (first >= 0)
        s = s.replaceSection (first, 2, a);
    const auto second = s.indexOf (first + a.length(), "%s");
    if (second >= 0)
        s = s.replaceSection (second, 2, b);
    return s;
}
} // namespace gkc
