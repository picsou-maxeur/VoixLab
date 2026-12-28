# Historique des versions

## v2.8.0

**Ton câble, quel qu'il soit**
- VoixLab reconnaît VB-CABLE et ses variantes, Voicemeeter, Virtual Audio Cable, Voicemod et Steam, et te dit **quel micro
  choisir** dans ton appli d'appel. Un autre câble ? Prends-le dans la liste et réponds « c'est mon câble », une seule fois.
- Rouvrir l'assistant ne remplace plus un câble que tu as choisi par VB-CABLE, et un câble absent est attendu.
- Choisir l'autre bout du câble comme micro est signalé tout de suite. Et si Windows a mis ce micro-là par défaut, VoixLab
  prend le vrai au premier lancement.
- Un casque dont le pilote s'appelle « Virtual Audio Device » n'est plus pris pour un câble.

**Plus de place, plus lisible**
- Cartes plus petites : quatre effets et quatre sons par ligne dans une fenêtre ordinaire. Les grandes sont toujours là :
  *Réglages → Apparence → Taille des cartes*.
- Un texte ne tient pas ? Il se resserre un peu, et s'il reste coupé, la bulle le montre en entier quand tu passes dessus.

**Sauvegardes** (*Réglages → Sauvegardes*)
- Une copie de tes réglages, voix, profils, playlists et touches, avec ou sans tes sons. Elle est relue en entier avant
  d'être déclarée bonne.
- Restaurer sur ce PC ou sur un autre : tu vois ce qu'elle contient et ce qui diffère, et tu choisis ligne par ligne
  (garder le tien, prendre celui de la sauvegarde, garder les deux). Ce qui n'existe qu'ici n'est jamais supprimé.
- Une copie de sécurité est faite avant, un bouton permet de revenir en arrière, et une restauration coupée au milieu est
  proposée à l'annulation au démarrage suivant. Aucun son ne part, ton micro reste coupé s'il l'était, et un appareil absent
  n'est jamais remplacé sans te demander.
- Au premier lancement d'une nouvelle version, tes réglages d'avant sont copiés, avec la date, dans
  `Documents\VoixLab\Sauvegardes`.

**Mises à jour**
- L'installation à la fermeture est prête : version signée obligatoire, nouvel exe essayé avant d'être posé, ancien gardé à
  côté. Elle reste désactivée tant que les versions publiées ne sont pas signées (voir `docs/PUBLIER.md`). Vérifier et
  télécharger marchent comme avant.
- Un message clair quand la page du projet ne propose aucune version.

**Corrections**
- Au lancement, si ton micro ou ton casque n'est pas branché, VoixLab l'attend. Avant, il prenait celui de Windows sans te
  le dire (la webcam, par exemple).
- Fermer VoixLab pendant une sauvegarde, un ajout de sons, un pack ou un téléchargement : le travail s'arrête proprement et
  ne laisse aucun fichier à moitié écrit.
- *Copier le diagnostic* ne donne plus aucun nom d'appareil ni de voix.
- Le premier téléchargement échouait si le dossier Téléchargements n'existait pas.
- Un « à » mal affiché dans la date de dernière vérification.
- `VoixLab.exe` pèse 14,5 Mo au lieu de 21,3.

## v2.7.0

**Compare en privé**
- **Comparer** : une phrase enregistrée une seule fois, rejouée avec deux voix et l'original, au même niveau. L'appel
  n'entend rien, tes réglages ne bougent pas tant que tu ne choisis pas, et rien n'est gardé sur le disque.

**Des consonnes plus nettes**
- *Homme ↔ Femme*, *Aiguë / Grave* et le Timbre de *Naturel* refaisaient les s, ch, t et f avec du bruit, qui s'étalait un
  peu avant et après. Ils gardent maintenant tes vraies consonnes, déplacées avec ta voix. Mesuré sur 48 phrases et
  8 voix : l'attaque des consonnes perd 2,3 dB au lieu de 7,2, et les voyelles ne changent pas.
- Curseur **Consonnes** : *Nettes* par défaut, *Douces* pour le son d'avant. Les voix déjà enregistrées restent sur *Douces* et
  sonnent exactement pareil.
- *Naturel* propose trois **points de départ** sobres : Grave naturel, Voix plus claire, Radio posée.
- Le délai affiché compte maintenant celui de *Naturel* quand sa hauteur change, et celui de *Mon effet*.

## v2.6.1

