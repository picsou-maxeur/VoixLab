# Publier une version

## À chaque version

1. Change le numéro dans `CMakeLists.txt` (une seule ligne, tout le reste suit) et ajoute la version en haut de
   `CHANGELOG.md`.
2. Compile avec `build.bat`. Range `VoixLab.exe`, `LISEZ-MOI.txt` et `LICENCES.txt` dans un dossier `VoixLab`, et zippe
   ce dossier sous le nom `VoixLab-vX.Y.Z.zip`.
3. Sur GitHub : **Releases > Draft a new release**, tag `vX.Y.Z`, glisse le zip, colle les notes, **Publish release**.

C'est tout ce qu'il faut pour que VoixLab affiche « Nouvelle version disponible » et la télécharge. Le fichier reçu est
comparé à l'empreinte SHA-256 donnée par GitHub, puis rangé dans Téléchargements : l'utilisateur remplace l'exe lui-même.

## Installation à la fermeture (facultatif)

VoixLab sait aussi remplacer son exe tout seul quand on le ferme, mais seulement si la version est **signée**. Tant que
`kPublicKey` est vide dans `Source/Updates.h`, cette option reste grisée dans *Réglages > Mises à jour*.

**Une seule fois**, dans Git Bash :

```bash
openssl genrsa -out voixlab-prive.pem 3072
openssl rsa -in voixlab-prive.pem -noout -modulus
```

- `voixlab-prive.pem` est ta clé privée. Garde-la sur une clé USB ou dans un gestionnaire de mots de passe, **jamais dans
  le projet ni sur GitHub** : quelqu'un qui l'a peut signer une fausse version. Si tu la perds, il faudra que tout le
  monde réinstalle à la main une version avec une nouvelle clé.
- La deuxième commande affiche `Modulus=…`. Copie ce qui suit le `=` dans `kPublicKey`, puis publie une version normale :
  c'est à partir d'elle que l'installation automatique marchera.

**Ensuite, à chaque version**, après avoir fait le zip :

```bash
outils/signer.sh VoixLab-vX.Y.Z.zip /chemin/vers/voixlab-prive.pem
```

Joins les trois fichiers à la release : le zip, `VoixLab-maj.json` et `VoixLab-maj.json.sig`.

Avant de s'installer, VoixLab vérifie dans l'ordre : la signature, que la version est plus récente que la sienne, la
taille et l'empreinte du zip, l'empreinte de l'exe, puis il lance le nouvel exe avec `--verifier` pour s'assurer qu'il
marche sur ce PC. L'ancien exe reste à côté sous le nom `VoixLab.ancien.exe`.

Ce n'est pas la signature d'éditeur de Windows : l'avertissement SmartScreen au premier lancement demande, lui, un
certificat payant.
