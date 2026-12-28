#!/bin/bash
# signer.sh <VoixLab-vX.Y.Z.zip> <clé privée.pem>
# Écrit, à côté du zip, la description signée que VoixLab contrôle avant de s'installer : voir docs/PUBLIER.md.
set -e
if [ $# -ne 2 ]; then echo "Usage : signer.sh VoixLab-vX.Y.Z.zip cle-privee.pem"; exit 1; fi
zip=$1; key=$2; dir=$(dirname "$zip"); name=$(basename "$zip"); version=${name#VoixLab-v}; version=${version%.zip}
case $version in ''|*[!0-9.]*) echo "Le zip doit s'appeler VoixLab-vX.Y.Z.zip"; exit 1;; esac
sha() { sha256sum "$1" | cut -d' ' -f1; }
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
unzip -q "$zip" VoixLab/VoixLab.exe -d "$tmp"
printf '{"version":"%s","file":"%s","size":%s,"sha256":"%s","exe":"VoixLab/VoixLab.exe","exeSha256":"%s"}' \
  "$version" "$name" "$(stat -c %s "$zip")" "$(sha "$zip")" "$(sha "$tmp/VoixLab/VoixLab.exe")" > "$dir/VoixLab-maj.json"
openssl dgst -sha256 -sign "$key" -out "$dir/VoixLab-maj.json.sig" "$dir/VoixLab-maj.json"
echo "OK : joins $name, VoixLab-maj.json et VoixLab-maj.json.sig à la release v$version."
