# Groove Knobs Connect

Petite appli macOS / Windows qui montre les plugins Groove Knobs installés, installe ceux qui manquent, applique les mises à jour, désinstalle, et affiche les notes de version. Interface en français ou en anglais (langue du système, modifiable dans Réglages).

## Fonctionnement

- **Catalogue** : `GET /api/connect/catalog?lang=fr|en` sur `https://www.lalzin.com` (à remplacer par la variable `GK_CONNECT_BASE`, par ex. un serveur de test local). Le dernier catalogue reçu est gardé pour le mode hors ligne ; sans aucun catalogue, une liste intégrée sert de secours.
- **Détection** :
  - macOS : `CFBundleShortVersionString` des `.vst3` / `.component` dans `/Library/Audio/Plug-Ins` et `~/Library/Audio/Plug-Ins` (copies en double signalées) ;
  - Windows : `%CommonProgramFiles%\VST3`, champ `Version` de `moduleinfo.json`, sinon ressource de version du binaire.
- **E-mail vérifié une seule fois** (pas de compte, pas de déconnexion) : au premier lancement, une carte d'accueil (mascottes, e-mail, case newsletter décochée par défaut, ligne de confidentialité) envoie un code à 6 chiffres (`/api/connect/login`, qui rend un défi signé) puis le valide (`/api/connect/verify` avec e-mail, code, défi, langue, newsletter). Le jeton reçu (2 ans, il ne contient qu'une empreinte de l'adresse) et l'adresse affichée dans Réglages sont rangés dans `Groove Knobs/Connect.settings` (Application Support sur Mac, AppData sur Windows ; `GK_CONNECT_SETTINGS` pour un autre fichier). « Plus tard » laisse parcourir la liste ; installer redemande l'adresse. Réglages → « Changer d'adresse e-mail » refait la vérification.
- **Installer / mettre à jour** : `/api/connect/download` avec `Authorization: Bearer`, redirection suivie (le jeton ne part qu'à l'API ; l'URL R2 présignée dure 5 min). 401 → l'adresse est redemandée puis l'installation reprend ; 403 (jeton bloqué) et 429 (limites : 5 par plugin et par jour, 30 par heure) → message clair. Progression + annulation, vérification « xar! » (.pkg) / « MZ » (.exe) / « PK » (zip).
  - **macOS, sans installateur** quand c'est possible (voir plus bas) : rien à valider, pas de mot de passe.
  - Sinon l'installateur : SHA-256 comparé au manifeste signé, puis ouverture par le système (jamais sudo) ; sous **Windows**, l'installateur Inno Setup tourne **sans fenêtre** (`/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-`) : **seule l'invite de contrôle de compte (UAC) reste**, faute de certificat de signature de code. Connect regarde ensuite le disque toutes les 2 s pendant 10 min et au retour de la fenêtre ; quand la nouvelle version est là, il envoie l'événement.
- **Désinstaller** : après confirmation ; macOS : mise à la corbeille (sinon le dossier est montré) ; Windows : désinstalleur du plugin ou suppression, avec explication en cas d'échec.
- **Événements** (`/api/connect/event`) : `install_installed`, `update_installed`, `uninstalled`. Ils ne contiennent que le slug, les versions, l'OS et le type — ni jeton, ni identifiant d'installation, ni e-mail ; le site n'en garde que des compteurs par jour.
- **Bandeau** quand une version plus récente de Connect est annoncée par le catalogue.

## Mises à jour transparentes (macOS)

Code : `Source/Transparent.{h,cpp}` (logique testée), `Source/MacSystem.{h,mm}` (Security.framework, NSWorkspace, osascript).

1. **Manifeste signé** : le catalogue porte `"manifest": { "format": "gk-connect-manifest 1", "alg": "RSASSA-PKCS1-v1_5-SHA256", "text", "signature" }`. `text` (lignes LF) :
   ```
   gk-connect-manifest 1
   <slug> <version> <macos|windows> <installer|bundles> <sha256 hex minuscule> <taille, 0 = inconnue>
   ```
   La signature (base64) porte sur les octets exacts de `text` : RSASSA-PKCS1-v1_5 avec SHA-256 (`openssl dgst -sha256 -sign`, `crypto.sign('sha256', …)` de Node). L'app la vérifie avec la clé publique de `Source/ManifestKey.h` (RSA ≥ 2048 bits ; `juce::BigInteger::exponentModulo` + `juce::SHA256`, rien d'autre) ; une ligne mal formée invalide tout. Sans manifeste valide : installateurs seulement.
