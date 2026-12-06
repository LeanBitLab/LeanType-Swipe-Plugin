#!/usr/bin/env bash
# Downloads the swipe model into the plugin's assets and checks its SHA-256. The model is MIT licensed (see
# app/src/main/cpp/engine/README.md) and is not stored in git.
set -euo pipefail
cd "$(dirname "$0")"
URL="https://huggingface.co/youcoded/swipe-typing/resolve/c12f9e049ff9fba47c8f489ee807b92c2563a75d/swipe-model.bin"
SHA256="941272a7017229a73e07d1c0bd766757e739174db3a42fb622c26256b8c46110"
OUT=app/src/main/assets/swipe-model.bin
mkdir -p "$(dirname "$OUT")"
if [ -f "$OUT" ] && echo "$SHA256  $OUT" | sha256sum -c --quiet - 2>/dev/null; then echo "model already in place"; exit 0; fi
curl -sSL -o "$OUT" "$URL"
echo "$SHA256  $OUT" | sha256sum -c - || { rm -f "$OUT"; echo "checksum mismatch, model removed" >&2; exit 1; }
