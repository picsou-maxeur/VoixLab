# Essais de VoixLab 2.8.0

Essais faits le 28 décembre 2026, avec un micro, un câble et un casque **simulés** : aucun vrai périphérique, aucun
compte Discord, aucun jeu. Les profils et les sons d'essai sont fabriqués pour l'occasion. Ce qui demande un vrai PC est
listé [à la fin](#ce-quil-reste-à-confirmer-sur-un-vrai-pc), avec la marche à suivre.

## Environnement

| | |
|---|---|
| Machine | Ubuntu 24.04, 2 cœurs virtuels (Xeon 2,6 GHz), écran virtuel de 1920 × 1140 |
| Son | PulseAudio avec trois appareils virtuels : « câble », « casque » et « micro ». Ce qui sort de chacun est enregistré |
| Exe livré | compilé avec MinGW-w64 (GCC 13), x64, et lancé sous Wine 9.0. Wine imite Windows : ce n'est **pas** un vrai Windows |
| Autres compilations | GCC 13.3 sous Linux ; CMake 3.28 depuis une copie propre des sources, dans un dossier avec espace et accent, pour Linux et pour Windows |

## Lancer les essais automatiques

Ils n'ouvrent ni micro, ni sortie, ni réseau, et travaillent dans un dossier temporaire.

```
cmake -B build -DVOIXLAB_TESTS=ON
cmake --build build --config Release
build\VoixLabTests_artefacts\Release\VoixLabTests.exe
```

Un seul groupe : ajoute son nom (`appel`, `moteur`, `sons`, `packs`, `profils`, `essai`, `sauvegardes`, `maj`). Le code de
retour est le nombre d'échecs.

| Où | Résultat |
|---|---|
| Linux | 283 vérifications réussies, 0 échec |
| Exe Windows, sous Wine | 283 réussies, 0 échec |
| Avec contrôle de la mémoire (AddressSanitizer + UBSan) | 283 réussies, 0 échec. Une seule remarque, dans le code zip de JUCE (décalage d'un nombre négatif), sans effet |
| Avec contrôle des fils d'exécution (ThreadSanitizer) | 281 réussies, 0 échec, aucun accès concurrent. Les deux dernières vérifications (choix du micro au premier lancement) ont été ajoutées après |
| Interface parcourue en entier avec contrôle de la mémoire (toutes les pages, dialogues, tailles, restauration, retour en arrière, fermeture) | aucune erreur |

## T01 à T34

« Auto » : essai automatique. « Exe » : l'exe Windows, sous Wine, avec la sortie du câble et du casque enregistrées. « Vue » :
contrôle à l'écran.

| | Statut | Ce qui a été observé | Preuve | Limite |
|---|---|---|---|---|
| T01 | réussi | Profil vierge, pas de câble : l'assistant s'ouvre, la sortie reste fermée, rien ne part nulle part | Vue, réglages relus | Vrai Windows à confirmer |
| T02 | réussi | Profil 2.1.0 de 57 réglages, trois lancements : seul le repère des nouveautés change. Relu ensuite par la 2.1.0 : 57 sur 57 identiques. Copie datée identique au fichier d'origine | Comparaison des fichiers, auto | |
| T03 | réussi | Effet coupé en pleine phrase : voix naturelle identique au bit près, sans trou, micro toujours ouvert | Auto `moteur`, exe | |
| T04 | réussi | F8 : la voix disparaît du câble, la musique garde exactement son niveau, même quand on parle fort | Auto `appel`, exe | |
| T05 | réussi | F8 puis F10 relâchée : micro toujours coupé | Auto, exe | |
| T06 | réussi | F8 pendant F10 : le dernier choix manuel tient | Auto, exe | |
| T07 | réussi | F9 par-dessus F8, puis F9 : micro toujours coupé, aucun son ne repart | Auto, exe | |
| T08 | réussi | Pendant F9 : ▶ refusé, câble exactement à zéro, 🎧 entendu au casque seulement | Auto, exe | |
| T09 | réussi | F7 arrête sons, boucles et écoute ; micro et effet inchangés | Auto, exe | |
| T10 | réussi | F7 pendant un chargement : aucun départ tardif, même après un nouveau parcours du dossier | Auto | |
| T11 | réussi | Redemandé après F7 : une seule lecture | Auto | |
| T12 | réussi | Neuf traitements, dont retard maximal, réverbération, deuxième effet et réduction de bruit : deux phrases privées différentes donnent la même sortie au bit près, y compris après la reprise | Auto | |
| T13 | réussi | Coupure la plus brève possible avec chacun des 29 effets : aucune fuite. Aucun claquement | Auto | |
| T14 | réussi | F10 tenue avec Z et répétitions, F8 pendant l'appui. F7 à F10 pendant qu'une autre appli est devant. Touche déjà prise : Remplacer, Garder les deux ou Annuler | Auto, exe, vue | Vrai jeu à confirmer |
| T15 | réussi | En tapant une recherche, seules les coupures passent. Pendant qu'on attribue une touche, aucune action | Auto | |
| T16 | réussi | Micro débranché puis rebranché, micro coupé : il revient coupé. Absent au lancement : attendu, jamais remplacé, repris même sur une autre prise | Auto | Vrais appareils à confirmer |
| T17 | réussi | Fermée près de l'horloge, la voix continue. Deuxième lancement : un seul programme, la même fenêtre, F8 ne bascule qu'une fois. Quittée puis relancée : coupure retrouvée | Exe | Icône de Windows à confirmer |
| T18 | réussi | Une seule phrase, rejouée avec l'original, A et B, calés et au même niveau. Rien dans l'appel, réglages inchangés après Annuler | Auto `essai`, vue | Écoute à faire |
| T19 | réussi | L'enregistrement s'arrête à la coupure et ne contient rien de ce qui suit | Auto | |
| T20 | réussi | Six réglages : durée et fréquence exactes, chacune de son côté | Auto `sons` | |
| T21 | réussi | Extrait très court, fondus plus longs que lui, boucle : durées valides, rien hors limites | Auto | |
| T22 | réussi | Son ou dossier déplacé et renommé depuis VoixLab : réglages, favori, image, touche, playlist et historique suivent. Déplacé depuis l'Explorateur : signalé introuvable, relié à la main sans rien perdre | Auto, vue | |
| T23 | réussi | Pause, reprise, F7 : la playlist ne repart pas et ne passe pas à la suivante | Auto | |
| T24 | réussi | Même pack deux fois : doublons signalés, rien d'écrasé. Neuf packs piégés ou abîmés : refusés, bibliothèque intacte | Auto `packs` | |
| T25 | réussi | Sur un PC vide et sur un PC déjà réglé : contenu annoncé, conflits au choix, sons et images retrouvés, appareils absents signalés, retour exact à l'état d'avant | Auto `sauvegardes`, vue | |
| T26 | réussi | 960 × 620, 1280 × 800, 1366 × 768 à 125 %, 1920 × 1080 à 100 et 150 %. Fenêtre et mini-fenêtre rangées sur un écran disparu : elles reviennent sur l'écran présent | Vue | Deux vrais écrans à confirmer |
| T27 | réussi | Le profil suit l'appli de devant, rend ensuite le précédent. Micro coupé avant : toujours coupé après, touches de coupure gardées | Auto `profils`, exe | Vrai jeu à confirmer |
| T28 | réussi | En tapant dans une autre appli, F8 et cinq clics dans la mini-fenêtre ne font perdre aucune lettre. Verrouillage et retour par la touche | Exe | Vrai jeu à confirmer |
| T29 | réussi | Quatre couples d'appareils (44,1, 48 et 96 kHz, blocs de 128 à 1024, dérive de ±0,3 %) : 40 s sans coupure ni clic. Micro figé trois fois : trois coupures comptées, le son revient | Auto `moteur` | |
| T30 | réussi | Diagnostic copié après un micro absent : aucun nom d'appareil, de voix, de son ni de dossier | Texte relu | |
| T31 | réussi | Serveur muet, connexion coupée, archive ou description modifiée, fausse signature, version plus ancienne : refusés avec un message clair, version en place intacte | Auto `maj` | |
| T32 | réussi | Nouvelle version posée à la fermeture, ancienne gardée à côté. Elle ne démarre pas deux fois : VoixLab propose de remettre l'ancienne | Auto, appli complète avec un faux serveur local (Linux), remplacement d'un exe en marche sous Wine | |
| T33 | réussi | 29 effets et leurs identifiants, voix de la 1.10 et de la 1.12 avec icône, couleur, image et chaîne, cinq filtres OBS repris dans l'ordre | Auto, 58 rendus comparés | |
| T34 | réussi | Zip dézippé dans un dossier avec espace et accent, hors du projet : démarre, retrouve images et réduction de bruit | Exe | Vrai Windows à confirmer |

**Le câble de chacun** (auto `moteur`, vue) : onze couples de noms reconnus (VB-CABLE et ses variantes, Voicemeeter ancien et
récent, Virtual Audio Cable, Voicemod, Steam), chacun avec le micro à choisir. Huit casques, enceintes et cartes son jamais
pris pour un câble. Un câble inconnu est retenu après « c'est mon câble ». Les noms de VB-CABLE et de Voicemeeter
suivent le site de VB-Audio ; ceux des trois autres restent à confirmer sur un PC qui les a.

**Textes** : toutes les pages parcourues en 960 × 620, 1100 × 700, 1180 × 756 et 1280 × 800 avec une version qui note chaque
texte coupé. Aucun à partir de 1100 pixels de large. En 960, trois noms longs restent coupés et la bulle les montre en entier.

En plus : fermer VoixLab pendant une sauvegarde de 300 Mo, un ajout de sons ou la création d'un pack l'arrête en moins de deux
secondes, sans fichier à moitié écrit (auto et vue).

## Mesures avant et après

Processeur, en part d'un cœur, sur la machine ci-dessus : fenêtre ouverte en 1280 × 800, micro qui parle en continu,
44,1 kHz, blocs de 512, trois passages de 15 s en alternance.

| | 2.1.0 | 2.8.0 |
|---|---|---|
| Voix naturelle, effet coupé | 17,8 % | 7,4 % |
| Démon | 17,1 % | 16,8 % |
| Démon et réduction de bruit | 36,1 % | 36,2 % |
| Mémoire | 104 Mo | 107 Mo |
| Démarrage de l'exe, sous Wine (moyenne de trois) | 0,75 s | 0,71 s |
| `VoixLab.exe` | 19,5 Mo | 14,5 Mo |

**Le son d'avant est conservé.** Les 29 effets, sur deux phrases chacun, comparés à la v1.12.4 : 58 rendus identiques au bit
près, avec *Consonnes* sur *Douces* pour les deux effets qui ont ce nouveau curseur.

**Consonnes nettes**, sur 48 phrases et 8 voix : l'attaque des consonnes perd 2,3 dB au lieu de 7,2. Les voyelles ne changent
pas, et aucun reste de la hauteur d'origine n'y a été trouvé quatre demi-tons plus haut.

## Vues comparées aux maquettes

Capture de la zone cliente à la taille exacte, à 100 %, posée à côté de la maquette. Les positions ont été relevées sur les
fichiers de mesures à chaque lot. Le profil de démonstration (noms, touches, quantités) imite celui des maquettes.

| Vue | Taille | Résultat |
|---|---|---|
| 01 Effets, 04 en petit | 1280 × 800, 960 × 620 | conforme avec les *grandes* cartes. Par défaut elles sont plus petites, quatre par ligne, à la demande de l'utilisateur. Tes voix passent en premier dans la grille |
| 02 Soundboard, 05 en petit, 06 silence général | 1280 × 800, 960 × 620 | conforme avec les *grandes* cartes ; par défaut, quatre plus petites par ligne |
| 03 Raccourcis, 07 maintien, 08 conflit | 1280 × 800 | conforme ; filtre Général / Voix / Sons et menu ⋯ en plus |
| 09 Mixeur casque | 1280 × 800 | conforme |
| 10 Mode compact, 19 et 20 mini-fenêtre | 520 × 300, 328 × 112, 392 × 288 | conforme |
| 11 Découpe, 12 playlist, 13 pack | 1280 × 800 | conforme |
| 14 Assistant | 960 × 620 et 1280 × 800 | conforme |
| 15 Audio, 16 apparence, 17 diagnostic, 18 profils | 1280 × 800 | conforme ; gain du micro jusqu'à +24 dB, comme avant |
| 21 Comparaison | 1280 × 800 | conforme |
| 22 Sauvegardes | 1280 × 800, 960 × 620 | conforme quand une sauvegarde est ouverte ; sinon, liste des sauvegardes au même endroit |
| 23 Mises à jour | 1280 × 800, 960 × 620 | conforme ; *Installer à la fermeture* grisé tant que les versions ne sont pas signées |
| 24 États | | planche de composants, vérifiée à travers les autres vues |

La police d'essai est un équivalent libre de Segoe UI, avec les mêmes largeurs : sur un vrai Windows, seul le dessin des
lettres peut changer un peu.

## Ce qu'il reste à confirmer sur un vrai PC

| Quoi | Comment | Attendu |
|---|---|---|
| L'ensemble, à l'oreille | L'[essai de cinq minutes](README.md#vérifier-en-cinq-minutes-sans-appeler-personne), sans appel | Ce que dit le tableau |
| Discord | Appel de test avec soi-même (*Paramètres → Voix et vidéo → Tester le micro*), micro = CABLE Output, suppression du bruit coupée | Voix propre, F8 et F9 muets |
| Raccourcis en jeu | Un jeu en fenêtré sans bordure : F7 à F10, puis Maj + F8 en courant | Tout répond, le jeu ne perd pas la main |
| Mini-fenêtre en jeu | Même jeu : l'afficher, cliquer dedans, la verrouiller | Le jeu garde le clavier |
| Micro et casque | Débrancher puis rebrancher chacun, micro coupé | VoixLab dit lequel manque, reprend tout seul, reste coupé |
| Veille | Mettre le PC en veille une minute | Le son revient sans relancer |
| Deux écrans, 125 ou 150 % | Déplacer la fenêtre d'un écran à l'autre, débrancher le second | Rien de coupé, fenêtre récupérable |
| Consonnes et points de départ | *Comparer* : Douces contre Nettes sur ta voix | Celle que tu préfères ; les voix déjà gardées ne bougent pas |
