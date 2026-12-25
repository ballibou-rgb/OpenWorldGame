#!/usr/bin/env bash
# Zeigt jeden Fehler des letzten Builds nur einmal, kurz genug zum Kopieren.
# Aufruf: Scripts/build-errors.sh [server|client]
set -euo pipefail
LOG="$(cd "$(dirname "$0")/.." && pwd)/Dist/build-${1:-server}.log"
[ -f "$LOG" ] || { echo "Kein Log: $LOG" >&2; exit 1; }
errors="$(grep -hE "error:|error C[0-9]+|Error:|ERROR:|undefined (symbol|reference)" "$LOG" | sed 's#^.*/OpenWorldGame/Source/#Source/#' | awk '!seen[$0]++' || true)"
if [ -z "$errors" ]; then
  echo "Keine Fehlerzeilen gefunden. Ende des Logs:"
  tail -n 30 "$LOG"
else
  echo "$(wc -l <<<"$errors") verschiedene Fehler:"
  sed -n 1,60p <<<"$errors"
fi
