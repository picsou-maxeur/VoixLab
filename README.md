# VoixLab

**Modificateur de voix et soundboard pour Windows**, en C++ avec [JUCE](https://juce.com).
Ton micro passe par VoixLab, reçoit un effet, puis part dans un câble audio virtuel que tu
choisis comme micro dans Discord, Zoom, WhatsApp, un jeu…

![Onglet Effets](docs/effets.png)

- **29 effets** : robot, démon, talkie-walkie, connexion qui lag, autotune, écureuil, voix 8-bit…
- **Mes voix** : enregistre tes réglages sous un nom, avec icône, couleur ou image perso, et partage-les en fichier `.voixlab`.
- **Mon effet** : construis ton propre effet brique par brique, ou importe tes filtres OBS.
- **Soundboard** avec recherche floue, sous-dossiers et volume égalisé.
- **Raccourcis clavier globaux** (même en jeu), avec un clavier AZERTY visuel.
- Aucune installation : un seul `.exe`.

## Télécharger

Prends le dernier zip dans les [Releases](../../releases/latest), dézippe-le et lance `VoixLab.exe`.

Si Windows affiche « Windows a protégé votre ordinateur » (SmartScreen), clique sur
*Informations complémentaires → Exécuter quand même* : l'exe n'est pas signé.

## Installation

```
Micro ─┬→ [effet de voix] → [limiteur] ─┬──pont──→ CABLE Input  (ce que les autres entendent)
       │                                └─ (avec effet) ─┐       ↑
       └──────────────────── (voix brute) ───────────────┼→ Casque (optionnel, « M'écouter »)
Soundboard ──────────────────────────────────────────────┴───────┘ (les sons ne passent pas par l'effet)
```

1. Installe le câble virtuel gratuit **[VB-Audio Virtual Cable](https://vb-audio.com/Cable/)**, puis redémarre le PC.
2. Lance `VoixLab.exe`.
3. Onglet **Réglages** : Micro = ton vrai micro, Sortie = **CABLE Input**
   (choisi automatiquement au premier lancement s'il existe).
4. Dans Discord : *Voix et vidéo → Micro = CABLE Output*, puis **coupe** la suppression du
   bruit (Krisp / « Standard »), l'**annulation d'écho** et le **contrôle automatique du gain** :
   sur une voix qui passe déjà par VoixLab, ils la rendent métallique, « robot ».
   Dans Zoom (appli PC) : micro = CABLE Output, active le *Son original*.
5. Windows (Paramètres → Son → propriétés de chaque périphérique → Avancé) : mets **CABLE Input**
   et **CABLE Output** sur la **même fréquence** (48000 Hz conseillé), et coupe les
   « améliorations audio » de ton micro.

## Fonctionnalités

**29 effets** rangés par catégorie (chacun avec quelques curseurs simples + Volume, et Dosage quand il a un sens) :

| Catégorie | Effet | Curseurs |
|---|---|---|
| Mes effets | Naturel | Hauteur (±12 demi-tons), Timbre, Graves, Médiums, Aigus, Coupure du bruit, Voix égalisée |
| Mes effets | Zbeul light | Saturation, Vitesse du hachage, Coupure du souffle |
| Mes effets | Zbeul light (variante) | Saturation, Vitesse du hachage, Coupure du souffle |
| Mes effets | Talki (OBS) | Saturation, Grain, Coupure du souffle |
| Mes effets | Mon effet | Ta propre chaîne de briques (hauteur, égaliseur, écho, réverb, distorsion…) |
| Bugs | Micro cassé | Intensité, Coupures, Instabilité |
| Bugs | Connexion qui lag | Connexion, Durée des bugs, Style (répétitions ↔ robot), Retard, Retard variable |
| Bugs | Cassette usée | Usure, Souffle |
| Radio & appareils | Talkie-walkie | Qualité, Saturation, Grésillement (« kshhh » en fin de phrase) |
| Radio & appareils | Téléphone | Époque (années 50 ↔ portable pourri), Réseau |
| Radio & appareils | Radio de cosmonaute | Qualité, Bips (début / fin de phrase), Grésillement |
| Radio & appareils | Mégaphone | Puissance, Nasillard |
| Radio & appareils | Annonce de gare | Hall, Qualité, Carillon (« ding-dong » en début de phrase) |
| Lieux | Sous l'eau | Profondeur, Ondulation, Écho |
| Lieux | Écho & réverb | Lieu (salle de bain ↔ cathédrale), Échos (montagne) |
| Lieux | Dans une boîte | Taille, Étouffement |
| Personnages | Robot | Métal, Fréquence (la note du robot) |
| Personnages | Démon | Profondeur, Rage, Caverne |
| Personnages | Alien | Étrangeté, Vitesse |
| Personnages | Ange | Lumière, Espace |
| Personnages | Armée de clones | Nombre de clones (2 à 8), Écart |
| Personnages | Voix tremblante | Âge, Tremblement |
| Personnages | Chuchotement | Souffle, Clarté |
| Personnages | Écureuil | Taille, Énergie (intonation exagérée) |
| Hauteur & musique | Aiguë / Grave | Hauteur (−12 à +12 demi-tons), Timbre |
| Hauteur & musique | Homme ↔ Femme | Voix, Timbre (hauteur + formants, moteur source-filtre) |
| Hauteur & musique | Autotune | Correction (naturelle ↔ robot), Tonalité, Gamme, Son studio |
| Hauteur & musique | Vocodeur électro | Note, Accord, Brillance |
| Hauteur & musique | Voix 8-bit | Rétro, Notes, Arpège |

- **Naturel** : ta voix exactement comme ton micro tant que tu ne touches à rien (le son
  ressort identique, sans latence). Chaque réglage ne s'active que si tu le bouges :
  hauteur et timbre (sans effet « chipmunk »), égaliseur graves / médiums / aigus,
  coupure du bruit de fond, « Voix égalisée » (volume plus homogène, même niveau global).
- **Autotune** : à fond (« Robot »), chaque note est parfaitement plate, comme le hard-tune
  des rappeurs ; vers la gauche, correction plus douce. Les consonnes (s, ch, t…) passent sans
  traitement. « Son studio » ajoute compression, présence et brillance (voix « produite »).
  Pour chanter sur un son, mets la Tonalité et la Gamme du morceau ; pour parler, laisse
  Chromatique.
- **Mes effets** : recréation native des chaînes de filtres OBS (Gain → EQ 3 bandes →
  Krush → Gain), avec les valeurs exactes lues dans la collection de scènes OBS.
  Au milieu, chaque curseur = exactement le réglage OBS. Le volume automatique est
  désactivé pour ces effets (même niveau, même saturation qu'OBS).
- **Dosage** : mélange ta voix normale et l'effet (à 37 %, l'effet est plus léger). Il n'existe
  que sur les effets qui gardent ta voix à la même hauteur et au même moment (téléphone,
  radio, saturation…). Sur ceux qui changent la hauteur ou décalent la voix (autotune,
  Homme ↔ Femme, Aiguë / Grave, Démon, Alien, Vocodeur, Sous l'eau, Cassette, Lag,
  Chuchotement, Voix tremblante, Naturel), il donnerait deux voix superposées : il est donc
  retiré et l'effet tourne à 100 % (leurs propres curseurs règlent l'intensité).
- **Listes déroulantes** (micros, sorties, casque, 2e effet, ajout de raccourci) : elles
  s'ouvrent en liste défilante avec barre visible et nombre d'éléments ; quand la liste est
  longue, tape directement pour chercher. Seules les sorties activées et branchées dans
  Windows apparaissent (« Actualiser la liste » après avoir branché un casque).
- **Combiner deux effets** : « Combiner avec un 2e effet » (ex. Démon + Talkie-walkie).
- **Mes voix** : tes réglages enregistrés sous un nom, avec raccourci clavier (menu ⋯ : renommer, icône / couleur / image, partager en fichier `.voixlab`).
- **Mon effet** : construis ton propre effet avec des briques ou importe les filtres de ta collection de scènes OBS.
- Volume automatique : chaque effet garde à peu près le volume de ta voix.
- Changement d'effet sans clic (l'effet démarre en silence 45 ms, puis fondu de 40 ms).
- Double-clic sur un curseur = valeur par défaut. Bouton « Réinitialiser » par effet.
- Les effets qui changent la hauteur ou le timbre (Autotune, Homme ↔ Femme, Aiguë / Grave,
  Démon, Alien, Ange, Armée de clones, Voix tremblante, Chuchotement, et la hauteur / le timbre
  du Naturel) ajoutent ~32 ms de latence (moteur d'analyse / reconstruction de la voix).

**Onglet Raccourcis** : un clavier AZERTY dessiné montre les touches déjà prises, colorées
selon ce qu'elles font (sons, effets, général). Survole une touche pour voir ses actions,
clique dessus pour filtrer la liste. En dessous, la liste de tous les raccourcis pour les
modifier ou les supprimer, et « Ajouter un raccourci pour… » pour n'importe quelle action.

**Raccourcis clavier globaux** (marchent même quand l'appli est en arrière-plan) :
- **une touche ou plusieurs ensemble** (ex. `A + Z`, `Num 1 + Num 2`), avec ou sans
  Ctrl / Maj / Alt : appuie sur les touches puis relâche pour valider ;
- si la combinaison est déjà utilisée, VoixLab demande : **Remplacer**, **Garder les deux**
  (ils se déclencheront ensemble) ou **Annuler**. Il prévient aussi quand deux raccourcis
  se chevauchent (ex. `A` seul et `A + Z` : `A` se déclenche au début du combo) ;
- un raccourci par effet (rappuyer sur celui de l'effet actif = voix normale) ;
- activer / couper l'effet, M'écouter on/off, Stop tous les sons ;
- **maintenir pour activer** : l'effet n'est actif que tant que tu gardes la touche enfoncée ;
- un raccourci par son de la soundboard.
- Échap annule la saisie, Retour arrière efface le raccourci.
- Option (Réglages) **Bloquer les touches dans les autres applis** : la touche d'un raccourci
  qui se déclenche n'arrive plus dans le jeu ou Discord. Désactivée par défaut.

**Soundboard** : dépose tes fichiers (.mp3, .wav, .ogg, .flac, .aiff — max 6 min) dans
`Documents\VoixLab\Sons`. Par son : volume (**jusqu'à 300 %**), lecture en boucle,
raccourci. Volume général (jusqu'à 300 %), *Stop tout*, et option pour entendre les sons
dans ton casque.

- **Volume égalisé** (activé par défaut) : chaque son est analysé au chargement et ramené
  à un niveau standard, pour que tous les sons aient à peu près le même volume.
- Au-delà de 100 %, un son déjà fort sature : la saturation est adoucie (pas de « crac »
  numérique), dans le micro comme dans ton casque.

- **Sous-dossiers = catégories** : `Sons\Memes`, `Sons\Memes\FR`, `Sons\Musiques`…
  apparaissent dans la colonne *Dossiers* (avec le nombre de sons). Un dossier affiche
  aussi le contenu de ses sous-dossiers.
- **Les nouveaux fichiers apparaissent tout seuls** (vérification toutes les ~3 s).
- **Recherche floue** : tape même un nom approximatif. Elle tolère les fautes de frappe
  (« aplaudisement », « airhron »), les accents et majuscules, les mots dans le désordre
  (« pet bruit »), le début des mots (« applau »), l'écriture « à l'oreille »
  (« fé ta fète ») et les lettres en vrac dans l'ordre (« brdpt » → Bruit de pet).
  Le nom du dossier compte aussi. *Entrée* joue le meilleur résultat, *Échap* efface.
  Les raccourcis globaux sont mis en pause pendant que tu écris dans la recherche.
- Les sons sont chargés en arrière-plan (les plus courts d'abord, jusqu'à ~1 Go en
  mémoire) : l'appli démarre vite même avec beaucoup de sons.

**M'écouter** : entends ta voix dans le casque, avec l'effet ou sans. Le bouton
« table de mixage » à droite de la pastille M'écouter ouvre les réglages rapides
(aussi dans Réglages) :
- **Ma voix** et **Sons de la soundboard** : deux volumes séparés (0 à 200 %),
  pratique si ton micro ou un son est réglé trop fort ;
- **Volume général de l'écoute** ;
- **Protection des oreilles** (activée par défaut) : les passages trop forts sont
  baissés automatiquement (jusqu'à −18 dB) et rien ne dépasse le **Volume max**
  (−6 dB par défaut). Ça ne fait jamais monter un son trop faible.

Ces réglages ne changent **que ce que tu entends** : les autres reçoivent toujours le
même son. Pour égaliser ce qu'ils entendent, active « Volume égalisé » dans la Soundboard.

Tous les réglages sont sauvegardés dans `%APPDATA%\VoixLab\VoixLab.settings`.


![Onglet Raccourcis](docs/raccourcis.png)

## Dépannage

- **« Impossible d'ouvrir le micro / la sortie »** : le périphérique est peut-être pris en
  mode exclusif par une autre appli (`mmsys.cpl` → Propriétés → Avancé → décoche
  « Autoriser les applications à prendre le contrôle exclusif »), ou essaie le pilote
  *DirectSound* dans Réglages. (Depuis la v1.8.1, le micro et CABLE n'ont plus besoin
  d'avoir la même fréquence.)
- **Voix métallique / « robot » chez les autres** : dans Discord, coupe la suppression du
  bruit, l'annulation d'écho et le gain automatique ; dans Windows, mets CABLE Input et
  CABLE Output sur la même fréquence (48000 Hz). Écoute-toi avec « Tester ma voix » : si
  c'est propre là, le problème vient de l'appli d'appel.
- **Raccourcis ignorés dans un jeu** : si le jeu tourne en administrateur, lance aussi
  VoixLab en administrateur (limitation de Windows).
- **Latence** : baisse la taille du tampon de la sortie dans Réglages (si ça craque, remonte-la).
- **Micro / casque débranché** : VoixLab affiche lequel manque et reprend tout seul quand
  il revient (rien à relancer). Il ne bascule jamais sur les haut-parleurs du PC.


## Compiler soi-même

Avec Visual Studio 2022 (charge « Développement Desktop en C++ ») et CMake :

```
build.bat
```

ou :

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

JUCE 7.0.12 est téléchargé automatiquement, puis corrigé par `cmake/PatchJuceWasapi.cmake`
(micro WASAPI en entrée seule). L'exe : `build\VoixLab_artefacts\Release\VoixLab.exe`.


## Organisation du code

```
Source/
  Main.cpp                 fenêtre de l'appli, démarrage par étapes
  ui/Splash.*              écran de chargement + journal des temps de démarrage
  MainComponent.*          en-tête, onglets, raccourcis -> actions, sauvegarde
  AppContext.h             références partagées entre les pages
  Settings.h               réglages persistants
  Presets.*                « Mes voix » : enregistrer / appliquer / modifier / supprimer, brouillon, export
  audio/CustomChain.*      « Mon effet » : briques, chaîne échangée sans verrou, import des filtres OBS
  ui/ChainEditor.*         éditeur de la chaîne de briques
  Hotkeys.*                raccourcis globaux (hook clavier Windows)
  audio/
    DSP.h                  briques DSP (biquad, retard, pitch shifter, enveloppe…)
    DSPAdvanced.h          détection de hauteur (YIN), PSOLA + formants, vocodeur, oscillateurs
    FFT.h                  FFT réelle (sans allocation, utilisable sur le fil audio)
    VoiceResynth.*         moteur v1.9 : analyse (hauteur YIN, timbre CheapTrick, souffle par bandes)
                           puis reconstruction (impulsions à phase minimale + souffle), plusieurs voix
    Effects.*              classe de base Effect (curseurs, dosage, volume auto) + les premiers effets
    EffectsExtra.cpp       la plupart des effets (dont Connexion qui lag, Écureuil, Voix 8-bit)
    ObsEffects.cpp         « Mes effets » : chaînes OBS recréées (moteur façon Krush, EQ OBS)
    EffectHelpers.h        utilitaires pour déclarer les curseurs (continus ou à crans)
    VoiceEngine.*          effet sélectionné, fondu entre effets, on/off
    Soundboard.*           lecture multi-voix + bibliothèque (sous-dossiers, chargement en arrière-plan)
    SoundSearch.h          recherche floue (fautes de frappe, phonétique, sous-séquences…)
    MonitorBridge.h        ponts entre périphériques (micro -> CABLE, -> casque) : dérive d'horloge,
                           rééchantillonnage, marge adaptative
    AudioEngine.*          3 périphériques (micro, CABLE, casque), surveillance, mixage, vu-mètres, test de voix
    UiSounds.*             sons de l'interface (synthétisés) + sortie à part, jamais vers CABLE
  ui/
    Theme.h                couleurs, panneaux, lueurs + LookAndFeel sombre animé
    Anim.*                 animations basées sur le temps (un seul minuteur, arrêté au repos)
    Icons.*                icônes vectorielles maison (effets + interface)
    Widgets.*              curseurs, boutons pilule, onglets, filtres, recherche, cartes, touches
    EffectsPage.*          onglet Effets
    SoundboardPage.*       onglet Soundboard
    HotkeysPage.*          onglet Raccourcis (clavier AZERTY visuel + liste)
    SettingsPage.*         onglet Réglages
```

**Ajouter un effet** : créer une classe dans `EffectsExtra.cpp` qui hérite de `Effect`
(liste de curseurs dans le constructeur, traitement dans `processWet`), l'ajouter dans
`createExtraEffects()`, et lui donner une catégorie dans `createAllEffects()` (Effects.cpp).
L'interface (carte, filtre et curseurs) se génère toute seule. Pour son icône, ajouter un
dessin dans `icons::forEffect()` (ui/Icons.cpp), dans un carré de 24 × 24.


## Historique des versions

Voir [CHANGELOG.md](CHANGELOG.md).

## Auteur et licence

Créé par **Henri**.

VoixLab utilise JUCE 7 sous licence GPLv3 : le projet est donc distribué sous
**GPLv3** (voir [LICENSE](LICENSE)). Tu peux le modifier et le redistribuer, à condition de
garder la même licence et de publier ton code source.