2. **Choix du chemin** pour un plugin : macOS, ligne `bundles` du manifeste à la version du catalogue, **aucune copie dans `/Library`**, pas de repli demandé → `…/download?…&format=bundles` rend `<Nom>-<version>-macOS-bundles.zip`.
3. **Installation** (fil de fond) : taille + SHA-256 contre le manifeste → `/usr/bin/ditto -x -k` dans `~/Library/Audio/Plug-Ins/.gkconnect-staging/stage…` (même volume, dossier que les hôtes ne parcourent pas) → pour chaque `<bundle>.vst3` / `.component` du plugin : `SecStaticCodeCheckValidity` (`kSecCSCheckAllArchitectures | kSecCSStrictValidate | kSecCSCheckNestedCode`) avec l'exigence `anchor apple generic and certificate leaf[subject.OU] = "J7424X5CN3"` (`macsys::teamId`), puis version de l'`Info.plist` = version signée → retrait de `com.apple.quarantine` → **échange** dans `~/Library/Audio/Plug-Ins/{VST3,Components}` : ancien bundle renommé `<nom>.gkc-old`, nouveau renommé à sa place, anciens à la Corbeille ; **toute erreur annule tout** (nouveaux rendus au dossier de travail, anciens remis en place). Le dossier de travail est toujours supprimé. Cache AU rafraîchi (`killall AudioComponentRegistrar`, comme le postinstall des pkg).
4. **Après** : relecture des versions, événement `update_installed` / `install_installed` comme avant ; si un DAW tourne (Ableton Live, Logic Pro, Bitwig, REAPER, FL Studio, Cubase, Studio One, par identifiant ou nom d'appli), le message ajoute « Redémarre ton DAW pour charger la nouvelle version » (rien n'est bloqué).
5. **Repli** : si une étape échoue (zip invalide, empreinte, signature, version, échange), rien n'a changé sur le disque et une fenêtre propose **« Installer avec l'installateur »** (le .pkg, pour cette fois).
6. **Copies dans `/Library`** (anciens pkg) : tant qu'un bundle Groove Knobs y est, ses mises à jour passent par le .pkg (sinon doublon dans `~/Library`). Une bande propose **« Déplacer mes plugins dans mon dossier (mot de passe demandé une seule fois) »** : après confirmation, `osascript -e 'do shell script "…" with prompt "…" with administrator privileges'` exécute **seulement** `/bin/mv -n '<bundle>' '<dossier perso>' && /usr/sbin/chown -R <uid>:<gid> '<cible>'` pour les bundles détectés : sources directement dans `/Library/Audio/Plug-Ins/{VST3,Components}`, cibles dans `~/Library/Audio/Plug-Ins/{VST3,Components}` (ou la Corbeille si une copie perso existe déjà), noms limités à `[A-Za-z0-9 ._-]`, chemins entre apostrophes, chaîne AppleScript échappée (`tx::migrationCommand`, testé). Aucun texte saisi par l'utilisateur. « Plus tard » : redemandé au prochain lancement.

Clé : `scripts/make_connect_manifest_key.sh` (dépôt racine) crée la clé privée RSA 3072 (`~/.config/groove-knobs/connect_manifest_key.pem`, à mettre dans `CONNECT_MANIFEST_KEY` côté site) et écrit le module dans `ManifestKey.h`. Tant que ce fichier est vide (CMake avertit), l'app est en mode développement : pas de mise à jour transparente, pas de contrôle d'empreinte des installateurs ; `GK_CONNECT_MANIFEST_PUBKEY` (module en hexadécimal) fournit alors une clé de test. **Une release doit embarquer la clé.**

Windows : l'empreinte du `.exe` est contrôlée avant de le lancer ; une app qui embarque la clé refuse un `.exe` sans ligne `installer` signée.

## Mise à jour de Connect elle-même (0.1.1)

Le catalogue annonce `connect.version`. Plus récente que l'app : une bande « Mettre à jour ». Si le manifeste signé porte `connect <version> <macos|windows> installer <sha256> <taille>` pour cette version, l'app télécharge `/api/connect/app?os=…` (même classe `Download`, vérification « xar! » / « MZ »), contrôle taille et SHA-256, ouvre l'installateur (Installer.app ou l'assistant Inno Setup, pas en silencieux) puis se ferme. Sinon, ou après une erreur, le bouton ouvre la page de Connect. Côté site, l'admin calcule l'empreinte à l'envoi de l'installateur (onglet Connect) et la garde avec sa version.