**Couper, sans douter**
- **Couper mon micro**, **Silence général**, **Arrêter les sons** et **Couper en maintenant** : quatre commandes
  séparées, avec F7 à F10 proposées (tu acceptes ligne par ligne, dans *Raccourcis*).
- Micro coupé, rien de ta voix ne ressort : ni un reste d'écho, ni une phrase retenue par *Connexion qui lag*
  quand tu réactives. Les sons, eux, restent possibles.
- *Arrêter les sons* annule aussi un son encore en chargement. Le silence général ne relance rien en sortant.
- Les commandes de coupure marchent même pendant que tu écris dans VoixLab.

**Nouvelle interface**
- Tout l'état de l'appel en haut, toujours visible : micro, effet, écoute, arrêt, silence.
- **Mode compact** (520 × 300) et **mini-fenêtre** par-dessus ton jeu, qui ne lui prend jamais le clavier.
- Couleur d'accent, densité, échelle, animations réduites : *Réglages → Apparence*.
- Tout se parcourt au clavier (Tab), avec un contour bien visible.

**Soundboard**
- **Hauteur et vitesse séparées**, fondus d'entrée et de sortie, découpe précise avec écoute privée.
- **Playlists** : lecture à la suite, au hasard, répétition, pause, piste suivante au clavier.
- **Packs** `.voixpack` : tes sons, leurs réglages et leurs images dans un seul fichier à envoyer. Il ne
  contient que les sons que tu coches, jamais tes réglages. Un fichier piégé ou abîmé est refusé sans rien toucher.
- Images sur les sons, ordre à la main, récents, un son au hasard, sons en cours un par un.
- Un son déplacé ou renommé hors de VoixLab garde sa touche et ses réglages : *Localiser le fichier*.

**Profils**
- Un profil par jeu ou par usage : voix, volumes, favoris, mini-fenêtre, et si tu veux apparence et touches.
- Il peut s'activer tout seul quand l'appli passe devant, puis te rendre tes réglages.
- Un changement de profil ne réactive jamais ton micro et ne lance aucun son.

**Audio**
- Trois modes : **Performance**, **Équilibré** (comme avant) et **Studio**, plus le réglage à la main.
- **Diagnostic** : le trajet du son du micro à l'appel, avec le bon bouton quand ça coince, et une copie anonyme.
- Moins de processeur quand l'effet est coupé : 7 % d'un cœur au lieu de 18 % sur la machine de test, fenêtre ouverte et
  micro qui parle. Avec un effet, c'est comme avant.

Tous les effets sonnent exactement comme avant (58 rendus comparés au bit près). Tes voix, tes sons, tes raccourcis et
tes réglages sont repris tels quels, et la 2.1 peut encore les ouvrir si tu veux revenir en arrière.

## v2.1.0

**Réduction de bruit refaite à neuf**
- Nouveau moteur : le réseau de neurones DPDFNet-2 remplace RNNoise. Il enlève beaucoup mieux le
  clavier, le ventilateur, la rue… et abîme moins la voix, surtout quand tu cries ou que tu ris.
- Mesuré sur 252 extraits (8 voix, 12 bruits enregistrés et un ventilateur simulé), en note PESQ, de
  1 (inécoutable) à 4,6 (parfait) :

  | | Sans réduction | v2.0 (RNNoise) | v2.1 |
  |---|---|---|---|
  | Tous les bruits | 1,47 | 1,94 | **3,02** |
  | Clavier | 1,30 | 1,80 | **3,16** |
  | Ventilateur | 1,25 | 1,82 | **2,61** |
  | Cris, rires, chant, chuchotement | 1,68 | 2,12 | **3,29** |

- Elle ajoute 30 ms de retard au lieu de 20, et demande environ 10 % d'un seul cœur du processeur au lieu de 1 %.
- Toujours un seul `.exe` : les calculs sont écrits dans VoixLab, en deux versions (SSE2 et AVX2)
  choisies selon le processeur.

Coupée, elle ne touche toujours pas au son. Tous les effets sonnent exactement comme avant (vérifié au bit près).

## v2.0.0

**Réduction de bruit**
- Retire le ventilateur, le clavier, la rue, le souffle… avant l'effet (RNNoise 0.2, réseau de
  neurones). Bouton rond en haut à droite, force réglable dans *Réglages → Micro*. Coupée par défaut.
- **Volume du micro** (−12 à +24 dB) avant les effets, avec réglage **Auto**.

