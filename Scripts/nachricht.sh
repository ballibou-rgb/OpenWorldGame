#!/usr/bin/env bash
# Zeigt allen Spielern eine Nachricht. Der laufende Server uebernimmt sie nach wenigen Sekunden, ohne Neustart.
#   Scripts/nachricht.sh "Neustart um 20 Uhr"     neue Nachricht, ersetzt die alte
#   Scripts/nachricht.sh                          zeigt die aktuelle
#   Scripts/nachricht.sh --weg                    entfernt sie
# Welt und Ordner wie bei run-server.sh ueber PORT, WORLD und DATA_DIR, z. B. PORT=7778 Scripts/nachricht.sh "Hallo"
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIR="${DATA_DIR:-$ROOT/ServerData}"
WORLD="${WORLD:-World-${PORT:-7777}}"
FILE="$DIR/$WORLD-Nachricht.txt"
[ -f "$DIR/$WORLD.db" ] || { echo "Keine Welt '$WORLD' in $DIR. Stimmen PORT, WORLD und DATA_DIR?" >&2; exit 1; }

case "${1:-}" in
  "") if [ -s "$FILE" ]; then cat "$FILE"; else echo "Keine Nachricht gesetzt."; fi ;;
  --weg) rm -f "$FILE"; echo "Nachricht entfernt." ;;
  *)
    # Erst fertig schreiben, dann umbenennen: Der Server liest nie eine halbe Nachricht.
    TEMP="$(mktemp "$FILE.XXXXXX")"
    trap 'rm -f "$TEMP"' EXIT
    printf '%s\n' "$*" > "$TEMP"
    chmod 644 "$TEMP"
    mv "$TEMP" "$FILE"
    echo "Gesetzt fuer $WORLD: $*" ;;
esac
