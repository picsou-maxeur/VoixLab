# Suivi : de la 2.1.0 à la 2.8.0

État au 28 décembre 2026 : **les sept lots sont faits, la version atteinte est la 2.8.0.** Rien n'a été essayé sur un vrai
Windows : l'exe a tourné sous Wine, avec des appareils simulés. Le détail des essais, réussis ou à confirmer, est dans
[TESTS.md](TESTS.md) ; ce qui change pour l'utilisateur est dans [CHANGELOG.md](CHANGELOG.md).

## Les sept lots

| Lot | État | Ce qui est là |
|---|---|---|
| 2.2 Commandes d'appel | fait | Couper mon micro, silence général, couper en maintenant et arrêter les sons, avec la même logique pour les boutons, les touches, la souris, l'icône près de l'horloge et la mini-fenêtre. Départs différés annulés |
| 2.3 Interface | fait | Bandeau et barre d'état communs, quatre onglets, mode compact, assistant en quatre étapes, mixeur casque, couleur, taille des cartes, échelle, parcours complet au clavier |
| 2.4 Soundboard | fait | Découpe et fondus, hauteur et vitesse séparées, playlists, images, ordre à la main, historique, packs `.voixpack`, sons introuvables signalés |
| 2.5 Audio | fait | Performance, Équilibré, Studio et réglage à la main, retour au dernier réglage stable, diagnostic avec le bon bouton, copie anonyme |
| 2.6 Pendant un jeu | fait | Mini-fenêtre indépendante, clics au travers, profils manuels ou automatiques |
| 2.7 Voix | fait | Essai privé, comparaison de deux voix et de l'original, consonnes nettes, points de départ de Naturel |
| 2.8 Finitions | fait | Sauvegardes et restauration, mises à jour signées (prêtes, pas encore activées), fermeture propre, essais et documentation |

## Décisions techniques

**Coupures.** Quatre raisons de couper, indépendantes, vivent dans le moteur (`audio/CallGate.h`). Couper vide aussi ce qui
attend dans les ponts, les échos et les retards : ce qui a été dit micro coupé ne peut plus sortir. F8 et F9 sont retrouvés
au lancement suivant ; F10, jamais.

**Sons.** L'identité d'un son est son chemin dans le dossier des sons. Renommé ou déplacé depuis VoixLab, tout le suit ;
depuis l'Explorateur, il est signalé introuvable, garde ses réglages et se relie à la main (*Localiser le fichier*). Hauteur
et vitesse sont calculées à l'avance, en arrière-plan, sur une copie : aucune bibliothèque ajoutée, le fichier d'origine
n'est jamais modifié.

**Appareils.** Micro, câble et casque ont chacun leur horloge ; deux ponts absorbent l'écart. Un appareil absent est attendu,
même au lancement. VoixLab n'envoie jamais ta voix dans les haut-parleurs de lui-même.

**Câbles.** Reconnus à leur nom (`Cables.h`), du plus simple au plus particulier. Voicemeeter est proposé par l'assistant,
jamais pris d'office au lancement : il ne sert à rien tant qu'il n'est pas ouvert et réglé. Un câble inconnu est désigné une
fois par l'utilisateur, puis retenu. Le micro à choisir est cherché parmi ceux du PC, et jamais inventé.

**Voix.** Les sons des 29 effets n'ont pas bougé. Le seul nouveau traitement est un curseur, *Consonnes*, et les voix déjà
enregistrées gardent l'ancien son. Les trois effets repris d'OBS sont identiques au bit près.

**Profils.** VoixLab lit seulement le nom du programme au premier plan, et attend 0,7 s avant de changer. Un changement de
profil ne lève aucune coupure et ne lance aucun son.

**Sauvegardes.** Une archive zip avec l'empreinte de chaque fichier, relue en entier après écriture. La restauration prépare
tout à côté, fait une copie de sécurité, puis pose d'un coup. Un journal permet d'annuler, même après une coupure de courant.
Les coupures en cours, la place des fenêtres et les mises à jour n'y sont pas.

**Mises à jour.** L'installation à la fermeture exige une description signée (RSA, SHA-256), puis essaie le nouvel exe avant
de le poser. L'ancien reste à côté et VoixLab propose de le remettre après deux démarrages ratés. Sans clé publique dans le
code, seul le téléchargement est possible.

**Exe.** Toujours un seul fichier. Les informations de débogage sont séparées à la compilation : 14,5 Mo au lieu de 21,3. Le
numéro de version est écrit à un seul endroit, dans `CMakeLists.txt`.

## Écarts avec les maquettes

- **Installer à la fermeture** est grisé : il faut une clé de signature que seul l'auteur du projet peut créer et garder. La
  marche à suivre est dans [docs/PUBLIER.md](docs/PUBLIER.md).
- **Cartes** : quatre par ligne dès 1180 pixels de large, donc plus petites que sur les maquettes, à la demande de
  l'utilisateur. *Réglages → Apparence → Taille des cartes → Grandes* rend celles des maquettes.
- **Sauvegardes** : quand aucune sauvegarde n'est ouverte, la place de l'aperçu montre la liste des sauvegardes.
- **Effets** : tes voix passent en premier dans la grille, puis les effets dans leur ordre habituel.
- **Raccourcis** : un filtre (Général, Voix, Sons) et un menu en plus, pour les actions qui existaient déjà.
- **Audio** : le gain du micro monte à +24 dB au lieu de +12, pour ne pas casser les réglages existants.

## Risques et limites

- L'exe n'est pas signé par un éditeur : Windows affiche SmartScreen au premier lancement. Seul un certificat payant y change
  quelque chose.
- En plein écran exclusif, Windows cache la mini-fenêtre. Les touches et les sons marchent.
- Si un jeu tourne en administrateur, VoixLab doit l'être aussi pour recevoir les touches.
- La réduction de bruit prend souvent un chuchotement pour du souffle, et laisse passer quelqu'un qui parle à côté.
- Une sauvegarde complète s'arrête à 1,9 Go de sons.
- Une sauvegarde contient les noms de tes sons et de tes appareils : elle est faite pour toi, pas pour être partagée. Pour
  partager, il y a les packs et les fichiers `.voixlab`.

## Prochaine opération

1. Faire l'[essai de cinq minutes](README.md#vérifier-en-cinq-minutes-sans-appeler-personne) sur le vrai PC, puis la liste
   « à confirmer » de [TESTS.md](TESTS.md#ce-quil-reste-à-confirmer-sur-un-vrai-pc).
2. Publier la 2.8.0 en suivant [docs/PUBLIER.md](docs/PUBLIER.md).
3. Si l'installation à la fermeture est voulue : créer la clé, la garder hors du projet, et publier la 2.8.1 signée.