**Soundboard**
- **Glisse des fichiers, un dossier ou une vidéo** dans la fenêtre, ou clique sur *Ajouter des sons*.
  Nouveaux formats : m4a, aac, wma, opus, mp4, mov, webm.
- **Découpe** sur la forme d'onde, **hauteur et vitesse**, favoris, souvent joués, clic droit
  (renommer, déplacer, supprimer…), dossiers créés et renommés depuis VoixLab.
- **Enregistrer ma voix** : ta voix avec l'effet devient un son.
- Options : un seul son à la fois, baisser les sons quand je parle, relancer / superposer un son.
- **Meilleur son** : plus d'aigus perdus (−3,4 dB à 15 kHz avant, 0 maintenant) ni de fréquences
  parasites quand le son n'est pas à la fréquence de la sortie. Le blanc du début des mp3 est sauté,
  les fins et les boucles ne claquent plus, un son poussé à fond est contenu au lieu de saturer.
- Deux fois moins de mémoire utilisée par les sons.

**Raccourcis**
- **Corrigé : ils ne marchaient pas si une autre touche était enfoncée** (Z pour avancer, Maj pour
  courir…), donc souvent pas en jeu.
- Boutons de la souris (clic molette, boutons de côté).

**Application**
- **Assistant de configuration** au premier lancement : câble virtuel, micro, casque, Discord.
- Options : rester actif à côté de l'horloge, lancer avec Windows, taille de l'interface, être prévenu
  des nouvelles versions. La fenêtre retrouve sa taille et sa position.
- La fenêtre tient sur les petits écrans, et *Ctrl + F* lance la recherche.

**Corrigé aussi**
- **Mon effet** : ajouter, retirer ou couper une brique faisait un claquement que les autres
  entendaient. La brique Distorsion n'ajoute plus de sifflements parasites.
- La molette changeait les volumes au passage en faisant défiler l'onglet Réglages.
- L'interface restait figée dans une machine virtuelle ou sur un écran qui n'annonce pas ses
  rafraîchissements.

Tous les autres effets sonnent exactement comme avant (vérifié au bit près), tes voix et tes réglages
sont gardés.

## v1.12.4

- **Soundboard : cliquer sur un son ne le lance plus.** Un clic sur la carte la sélectionne seulement.
  **▶** (à gauche) : joue le son dans le micro. **🎧** (à droite) : pré-écoute dans ton casque
  seulement (orange avec anneau de progression ; reclique pour arrêter). Le bouton « Pré-écoute au
  clic » de la v1.12.3 est retiré.

## v1.12.3

- **Pré-écoute de la soundboard** : écoute un son seulement dans ton casque avant de l'envoyer. Bouton
  Pré-écouter à côté de « Lire ». Marche même si « M'écouter » est coupé ; sort dans le casque choisi,
  sinon la sortie par défaut, jamais dans CABLE (refus avec message sinon). « Stop tout » arrête aussi
  les pré-écoutes.

## v1.12.2

- **Connexion qui lag** : retour au son exact de la v1.11.1 (mêmes curseurs : Connexion, Durée des bugs, Style ; identique au bit près quand Retard = Direct). En plus :
  - **Retard** : délai entre le moment où tu parles et celui où on t'entend (jusqu'à 2 s).
  - **Retard variable** : le retard change d'une phrase à l'autre, au hasard. Il ne bouge que pendant les silences, donc ça ne coupe jamais un mot.
  - Les réglages et les voix enregistrées avec la v1.12 / v1.12.1 sont convertis automatiquement.
- **Apparence des voix** : chaque voix peut avoir sa propre icône (n'importe quelle icône d'effet), sa couleur, ou une **image perso** (PNG, JPG, GIF, BMP ; recadrée au carré en 128 × 128).
  - Pour la choisir : menu ⋯ de la voix → *Icône, couleur, image…*, ou le bouton « Choisir son icône » juste après l'enregistrement.
  - L'icône, la couleur et l'image sont **incluses dans le fichier .voixlab** : tes potes la reçoivent avec.
  - La couleur est aussi utilisée sur la page Raccourcis.

## v1.12.1

- **Connexion qui lag : les coupures ne se déclenchaient presque plus.** VoixLab compte les coupures
  « par minute de parole » et doit savoir quand tu parles : un seul bruit fort (clic, toux, choc sur
  le micro) relevait ce seuil pour toujours, et ta voix normale passait ensuite pour du silence.
  Maintenant le seuil suit le bruit de fond de ton micro (« tu parles » = nettement au-dessus).
