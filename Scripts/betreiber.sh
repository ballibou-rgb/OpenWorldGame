#!/usr/bin/env bash
# Gibt einem Konto Rechte auf dem Server. Die Kontonummer steht im Spiel unter Esc, "Infos". Gilt nach wenigen Sekunden, ohne Neustart.
#   Scripts/betreiber.sh A1B2-C3D4-E5F6-A7B8-C9D0 "Name"            Betreiber: darf alles, auf allen Welten dieses Ordners
#   Scripts/betreiber.sh --mieter A1B2-C3D4-E5F6-A7B8-C9D0 "Name"   Inhaber: nur fuer diese eine Welt (PORT oder WORLD angeben)
#   Scripts/betreiber.sh                                            zeigt alle
# Entfernen: die Zeile in der angezeigten Datei loeschen. Admins und Mods ernennt man im Spiel.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIR="${DATA_DIR:-$ROOT/ServerData}"
WORLD="${WORLD:-World-${PORT:-7777}}"
FILE="$DIR/Betreiber.txt"; ROLE=Betreiber
if [ "${1:-}" = --mieter ]; then
  shift
  FILE="$DIR/$WORLD-Mieter.txt"; ROLE="Inhaber von $WORLD"
  [ -f "$DIR/$WORLD.db" ] || { echo "Keine Welt '$WORLD' in $DIR. Stimmen PORT, WORLD und DATA_DIR?" >&2; exit 1; }
fi
[ -d "$DIR" ] || { echo "Ordner fehlt: $DIR" >&2; exit 1; }

if [ $# -eq 0 ]; then
  for file in "$DIR"/Betreiber.txt "$DIR"/*-Mieter.txt; do
    if [ -s "$file" ]; then echo "== $file"; cat "$file"; fi
  done
  exit 0
fi
ID="$(tr 'a-f' 'A-F' <<<"$1")"
[[ "$ID" =~ ^[0-9A-F]{4}(-[0-9A-F]{4}){4}$ ]] || { echo "Das ist keine Kontonummer: $1 (Beispiel: A1B2-C3D4-E5F6-A7B8-C9D0)" >&2; exit 2; }
if grep -qsF "$ID" "$FILE"; then echo "$ID ist schon $ROLE."; exit 0; fi
NOTE="$(tr -d '\r\n#' <<<"${2:-}")"
printf '%s%s\n' "$ID" "${NOTE:+  # $NOTE}" >> "$FILE"
chmod 600 "$FILE"
echo "$ID ist jetzt $ROLE (gespeichert in $FILE)"
