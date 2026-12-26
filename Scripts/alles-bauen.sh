#!/usr/bin/env bash
# Alles nach einem "git pull": Spielstaende sichern, Texturen und Modelle nach Unreal bringen, Server und Client bauen.
# Dauert Stunden, deshalb in tmux starten. Haelt beim ersten Fehler an, ein neuer Start macht mit dem weiter, was schon fertig uebersetzt ist.
#   Scripts/alles-bauen.sh            alles
#   Scripts/alles-bauen.sh grafik     nur Texturen, Modelle und Client, wenn sich nur Bilder geaendert haben
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
MODE="${1:-alles}"
case "$MODE" in alles|grafik) ;; *) sed -n '2,5s/^# //p' "$0"; exit 2 ;; esac

step() { printf '\n=== %s  (%s)\n' "$1" "$(date +%H:%M)"; }
if [ "$MODE" = alles ] && [ -d "$ROOT/ServerData" ]; then
  BACKUP="$ROOT/ServerData-$(date +%F-%H%M)"
  step "Sichere Spielstaende nach $BACKUP"
  cp -a "$ROOT/ServerData" "$BACKUP"
fi
step "1 Pruefe Spieldaten"; python3 "$ROOT/Scripts/validate-data.py"
step "2 Texturen"; "$ROOT/Scripts/import-textures.sh"
step "3 Baeume, Felsen und Modelle"; "$ROOT/Scripts/import-nature.sh"
step "3b Figuren"; "$ROOT/Scripts/figur-holen.sh" || true # ohne sie bleiben die Zylinder
if [ "$MODE" = alles ]; then step "4 Server"; "$ROOT/Scripts/build.sh" server; fi
step "5 Client"; "$ROOT/Scripts/build.sh" client
step "ALLES FERTIG, Stand $(git -C "$ROOT" log -1 --format='%h %s')"
