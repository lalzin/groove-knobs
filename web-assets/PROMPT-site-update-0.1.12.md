# Prompt — lalzin.com : Groove Knobs 0.1.12 (révision de chaque plugin, French Filter en outil de montée)

> À coller tel quel dans une session Claude Code ouverte dans le repo du site (`lalzin/`).
> Suppose que la mise à jour 0.1.11 (`PROMPT-site-update-0.1.11.md`) est faite. Sinon, la faire d'abord.

## Ce qui change
1. **Toute la suite passe en 0.1.12** : chaque plugin a été revu (corrections, interface plus simple,
   nouveautés). Le détail, en français, est dans `../groove-knobs/CHANGELOG.md` (section 0.1.12) et en
   bilingue dans `../groove-knobs/.github/release-notes.md`.
2. **French Filter** devient aussi un outil de **montée (build-up)** : 6 nouveaux presets (Soft Build,
   Festival Build, Barber Pole, Noise Wash, Snare Roll, Drop Ready), 22 en tout. `plugins.json` : description,
   2e ligne de `features` et liste `presets` mises à jour.
3. **Visuels** : les fenêtres de presque tous les plugins ont changé (nouveaux boutons) ; tous les dossiers
   d'images de `web-assets/` ont été refaits.
4. Téléchargements Windows : la release GitHub `v0.1.12`.

## Tâches
### 1. Données et visuels
```bash
rsync -a --include='*/' --include='*.webp' --exclude='*' ../groove-knobs/web-assets/ public/images/plugins/
cp ../groove-knobs/web-assets/plugins.json lib/plugins.json
cp ../groove-knobs/web-assets/versions.json public/plugins/versions.json
for p in french-filter boogie-trio backwash pew-pew sing-it-back kick-lock slapper crackle head-spin ballroom daft-chunk; do
  [ -f ../groove-knobs/web-assets/$p/og.png ] && sips -s format jpeg -s formatOptions 82 ../groove-knobs/web-assets/$p/og.png --out public/images/plugins/$p/og-email.jpg
done
```

### 2. Pages
- `/plugins/french-filter` : ajouter un court paragraphe « **Montées et drops** » : tourne le knob vers la
  droite pendant une montée (ou automatise-le sur 8 à 32 mesures) — le filtre monte, le phaser semble monter
  sans fin (Barber Pole), le roulement accélère (Snare Roll), le souffle grandit (Noise Wash), les échos
  suivent le tempo, l'image s'élargit ; Drop Ready pousse tout à fond. À gauche, chaque preset redescend.
  Option **TAIL** : la réverb continue de sonner quand le knob revient au centre.
- Une ligne « Nouveau en 0.1.12 » sur chaque page plugin, reprise de `release-notes.md` (une phrase chacun).
- `/plugins/kick-lock` : préciser « mettre à jour Kick Lock et Kick Lock Send ensemble ».
- `/plugins/sing-it-back` : l'interface est maintenant en anglais (KEY, SCALE, VOICES, RESPONSE…) ; adapter
  les noms de réglages cités sur la page s'ils étaient en français.
- Les numéros de version affichés (0.1.11 → 0.1.12), partout où ils ne viennent pas de `plugins.json`.

### 3. R2 (bucket `groove-knobs`) — je téléverse moi-même
- Le script `../groove-knobs/dist/upload-r2-0.1.12.sh` (macOS depuis `dist/`, Windows depuis la release).

### 4. Vérifier
- `npm run build` ;
- `/plugins/french-filter` : 22 presets listés, le paragraphe montée, galerie, mobile ;
- `public/plugins/versions.json` en 0.1.12 partout.