- Coupures jusqu'à **300 / min** (5 par seconde) : de quoi refaire le micro qui plante façon v1.11.
  Réglages par défaut : ~90 coupures / min, ~90 ms, style « Répétitions » (le bégaiement).

## v1.12 (Mon effet, partage des voix, Connexion qui lag refaite)

**Mon effet : crée ta voix de zéro** (catégorie Mes effets, juste après Naturel)
- Tu empiles des **briques**, comme les filtres d'OBS : Hauteur & timbre, Égaliseur 3 bandes,
  Filtre, Volume, Distorsion, Bit-crush, Écho, Réverb, Trémolo, Modulation en anneau,
  Chorus / flanger, Compresseur, Porte de bruit, Limiteur (jusqu'à 12 briques).
- Chaque brique : ses curseurs, un interrupteur (⏻), monter / descendre (l'ordre compte : une
  distorsion avant ou après l'écho, ça ne sonne pas pareil), retirer.
- **« Partir d'un modèle »** (dans Ajouter une brique) : Radio pourrie, Monstre, Hélicoptère, Robot
  maison, Avion (flanger), Mégaphone maison, Cathédrale, Grosse voix radio.
- **Importer depuis OBS** : choisis ta collection de scènes (`%APPDATA%\obs-studio\basic\scenes\*.json`),
  puis la source (ton micro). VoixLab reprend gain, égaliseur 3 bandes, compresseur, limiteur et
  porte de bruit / expandeur avec leurs réglages. Les plugins **VST** ne peuvent pas être repris
  (VoixLab le dit et liste ceux qu'il a sautés).
- Ensuite « Enregistrer comme voix » : ta création devient une voix (raccourci, partage…). Tu peux
  en faire autant que tu veux.

**Partager ses voix**
- Menu ⋯ d'une voix → **Partager** : crée le fichier `.voixlab` dans `Documents\VoixLab\Voix` et
  ouvre l'explorateur dessus. Tu le glisses dans Discord.
- Ton pote **glisse le fichier sur la fenêtre VoixLab** (ou clic droit → Ouvrir avec → VoixLab) :
  la voix arrive dans « Mes voix ». Le bouton **Importer une voix** est aussi toujours visible dans
  le filtre « Mes voix ».
- Les voix faites avec « Mon effet » se partagent pareil (toute la chaîne de briques est dans le fichier).

**Connexion qui lag, refaite avec des réglages clairs**
- *Retard* : 0 à 2 s entre le moment où tu parles et celui où on t'entend.
- *Retard variable* : le retard change au hasard **entre deux phrases** (pendant un silence,
  jamais au milieu d'un mot).
- *Coupures* : de « Jamais » à 300 par minute de parole ; *Durée des coupures* : 30 ms à 2 s.
- *Qualité du réseau* : de propre à « compressé pourri ».
- *Pendant une coupure* : Silence, Répétitions (bout de son qui bégaie) ou Robot (le bug Discord).
- *Ta voix coupée* : Perdue, ou **Rattrapée en accéléré** quand la connexion revient (comme Discord).
- Tes anciens réglages et tes voix enregistrées de Connexion qui lag sont convertis automatiquement.

**Retiré**
- Le **mode troll** (le dé en haut des effets) : il est supprimé, son raccourci aussi.

## v1.11.1

- **Voix 8-bit** : la voix se coupait avec un micro normal (bien plus faible que mes enregistrements
  de test). La réduction en « marches » (bits) est maintenant calée sur le niveau du moment : plus
  aucun trou, quel que soit le volume de ton micro (mesuré de 0 à -40 dB).

## v1.11 (2 nouveaux effets, vieux effets retravaillés)

**Nouveaux effets**
- **Écureuil** (Personnages) : voix de petit rongeur de dessin animé. La hauteur monte de 5 à 12
  demi-tons avec une « petite tête », et ton intonation est **exagérée** autour de ta hauteur
  moyenne (curseur *Énergie*) : tes montées et descentes deviennent des montagnes russes, c'est ce
  qui fait « cartoon ».
- **Voix 8-bit** (Hauteur & musique) : ta voix jouée par une console rétro. Le moteur suit ta note,
  un son carré (25 %, comme les consoles 8 bits) la joue, un bruit « LFSR » remplace les consonnes,
  et un vocodeur garde la forme de ta voix (on comprend ce que tu dis).
  *Rétro* : de « Console » à « Game Boy » (moins de bits, fréquence plus basse, escaliers audibles) ;
  *Notes* : libres ou calées sur les demi-tons ; *Arpège* : la note tourne en accord majeur très
  vite, le son des musiques de jeux.

**Vieux effets retravaillés**
- **Robot** : refait sur le nouveau moteur. Ta voix est reconstruite sur **une seule note** (débit
  monocorde de robot de film, *Fréquence* = la note), puis passe dans une résonance métallique
  accordée sur cette note, avec un bourdonnement de moteur quand on pousse le *Métal*. Avant : une
  modulation en anneau qui brouillait la voix.
- **Dans une boîte** : un vrai petit espace (8 réflexions courtes mélangées) avec le « son de
  carton » dans les médiums, au lieu de trois filtres en peigne qui sonnaient « tuyau ». Les échos
  sont 30 % plus denses (mesure : 0,69 → 0,91).
- **Écho & réverb** : côté « Salle de bain », des réflexions denses et brillantes de carrelage, au
  lieu d'un filtre en peigne à 4,5 ms qui sonnait métallique (périodicité mesurée 0,59 → 0,28).
- **Sous l'eau** : des **bulles** quand tu parles (petits « bloup » qui montent), plus nombreuses
  avec l'*Ondulation*.
- Les autres (Micro cassé, Talkie-walkie, Téléphone, Cassette, Radio de cosmonaute, Mégaphone,
  Annonce de gare, Connexion qui lag, Vocodeur) ont été relus et mesurés : pas de défaut trouvé, ils
  ne changent pas. Tes effets OBS non plus (vérifiés identiques au bit près).

## v1.10 (Mes voix : réglages enregistrés)

- **Enregistre une voix** : règle un effet comme tu l'aimes (et un 2e effet combiné si tu veux),
  clique sur **« Enregistrer comme voix »** en haut des réglages, donne-lui un nom. Elle apparaît
  dans **« Mes voix »** (filtre dédié, et en tête de « Tous »), avec un petit marque-page sur l'icône.
- Une voix garde : l'effet, tous ses curseurs, Dosage, Volume, et le 2e effet avec ses réglages.
  Elle ne touche **pas** aux réglages de la carte de l'effet : quand tu reviens sur la carte
  « Naturel », tu retrouves tes réglages d'avant.
- **Raccourci clavier par voix** (en bas à droite quand la voix est choisie, ou onglet Raccourcis,
  section « Mes voix »). Le raccourci de la voix active la coupe (retour à ta voix normale), comme
  pour un effet.
- **Modifier** : bouge un curseur sur une voix → pastille **MODIFIÉE** et trois boutons :
  *Mettre à jour* (enregistre dans la voix), *Nouvelle voix* (garde les changements sous un autre
  nom), *Annuler* (revient à la voix enregistrée ; le bouton ↺ en bas fait pareil). Si tu fermes
  l'appli sans choisir, tes changements sont gardés en brouillon.
- **⋯ sur la carte (ou clic droit)** : utiliser, renommer, dupliquer, exporter, supprimer.
  La suppression s'annule pendant 8 s avec le bouton **Annuler** (le raccourci revient aussi).
- **Partager** : voir v1.12 (fichier `.voixlab` à glisser sur la fenêtre).
- Les curseurs sont enregistrés par nom : une voix reste valable si un effet gagne un réglage dans
  une prochaine version (le nouveau réglage prend sa valeur par défaut).

## v1.9 (nouveau moteur de voix, écran de chargement)

**Nouveau moteur pour tous les effets qui changent la hauteur ou le timbre**
- Avant, Aiguë / Grave, Homme ↔ Femme, Autotune, Démon, Alien, Ange, Armée de clones et Voix
  tremblante découpaient ta voix en petits morceaux qu'ils recollaient plus serrés ou plus écartés
  (PSOLA). Dès que la voix bouge vite ou devient un peu soufflée, les morceaux se recollent mal :
  c'est le son « robot » / métallique.
- Le nouveau moteur fait comme les logiciels de recherche en synthèse vocale (méthode « source-
  filtre », proche de WORLD) : toutes les 5 ms il **analyse** ta voix en trois choses séparées :
  la **hauteur** (la note), le **timbre** (la forme de la bouche, ce qui fait que c'est TA voix)
  et le **souffle** (la part d'air, bande par bande). Puis il **reconstruit** une voix neuve à
  partir de ces trois ingrédients, chacun modifiable à part. Plus de recollage, donc plus
  d'effet robot : on change la hauteur sans toucher au timbre, ou l'inverse, proprement.
- Mesures sur 4 voix réelles (2 hommes, 2 femmes) : sur Homme ↔ Femme, les petits sauts de hauteur
  parasites (> 60 centièmes de ton d'une image à l'autre) passent de 32 % à 20 % des images sur
  une voix de femme ; la mélodie suit ta voix à 1–3 ms près.
- Les consonnes (s, ch, f, t…) repassent par ta vraie voix quand l'effet le permet : elles
  restent nettes au lieu de devenir un souffle bizarre.
- CPU : ~5 % d'un cœur par voix (Armée de clones : 8 voix reconstruites d'un coup, ~9 %).
- Latence de ces effets : **~32 ms** (le moteur doit « voir » un peu la suite de ta voix pour
  analyser les voix graves). Naturel reste **sans aucune latence** tant que tu ne touches pas à
  la hauteur ni au timbre.

**Effets refaits**
- **Voix tremblante** : le « grésillement » de fond venait d'un bruit blanc ajouté par-dessus la
  voix. Il est supprimé. Le tremblement est maintenant un vrai tremblement de la **hauteur** (vitesse
  et ampleur qui varient comme chez une personne âgée, le volume tremble avec), la voix est un peu
  **éraillée** (petites irrégularités d'une vibration à l'autre, comme une vraie voix âgée) et un
  peu voilée par un souffle **mélangé à la voix**, pas posé dessus.
- **Chuchotement** : la voix est reconstruite **entièrement en souffle** à partir de ton timbre
  (un vrai chuchotement, pas ta voix normale avec du bruit), en gardant tes consonnes. Égaliseur
  revu : corps à 700 Hz, présence à 3,5 kHz, air à 8 kHz.
- **Autotune** : même réglages, mais la voix corrigée est reconstruite au lieu d'être découpée /
  recollée : plus de son métallique sur les grosses corrections, le timbre reste le tien, et en
  « Robot » chaque note est vraiment plate.
- Aiguë / Grave, Homme ↔ Femme, Démon, Alien, Ange, Armée de clones : même réglages qu'avant,
  sur le nouveau moteur.

**Écran de chargement**
- Au lancement, une petite fenêtre s'affiche **tout de suite** avec une barre de progression et
  l'étape en cours (« Recherche des cartes son… », « Ouverture du micro « … » »…). Si une étape
  dure plus de 5 s, un message dit que c'est normal (certains pilotes sont lents à s'ouvrir).
- Les temps de chaque étape sont écrits dans `%APPDATA%\VoixLab\demarrage.txt` : si l'appli
  met encore 15 s à s'ouvrir, ce fichier dit exactement qui traîne (en général l'ouverture d'un
  périphérique audio par Windows).
- Le démarrage n'ouvre plus de périphériques « par défaut » pour rien avant les tiens.

## v1.8.1 (voix « robot » / basse qualité corrigée, volume facile)

**Pourquoi Naturel pouvait sonner « robot »**
- Le micro et CABLE étaient ouverts **ensemble** (périphérique « combiné » de JUCE). Or ce sont
  deux cartes avec **deux horloges** qui ne tournent jamais exactement à la même vitesse. JUCE
  ne compense pas : selon le décalage, il manquait régulièrement un bout de son (JUCE bouche le
  trou avec du silence) ou un paquet de 10 ms était jeté. Ça donne ces micro-coupures qui
  font la voix hachée / « robot ». Simulation fidèle de la boucle WASAPI de JUCE (dérive de
  ±300 ppm, petits retards du fil audio) : **16 à 31 cassures en 8 min avant, 0 maintenant**.
- La sortie passait dans une saturation douce **toujours active** : environ 1 % de distorsion
  à mi-volume, 4 % près du maximum (son un peu « sale » sur une voix forte).
- Beaucoup de micros arrivent en « stéréo » sous Windows : VoixLab faisait la moyenne des deux
  canaux. Avec une carte son type Scarlett (micro sur l'entrée 1, entrée 2 vide), ta voix
  perdait 6 dB et prenait le souffle de l'entrée vide ; avec un micro « réseau » de PC
  portable (deux capsules écartées), le mélange creusait la voix (effet de filtre en peigne).

**Ce qui change**
- **Le micro a maintenant son propre périphérique**, relié à CABLE par un « pont » qui absorbe
  les irrégularités et rattrape la dérive d'horloge en douceur (rééchantillonnage invisible).
  Bonus : le micro et CABLE peuvent avoir des **fréquences différentes** (ex. micro 44,1 kHz,
  CABLE 48 kHz) : plus d'erreur « même fréquence ». La marge du pont s'adapte toute seule si
  ton PC a des « hoquets » (elle grossit après une coupure, puis redescend doucement).
- La voix est traitée dans le fil du micro : l'**écoute de soi** (M'écouter) a ~10 ms de retard
  en **moins**. En échange, la voix envoyée à Discord a ~15 ms de plus (imperceptible en appel).
- **Limiteur transparent** à la place de la saturation : sous -1 dBFS ta voix sort **identique
  au bit près** ; au-dessus, le gain baisse juste avant le pic, sans grésillement. Les effets OBS
  gardent l'écrêtage d'OBS (fidélité, rien ne change dans leur son).
- **Canal du micro** (Réglages) : *Automatique* par défaut (garde le bon canal pendant que tu
  parles), ou gauche / droite / mélange forcés.
- Si ton micro disparaît, **la soundboard continue de marcher** (seule la voix attend le micro).
- Correctif de JUCE pour le micro en entrée seule (`cmake/PatchJuceWasapi.cmake`, appliqué
  automatiquement à la compilation) : les paquets en retard sont rattrapés au lieu de
  s'accumuler en latence.

**Naturel : le volume en grand**
- Le **Volume** est en haut, dans son propre bloc, de -12 à **+24 dB** (avant : +12 dB max). Le
  limiteur évite toute saturation même tout en haut.
- **Vu-mètre « niveau envoyé »** juste en dessous : faible / bon / très fort (limiteur actif).
- **Bouton « Auto »** : tu parles 4 secondes, VoixLab règle le volume pour que ta voix arrive
  vers -6 dBFS (fort et clair, sans saturer).
- Au neutre, Naturel reste une copie exacte de ton micro (vérifié au bit près).

## Nouveautés v1.8 (nouvelle interface)

**Plus belle, et animée**
- Nouveau look : fond en dégradé avec halos de couleur, panneaux en relief, lueurs douces,
  icônes dessinées pour chaque effet (26 icônes maison) et pour les boutons.
- Tout bouge en douceur : survols, boutons qui s'enfoncent, interrupteurs qui glissent,
  onglets dont la sélection glisse de l'un à l'autre, pages qui arrivent en fondu,
  cartes qui apparaissent en cascade, curseurs qui grossissent sous la souris.
- Le logo danse avec ta voix ; sur l'effet actif, de petites barres bougent quand tu parles.
- Soundboard : mini forme d'onde sur chaque son (la partie déjà jouée se colore), anneau
  de progression autour du bouton lecture, une couleur par dossier.
- Clavier dessiné (onglet Raccourcis) avec de vraies touches en relief.
- Les animations ne coûtent rien au repos : elles ne tournent que pendant qu'elles bougent.

**Sons de l'interface**
- Petits sons au survol, aux clics, aux interrupteurs, aux onglets, aux crans des curseurs.
- Chaque effet a sa propre petite note quand tu le choisis.
- **Confirmation des raccourcis** : en jeu, tu entends si l'effet vient de s'activer
  (avec la note de l'effet) ou de se couper, sans regarder VoixLab.
- Ils sortent dans le casque choisi pour M'écouter (sinon la sortie par défaut de Windows),
  **jamais dans CABLE** : tes amis ne les entendent pas. Si ta sortie par défaut est CABLE,
  ils se coupent et Réglages te dit pourquoi.
- Réglages → « Sons de l'interface » : on/off, volume, survol on/off, confirmation des
  raccourcis on/off, bouton « Essayer ».

**Plus simple à utiliser**
- **Tester ma voix** (onglet Effets) : tu parles 3 secondes, puis tu te réécoutes dans ton
  casque avec l'effet, exactement comme les autres t'entendent.
- **Favoris** : étoile sur chaque effet, filtre « Favoris » en haut.
- **Recherche d'effets** (tape « robot », « grave », « radio »…).
- Les raccourcis sont affichés sur chaque carte d'effet et chaque son, comme des touches.
- Cartes d'effets compactes : on en voit deux fois plus d'un coup.
- (v1.12 : le mode troll a été retiré.)
- Statut des périphériques toujours visible à côté des onglets (vert = tout va bien) ;
  un clic dessus t'emmène dans Réglages.
- Double-clic sur un curseur ou « Réinitialiser » : les curseurs glissent jusqu'à leur
  valeur par défaut au lieu de sauter.
- Le panneau de réglages garde le test de voix et le raccourci toujours visibles en bas.

## v1.7.1 (tests de fuites et d'endurance)

- **Corrigé** : juste après une réouverture de la carte son (rebranchement, sortie de veille),
  la surveillance pouvait croire la carte « figée » et la rouvrir en boucle (coupures à
  répétition). Elle se base maintenant sur le temps réel (4,5 s sans aucun son), et ne
  retente pas plus d'une fois toutes les 3 s (puis de plus en plus espacé si ça échoue encore).
  Un micro occupé par une autre appli est aussi retenté tout seul.
- **Corrigé** : fermeture du fil des raccourcis clavier sans risque de blocage, même si
  l'appli est fermée pendant son démarrage.
- Vérifié : aucune fuite mémoire (AddressSanitizer + LeakSanitizer), 8 h d'utilisation
  simulée (24 000 changements d'effet, 57 000 sons, 2 900 débranchements) sans aucune
  croissance de la mémoire ni des threads, 15 min de clics dans l'interface sans fuite.

## Nouveautés v1.7 (checkup complet + tests « niveau pro »)

Son :
- **Plus aucun clic quand on bouge un curseur** : tous les réglages glissent échantillon par
  échantillon (filtres, retards, nombre de clones qui apparaissent en fondu, taille de la boîte,
  lieu de l'écho, fréquence du robot, hauteur du Naturel…), quelle que soit la taille de tampon.
- **Changement d'effet sans clic** : le nouvel effet tourne d'abord en silence (45 ms) pour se
  « remplir », puis fondu enchaîné à puissance constante (40 ms).
- **Nouvelle réverbe** (Écho & réverb, Ange, Démon, Sous l'eau, Annonce de gare) : réseau de
  retards à 16 lignes avec légère modulation, au lieu de l'ancienne réverbe Freeverb.
  Queue plus dense, nettement moins métallique, même volume et même durée qu'avant.
- **Saturations sans repliement de spectre** (sur-échantillonnage x4) : Mégaphone, Talkie,
  Téléphone, Cassette, Démon, Micro cassé, Radio de cosmonaute, Annonce de gare.
- **Même son à 44,1 / 48 / 96 kHz** (souffles et Chuchotement corrigés) et à 16 kHz
  (casques Bluetooth).
- Démon : plus de décalage continu (DC). Naturel : plus de trou de 8 ms quand on change la
  hauteur. Autotune : « Son studio » monte sans à-coup.
- Moteur blindé : protection contre les nombres dénormaux (qui pouvaient faire grimper le
  processeur sur un silence) et contre les valeurs invalides (l'effet se remet à zéro au lieu
  de couper le son).
- Tes effets OBS (Zbeul light, variante, Talki) sont **strictement identiques** (sortie
  vérifiée bit à bit).

Appli :
- **Périphériques débranchés / rebranchés** : VoixLab ne bascule jamais sur les haut-parleurs ;
  il attend et reprend tout seul quand le micro, CABLE ou le casque revient (même sur un autre
  port USB, après une veille ou un plantage du pilote). Le message dans Réglages dit lequel manque.
- **Raccourcis globaux plus fiables** : ils tournent dans leur propre fil (Windows ne peut plus
  les désactiver quand l'appli est occupée) et se réinstallent tout seuls.
- **Option « Bloquer les touches dans les autres applis »** (Réglages, désactivée par défaut) :
  quand un raccourci se déclenche, la touche n'est pas envoyée au jeu / à Discord.
- « Maintenir pour activer » remet l'effet dans l'état d'avant au relâchement.
- Premier lancement : l'effet choisi est **Naturel** (ta voix telle quelle).
- Soundboard : un son pas encore chargé se joue dès qu'il est prêt (au lieu de rien faire),
  détection des nouveaux fichiers en arrière-plan (plus de micro-gel), fuite mémoire corrigée,
  25e son lancé = le plus ancien s'arrête en fondu, deux fichiers au même nom (.mp3 / .wav)
  restent distincts, fichiers corrompus neutralisés.
- Recherche de sons 30 à 800 fois plus rapide (mêmes résultats).
- M'écouter : plus aucune coupure quand le casque et le micro n'ont pas exactement la même
  horloge.
- Fenêtre petite : le panneau de réglages d'un effet défile au lieu de se chevaucher.
