# VoixLab

**Modificateur de voix et soundboard pour Windows**, en C++ avec [JUCE](https://juce.com).
Ton micro passe par VoixLab, reçoit un effet, puis part dans un câble audio virtuel que tu choisis comme micro dans
Discord, Zoom, WhatsApp ou un jeu.

![Onglet Effets](docs/effets.png)

- **29 effets** : robot, démon, talkie-walkie, connexion qui lag, autotune, écureuil, voix 8-bit…
- **Mes voix** : garde tes réglages sous un nom, avec icône, couleur ou image, et partage-les en fichier `.voixlab`.
- **Couper sans douter** : micro, sons, silence général, ou micro coupé tant que tu tiens une touche.
- **Soundboard** : découpe, fondus, hauteur et vitesse, playlists, images, et des packs à envoyer à tes potes.
- **Pour jouer** : mini-fenêtre par-dessus le jeu et profils qui changent tout seuls selon l'appli.
- **Réduction de bruit** du micro par réseau de neurones (clavier, ventilateur, rue…).
- **Un seul `.exe`**, rien à installer à part un câble virtuel gratuit (ou celui que tu as déjà).

## Télécharger

Prends le dernier zip dans les [Releases](../../releases/latest), dézippe-le et lance `VoixLab.exe`.

Si Windows affiche « Windows a protégé votre ordinateur » (SmartScreen), clique sur *Informations complémentaires →
Exécuter quand même* : l'exe n'est pas signé par un éditeur, c'est tout.

**Tu as déjà une ancienne version ?** Ferme-la (clic droit sur l'icône près de l'horloge → Quitter), garde ton ancien
exe sous un autre nom, et mets le nouveau à la place. Tes voix, tes sons, tes touches et tes réglages sont repris. Une
copie datée de tes réglages d'avant est rangée dans `Documents\VoixLab\Sauvegardes`.
Pour revenir en arrière : voir [Dépannage](#dépannage).

## Première fois

1. Installe le câble virtuel gratuit **[VB-Audio Virtual Cable](https://vb-audio.com/Cable/)**, puis redémarre le PC.
   Tu as déjà Voicemeeter ou un autre câble ? Garde-le : voir [Quel câble ?](#quel-câble-)
2. Lance `VoixLab.exe`. L'**assistant** choisit avec toi le micro, le câble et le casque, puis te fait faire un essai
   que personne n'entend. Tu peux le rouvrir dans *Réglages → Assistant audio*.
3. Dans Discord : *Paramètres → Voix et vidéo → Périphérique d'entrée = CABLE Output*, puis **coupe** la suppression du
   bruit (Krisp / « Standard »), l'annulation d'écho et le contrôle automatique du gain. Sur une voix déjà transformée,
   ils la rendent métallique. Dans Zoom : micro = CABLE Output, et active *Son original*.

```
Micro → [volume, réduction de bruit] ─┬→ [effet de voix] → [limiteur] ─┬──────→ CABLE Input   (ce que les autres entendent)
                                      │                                └─ (avec effet) ─┐    ↑
                                      └──────────────────── (voix brute) ───────────────┼→ Casque   (« M'écouter »)
Soundboard ─────────────────────────────────────────────────────────────────────────────┴────┘   (sans passer par l'effet)
```

Sans câble virtuel, VoixLab laisse la sortie fermée : ta voix ne part jamais dans tes haut-parleurs.

## Quel câble ?

VoixLab sort dans un câble, et ton appli d'appel écoute l'autre bout. L'assistant, les réglages et le diagnostic te disent
toujours quel micro choisir.

| Ton câble | Sortie dans VoixLab | Micro dans l'appli d'appel |
|---|---|---|
| VB-CABLE | CABLE Input | CABLE Output |
| VB-CABLE A, B, C ou D, Hi-Fi Cable | CABLE-A Input… | CABLE-A Output… |
| Virtual Audio Cable | Line 1 | Line 1 |
| Voicemeeter | Voicemeeter Input, ou une autre de ses entrées | Voicemeeter Out B1. Garde Voicemeeter ouvert et allume B1 sous cette entrée |
| Un autre | Choisis-le, puis « Oui, c'est mon câble » : c'est retenu | Le micro du même pilote |

VoixLab prend VB-CABLE tout seul s'il est là, et ne remplace jamais un câble que tu as choisi.

## Les quatre commandes à connaître

Elles sont en haut de la fenêtre, dans la mini-fenêtre et près de l'horloge. *Raccourcis → Proposer F7 à F10* te propose
ces touches, ligne par ligne, et tu peux en choisir d'autres.

| Touche proposée | Commande | Ta voix | Les sons |
|---|---|---|---|
| F7 | **Arrêter les sons** | continue | s'arrêtent, même ceux encore en chargement |
| F8 | **Couper mon micro** | coupée | continuent |
| F9 | **Silence général** | coupée | coupés ; en sortant, rien ne repart tout seul |
| F10 | **Couper en maintenant** | coupée tant que tu tiens | continuent |

- Les coupures s'additionnent : relâcher F10 ne rallume pas un micro coupé avec F8.
- Ce que tu dis micro coupé ne ressort jamais, même avec un écho ou *Connexion qui lag*.
- Couper l'**effet** n'est pas couper le micro : ta voix naturelle continue.

## Effets

Chaque effet a quelques curseurs, un Volume, et un **Dosage** (mélange avec ta voix normale) quand il a un sens. Un
deuxième effet peut passer derrière le premier. Double-clic sur un curseur : valeur de départ.

| Catégorie | Effet | Curseurs |
|---|---|---|
| Mes effets | Naturel | Hauteur (±12 demi-tons), Timbre, Graves, Médiums, Aigus, Coupure du bruit, Voix égalisée, Consonnes |
| Mes effets | Zbeul light, Zbeul light (variante) | Saturation, Vitesse du hachage, Coupure du souffle |
| Mes effets | Talki (OBS) | Saturation, Grain, Coupure du souffle |
| Mes effets | Mon effet | Ta propre chaîne de briques (hauteur, égaliseur, écho, réverb, distorsion…) |
| Bugs | Micro cassé | Intensité, Coupures, Instabilité |
| Bugs | Connexion qui lag | Connexion, Durée des bugs, Style (répétitions ↔ robot), Retard, Retard variable |
| Bugs | Cassette usée | Usure, Souffle |
| Radio & appareils | Talkie-walkie | Qualité, Saturation, Grésillement |
| Radio & appareils | Téléphone | Époque, Réseau |
| Radio & appareils | Radio de cosmonaute | Qualité, Bips, Grésillement |
| Radio & appareils | Mégaphone | Puissance, Nasillard |
| Radio & appareils | Annonce de gare | Hall, Qualité, Carillon |
| Lieux | Sous l'eau | Profondeur, Ondulation, Écho |
| Lieux | Écho & réverb | Lieu (salle de bain ↔ cathédrale), Échos |
| Lieux | Dans une boîte | Taille, Étouffement |
| Personnages | Robot | Métal, Fréquence |
| Personnages | Démon | Profondeur, Rage, Caverne |
| Personnages | Alien | Étrangeté, Vitesse |
| Personnages | Ange | Lumière, Espace |
| Personnages | Armée de clones | Nombre de clones (2 à 8), Écart |
| Personnages | Voix tremblante | Âge, Tremblement |
| Personnages | Chuchotement | Souffle, Clarté |
| Personnages | Écureuil | Taille, Énergie |
| Hauteur & musique | Aiguë / Grave | Hauteur (±12 demi-tons), Timbre, Consonnes |
| Hauteur & musique | Homme ↔ Femme | Voix, Timbre, Consonnes |
| Hauteur & musique | Autotune | Correction, Tonalité, Gamme, Son studio |
| Hauteur & musique | Vocodeur électro | Note, Accord, Brillance |
| Hauteur & musique | Voix 8-bit | Rétro, Notes, Arpège |

- **Naturel** laisse ta voix strictement identique tant que tu ne touches à rien. *Points de départ* propose trois
  réglages sobres à ajuster : Grave naturel, Voix plus claire, Radio posée.
- **Consonnes** : *Nettes* garde tes s, ch, t et f tels que tu les dis, même quand la hauteur change. *Douces* donne le son
  d'avant la 2.7. Une voix enregistrée avant cette version reste sur *Douces* et sonne exactement pareil.
- **Garder cette voix** l'ajoute à *Mes voix*. Le menu ⋯ permet de la renommer, de changer son icône, sa couleur ou son
  image, et de l'exporter en `.voixlab`. Pour importer : bouton *Importer*, ou glisse le fichier dans la fenêtre.
- **Mon effet** construit une chaîne brique par brique, ou importe les filtres d'une collection de scènes OBS.
- **Tester ma voix** et **Comparer** : une phrase, enregistrée une seule fois, rejouée dans ton casque avec une voix, ou
  avec deux voix et l'original. L'appel n'entend rien pendant l'essai, et rien n'est gardé sur le disque.
- Les effets qui changent la hauteur ou le timbre ajoutent environ 33 ms de délai. Le délai total estimé est en bas de la
  fenêtre.

## Soundboard

![Onglet Soundboard](docs/soundboard.png)

- **Clic sur une carte = sélection.** ▶ joue le son dans l'appel. 🎧 le joue **dans ton casque seulement**, même pendant un
  silence général. Un deuxième clic arrête.
- **Ajouter des sons** : glisse des fichiers, un dossier ou une vidéo. Formats : mp3, wav, ogg, flac, aiff, et avec les
  décodeurs de Windows m4a, aac, wma, opus, mp4, mov, webm. 10 minutes au plus par son. Les fichiers vivent dans
  `Documents\VoixLab\Sons` ; ceux que tu y déposes toi-même apparaissent tout seuls.
- **Régler un son** (panneau de droite) : volume jusqu'à 300 %, boucle, touche, image, et *Modifier* pour la découpe
  précise, les fondus, la hauteur et la vitesse. **Hauteur et vitesse séparées** : ralentir n'aggrave plus le son. Le
  fichier d'origine n'est jamais modifié.
- **Playlists** : à la suite ou au hasard, avec répétition, pause et piste suivante, au clavier aussi.
- **Packs** `.voixpack` : les sons que tu coches, avec leurs réglages et leurs images, dans un seul fichier à envoyer.
  Rien d'autre ne part avec. À l'arrivée, on voit ce qu'il contient avant d'importer, et un fichier piégé ou abîmé est
  refusé.
- **Recherche** (*Ctrl + F*) : elle pardonne les fautes de frappe, les accents et l'ordre des mots. *Entrée* joue le
  meilleur résultat.
- **Enregistrer ma voix** : ta voix avec l'effet devient un son (30 s au plus), rangé dans *Mes enregistrements*.
- Un son déplacé ou renommé hors de VoixLab garde sa touche et ses réglages : clic droit → *Localiser le fichier*.

## Raccourcis

![Onglet Raccourcis](docs/raccourcis.png)

- Au **clavier** ou avec les **boutons de la souris**, même quand VoixLab est en arrière-plan, et même si d'autres touches
  sont enfoncées (Z pour avancer, Maj pour courir…).
- **Une touche ou plusieurs ensemble**, avec ou sans Ctrl, Maj, Alt.
- Touche déjà prise : VoixLab propose **Remplacer**, **Garder les deux** ou **Annuler**.
- Pendant que tu écris dans VoixLab, seules les commandes de coupure restent actives.
- Échap annule la saisie, Retour arrière efface le raccourci.
- *Réserver mes touches à VoixLab* (menu ⋯) : la touche d'un raccourci n'arrive plus dans le jeu. Désactivé par défaut.

## Apparence

*Réglages → Apparence* : couleur d'accent, petites ou grandes cartes, échelle, animations réduites. Un texte coupé se lit en
entier en passant la souris dessus.

## Pendant un jeu

![Mode compact et mini-fenêtre](docs/compact.png)

- **Mini-fenêtre** : l'état du micro et les commandes, par-dessus ton jeu. Elle ne prend jamais le clavier ni la place du
  jeu. Elle peut laisser passer les clics, se verrouiller, ou ne s'afficher que quelques secondes après une action. Elle se
  voit en fenêtré et en plein écran sans bordure ; en plein écran exclusif, Windows la cache, mais les sons et les touches
  marchent toujours.
- **Mode compact** : toute la fenêtre en 520 × 300.
- **Profils** : voix, volumes, favoris, mini-fenêtre, et si tu veux apparence et touches. Un profil peut s'activer quand une
  appli passe devant, puis te rendre tes réglages. VoixLab regarde seulement le nom du programme au premier plan. Un
  changement de profil ne rallume jamais ton micro et ne lance aucun son.

## Audio et diagnostic

- **Performance**, **Équilibré** ou **Studio** (*Réglages → Audio*) : du délai le plus court à la plus grande stabilité, plus
  un réglage à la main.
- **Réduction de bruit** : retire le clavier, le ventilateur, la rue et le souffle *avant* l'effet. Elle garde toutes les
  voix (quelqu'un qui parle à côté s'entend) et prend souvent un chuchotement pour du souffle. Elle ajoute 30 ms et demande
  environ 10 % d'un cœur du processeur. Coupée, elle ne touche pas au son.
- **M'écouter** et **Mixeur casque** : ce que *toi* tu entends, sans rien changer pour les autres. Ta voix et les sons ont
  chacun leur volume, et une protection évite les surprises trop fortes.
- **Diagnostic** : le trajet du son du micro à l'appel, avec le bon bouton quand ça coince. *Copier le diagnostic* donne un
  texte à envoyer pour demander de l'aide, sans nom d'appareil, de voix, de son ni de dossier.

## Sauvegardes et mises à jour

- **Sauvegardes** (*Réglages → Sauvegardes*) : réglages seuls, ou complète avec les sons. La copie est relue en entier avant
  d'être déclarée bonne. Restaurer montre ce qui diffère et te laisse choisir ligne par ligne ; ce qui n'existe qu'ici n'est
  jamais supprimé, une copie de sécurité est faite avant, et tu peux revenir en arrière. Garde ces fichiers pour toi : ils
  contiennent les noms de tes sons et de tes appareils.
- **Mises à jour** (*Réglages → Mises à jour*) : VoixLab lit la page publique des Releases quand tu le demandes, ou une fois
  par jour si tu l'actives. Rien n'est envoyé. Le fichier téléchargé est comparé à l'empreinte publiée, puis rangé dans
  Téléchargements.

## Vérifier en cinq minutes, sans appeler personne

Ferme Discord et les autres applis d'appel. Ouvre l'**Enregistreur vocal** de Windows et choisis *CABLE Output* comme micro :
il enregistre exactement ce que les autres entendraient. Mets ton casque, prépare une musique et un son court dans la
soundboard, puis lance l'enregistrement.

| Quand | Ce que tu fais | Ce que tu dois entendre en réécoutant |
|---|---|---|
| 0 à 1 min | *Connexion qui lag* avec du Retard. Lance la musique, F8, parle, lance le son court | La musique et le son continuent. Ta phrase n'y est pas |
| 1 à 2 min | F7, puis relance un gros son et refais F7 dès que « Chargement » s'affiche | Rien ne repart |
| 2 à 3 min | F9, essaie ▶ sur un son, puis 🎧 sur ce son, et encore F9 | Rien dans l'enregistrement, le 🎧 seulement dans ton casque. Le micro est toujours coupé par F8 |
| 3 à 4 min | F8 pour rouvrir. Tiens F10 et dis « phrase privée », relâche et dis « phrase publique » | Seulement « phrase publique », avec l'effet |
| 4 à 5 min | F8, change de profil, passe en mode compact, ouvre *Réglages → Diagnostic* | Le micro reste coupé partout. *Copier le diagnostic* ne montre aucun nom |

## Où sont mes fichiers ?

| Quoi | Où |
|---|---|
| Sons | `Documents\VoixLab\Sons` |
| Sauvegardes | `Documents\VoixLab\Sauvegardes` |
| Réglages, voix, profils, images des sons | `%APPDATA%\VoixLab` |

## Dépannage

- **Quelque chose ne marche pas** : ouvre *Réglages → Diagnostic*, il montre où ça coince.
- **Voix métallique chez les autres** : dans Discord, coupe la suppression du bruit, l'annulation d'écho et le gain
  automatique. Dans Windows (*Paramètres → Son → propriétés du périphérique*), mets CABLE Input et CABLE Output sur la même
  fréquence (48000 Hz conseillé). Si *Tester ma voix* est propre, le problème vient de l'appli d'appel.
- **Ça craque** : passe en mode *Studio*. **Trop de délai** : passe en *Performance*.
- **Impossible d'ouvrir le micro ou la sortie** : une autre appli le garde peut-être pour elle seule. `mmsys.cpl` →
  Propriétés → Avancé → décoche « Autoriser les applications à prendre le contrôle exclusif ».
- **Raccourcis ignorés dans un jeu** : si le jeu tourne en administrateur, lance aussi VoixLab en administrateur.
- **Micro ou casque débranché** : VoixLab dit lequel manque et reprend tout seul quand il revient. Il ne bascule jamais sur
  les haut-parleurs.
- **Revenir à l'ancienne version** : ferme VoixLab et relance ton ancien exe. La 2.1 relit les mêmes réglages. Pour
  retrouver exactement ceux d'avant, copie `Documents\VoixLab\Sauvegardes\Avant VoixLab … .settings` à la place de
  `%APPDATA%\VoixLab\VoixLab.settings` (VoixLab fermé).

## Compiler soi-même

Avec Visual Studio 2022 (charge « Développement Desktop en C++ ») et CMake, lance `build.bat`, ou :

```
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

JUCE 7.0.12 est téléchargé automatiquement, puis corrigé par deux petits scripts du dossier `cmake/` (micro WASAPI en entrée
seule ; affichage figé quand la carte graphique n'annonce pas les rafraîchissements). L'exe :
`build\VoixLab_artefacts\Release\VoixLab.exe`.

Les essais automatiques sont dans `tests/` : ils n'ouvrent ni micro, ni sortie, ni réseau. Voir [TESTS.md](TESTS.md) pour
les lancer, et [docs/PUBLIER.md](docs/PUBLIER.md) pour publier une version.

## Organisation du code

```
Source/
  Main.cpp                 fenêtre, zone de notification, démarrage par étapes, rechargement, auto-vérification
  MainComponent.*          pages, raccourcis → commandes, ce qu'un profil peut régler
  Actions.h                la liste des commandes (une seule logique pour clic, touche, menu et mini-fenêtre)
  AppContext.h             ce que les pages partagent
  AudioSetup.*             modes audio, réglage automatique du micro, ouverture sans surprise
  Background.h             petits travaux hors du fil de l'interface, attendus à la fermeture
  Backup.*                 sauvegardes : écrire, vérifier, comparer, restaurer, revenir en arrière
  Cables.*                 câbles virtuels : reconnaître celui de chacun, et le micro qui va avec
  Deck.*                   soundboard : lecture, playlists, historique, réglages et images de chaque son
  Hotkeys.*                raccourcis globaux (clavier et souris)
  Packs.*                  packs de sons .voixpack
  Presets.*                « Mes voix »
  Profiles.*               profils et changement automatique selon l'appli
  Settings.h               réglages persistants
  SystemIntegration.*      démarrage avec Windows, appli au premier plan
  Trial.*                  essai privé (Tester ma voix, Comparer)
  Updates.*                nouvelles versions : recherche, téléchargement, signature, remplacement de l'exe
  audio/                   moteur : effets, coupures (CallGate), réduction de bruit, sons, ponts entre appareils
  ui/                      thème, pictogrammes, dialogues et pages
tests/                     essais automatiques
ThirdParty/dpdfnet/        poids du réseau DPDFNet-2 (licence Apache 2.0)
```

**Ajouter un effet** : une classe dans `audio/EffectsExtra.cpp` qui hérite de `Effect` (curseurs dans le constructeur,
traitement dans `processWet`), à ajouter dans `createExtraEffects()` et à ranger dans une catégorie dans
`createAllEffects()`. La carte et les curseurs se génèrent tout seuls ; son icône se dessine dans `ui/Icons.cpp`.

## Auteur et licence

Créé par **picsou-maxeur**. Historique : [CHANGELOG.md](CHANGELOG.md).

VoixLab utilise [JUCE 7](https://juce.com) (GPLv3) et, pour la réduction de bruit, le modèle
[DPDFNet-2](https://github.com/ceva-ip/DPDFNet) de Ceva (Rika, Sapir et Gus ; licence Apache 2.0, voir
`ThirdParty/dpdfnet/LICENSE`).

JUCE 7 étant sous GPLv3, le projet est distribué sous **GPLv3** (voir [LICENSE](LICENSE)). Tu peux le modifier et le
redistribuer, à condition de garder la même licence et de publier ton code source.
