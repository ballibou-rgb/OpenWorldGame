#!/usr/bin/env bash
# Wandelt Baeume, Felsen und Pflanzen aus Tools/models/natur in Unreal-Dateien um (Content/OWG/Nature), dazu die mit ComfyUI erzeugten
# Bauteile aus Tools/models/bauteile, falls es sie gibt (Content/OWG/Props). Einmal vor dem Client-Build ausfuehren
# und wieder, wenn sich dort etwas geaendert hat. Ohne sie zeigt das Spiel Zylinder und Kugeln.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/Scripts/env.sh"
EDITOR="$UE_DIR/Engine/Binaries/Linux/UnrealEditor-Cmd"
[ -x "$EDITOR" ] || { echo "Editor fehlt: $EDITOR. Zuerst: Scripts/engine.sh build" >&2; exit 1; }

RESULT="$ROOT/Dist/import-nature.ok"
LOG="$ROOT/Dist/import-nature.log"
mkdir -p "$ROOT/Dist"
rm -f "$RESULT"
echo "Starte Unreal ohne Fenster, das kann eine Weile dauern. Protokoll: $LOG"
run_ue OWG_MODELS="$ROOT/Tools/models" OWG_RESULT="$RESULT" \
  "$EDITOR" "$ROOT/OpenWorldGame.uproject" -run=pythonscript -script="$ROOT/Tools/models/import_unreal.py" \
  -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nullrhi -nosplash -stdout -utf8output >"$LOG" 2>&1 || true
if [ ! -f "$RESULT" ]; then
  echo "=== Import fehlgeschlagen (alles in $LOG)" >&2
  grep -E "OWG:|LogPython: Error|Fatal error|Assertion failed" "$LOG" | head -n 20 >&2 || tail -n 20 "$LOG" >&2
  exit 1
fi
grep -E "OWG:.*(ohne|:.*:)" "$LOG" | sed 's/^.*OWG:/Hinweis:/' | sort -u | head -n 10 || true
echo "Fertig: $(cat "$RESULT") in Content/OWG"
rm -f "$RESULT"
# Merkt sich, aus welchen Vorlagen das entstand, damit ./grafik-push und ./grafik-pull wissen, ob es noch passt.
"$ROOT/Scripts/grafik-tausch.sh" stempel || true
