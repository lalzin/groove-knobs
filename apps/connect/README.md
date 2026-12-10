# Groove Knobs Connect

Petite appli macOS / Windows qui montre les plugins Groove Knobs installés, installe ceux qui manquent, applique les mises à jour, désinstalle, et affiche les notes de version. Interface en français ou en anglais (langue du système, modifiable dans Réglages).

## Fonctionnement

- **Catalogue** : `GET /api/connect/catalog?lang=fr|en` sur `https://www.lalzin.com` (à remplacer par la variable `GK_CONNECT_BASE`, par ex. un serveur de test local). Le dernier catalogue reçu est gardé pour le mode hors ligne ; sans aucun catalogue, une liste intégrée sert de secours.
- **Détection** :
  - macOS : `CFBundleShortVersionString` des `.vst3` / `.component` dans `/Library/Audio/Plug-Ins` et `~/Library/Audio/Plug-Ins` (copies en double signalées) ;
  - Windows : `%CommonProgramFiles%\VST3`, champ `Version` de `moduleinfo.json`, sinon ressource de version du binaire.
- **E-mail vérifié une seule fois** (pas de compte, pas de déconnexion) : au premier lancement, une carte d'accueil (mascottes, e-mail, case newsletter décochée par défaut, ligne de confidentialité) envoie un code à 6 chiffres (`/api/connect/login`, qui rend un défi signé) puis le valide (`/api/connect/verify` avec e-mail, code, défi, langue, newsletter). Le jeton reçu (2 ans, il ne contient qu'une empreinte de l'adresse) et l'adresse affichée dans Réglages sont rangés dans `Groove Knobs/Connect.settings` (Application Support sur Mac, AppData sur Windows ; `GK_CONNECT_SETTINGS` pour un autre fichier). « Plus tard » laisse parcourir la liste ; installer redemande l'adresse. Réglages → « Changer d'adresse e-mail » refait la vérification.
- **Installer / mettre à jour** : `/api/connect/download` avec `Authorization: Bearer`, redirection suivie (le jeton ne part qu'à l'API ; l'URL R2 présignée dure 5 min). 401 → l'adresse est redemandée puis l'installation reprend ; 403 (jeton bloqué) et 429 (limites : 5 par plugin et par jour, 30 par heure) → message clair. Progression + annulation, vérification « xar! » (.pkg) / « MZ » (.exe), ouverture de l'installeur par le système (jamais sudo). Connect regarde ensuite le disque toutes les 2 s pendant 10 min et au retour de la fenêtre ; quand la nouvelle version est là, il envoie l'événement.
- **Désinstaller** : après confirmation ; macOS : mise à la corbeille (sinon le dossier est montré) ; Windows : désinstalleur du plugin ou suppression, avec explication en cas d'échec.
- **Événements** (`/api/connect/event`) : `install_installed`, `update_installed`, `uninstalled`. Ils ne contiennent que le slug, les versions, l'OS et le type — ni jeton, ni identifiant d'installation, ni e-mail ; le site n'en garde que des compteurs par jour.
- **Bandeau** quand une version plus récente de Connect est annoncée par le catalogue.

## Emplacement installé

- macOS : `/Applications/Groove Knobs Connect.app`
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
- Windows : `installer/windows/GrooveKnobsConnect.iss`, construit par `scripts/make_installer_win.ps1 -Plugin Connect` (ou `All`) ; l'installeur de la suite (`GrooveKnobsSuite.iss`) l'inclut aussi et déclare `gkconnect` dans `HKLM\Software\Classes`.