## Emplacement installé

- macOS : `/Applications/Groove Knobs Connect.app` (ou `~/Applications/…` quand le pkg de la suite est installé « pour moi seulement », son défaut désormais)
- Windows : `%ProgramFiles%\Groove Knobs\Groove Knobs Connect\Groove Knobs Connect.exe`

`Source/ConnectLocation.h` (header seul, juce_core) donne ces chemins, le schéma d'URL et la page de secours `https://www.lalzin.com/plugins/connect`, pour que les plugins puissent ouvrir Connect.

## Ouvrir Connect sur un plugin

- `gkconnect://plugin/<slug>` (déclaré dans l'Info.plist sur Mac, dans le registre par l'installeur Windows) ; `gkconnect://` ouvre simplement l'appli.
- `--plugin <slug>` en ligne de commande. Sur Mac, `open -a "Groove Knobs Connect" --args --plugin kick-lock` perd ses arguments si l'appli tourne déjà : les plugins doivent utiliser l'URL.
- Une seule instance : un second lancement ramène la fenêtre au premier plan et ouvre le plugin demandé.

## Build

Dossier de build séparé, dépendances partagées :

```sh
D="/Users/alan/Documents/Claude project/groove-knobs/.deps"
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
  -DFETCHCONTENT_SOURCE_DIR_JUCE="$D/juce-src" -DFETCHCONTENT_SOURCE_DIR_CATCH2="$D/catch2-src" \
  -DFETCHCONTENT_SOURCE_DIR_SIGNALSMITH-LINEAR="$D/signalsmith-linear-src" \
  -DFETCHCONTENT_SOURCE_DIR_SIGNALSMITH-STRETCH="$D/signalsmith-stretch-src"
ninja -C build GrooveKnobsConnect connect_tests
./build/apps/connect/connect_tests_artefacts/Release/connect_tests
```

Options utiles de l'appli :
- `--demo` : catalogue factice, aucun réseau, aucun changement sur le disque ;
- `--screenshot <dossier> [--lang fr|en]` : écrit `main`, `updates`, `detail`, `installing`, `welcome`, `welcome-code` en @2x puis quitte.

## Images et polices

- Images : `scripts/prepare_connect_assets.sh` convertit les WebP de `web-assets/` (icônes, mascottes, visuels, bannière, icône de la suite) en PNG dans `assets/`, embarqués par `juce_add_binary_data`. Une image absente est remplacée par une tuile colorée avec l'initiale. L'icône de la suite est aussi celle de l'appli.
- Polices : Lilita One (déjà dans groove_core) pour la marque et les grands titres, police système ailleurs. Tout passe par `ConnectFonts` (`Source/Theme.h`) : pour Bricolage Grotesque / Hanken Grotesk (OFL), ajouter les fichiers à `assets/` et changer ces fonctions.

## Signature et installeurs

- macOS : `scripts/make_connect_installer_mac.sh` (signature Developer ID + runtime durci, pkg vers `/Applications`, notarisation si le profil existe ; `UNSIGNED=1` pour un essai local). Le pkg de la suite (`make_suite_installer_mac.sh`) l'inclut comme composant coché par défaut.
- Plugins : `make_installer_mac.sh` produit aussi `dist/<Nom>-<version>-macOS-bundles.zip` (VST3 + AU déjà notarisés et agrafés, `ditto -c -k`, vérifiés après `ditto -x -k` avec l'exigence Team ID) et les `.sha256` du zip et du pkg ; `make_installer_win.ps1` écrit le `.sha256` de chaque `.exe`. Les pkg des plugins et de la suite s'installent par défaut **pour l'utilisateur seul** (`PKG_DOMAIN=home` : `~/Library/Audio/Plug-Ins`, `~/Applications`, pas de mot de passe) ; `PKG_DOMAIN=system` ou `both` pour l'ancien comportement ou le choix.
- Windows : `installer/windows/GrooveKnobsConnect.iss`, construit par `scripts/make_installer_win.ps1 -Plugin Connect` (ou `All`) ; l'installeur de la suite (`GrooveKnobsSuite.iss`) l'inclut aussi et déclare `gkconnect` dans `HKLM\Software\Classes`.
