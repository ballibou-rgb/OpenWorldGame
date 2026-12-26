#!/usr/bin/env bash
# Schickt die uebernommenen Bilder und Modelle vom Grafikrechner in das Repo auf dem Build-Rechner.
# Tools/comfyui/senden.sh dmant@10.10.1.1:/media/raid1/OpenWorldGame        wirklich senden
# Tools/comfyui/senden.sh dmant@10.10.1.1:/media/raid1/OpenWorldGame -n     nur zeigen, was gesendet wuerde
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
[ $# -ge 1 ] || { sed -n '2,4s/^# //p' "$0"; exit 1; }
TARGET="${1%/}"; shift
cd "$ROOT"
FOLDERS=()
for FOLDER in Content/OWG/UI Tools/models/bauteile Tools/textures/eigene; do
  [ -d "$FOLDER" ] && FOLDERS+=("$FOLDER")
done
# Loescht drueben nie etwas. --relative behaelt die Ordner bei.
rsync -rtv --checksum --relative "$@" "${FOLDERS[@]}" "$TARGET/"
