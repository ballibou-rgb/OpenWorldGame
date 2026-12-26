#!/usr/bin/env bash
# Laedt die Texturen fuer Boeden und Bauteile, wandelt sie in Unreal-Dateien um und legt das Wasser an (Content/OWG/World). Einmal vor dem Client-Build ausfuehren und
# wieder, wenn sich in Tools/textures , bei "Ground" in Biomes.json oder "Surface" in Buildables.json etwas geaendert hat. Ohne sie zeigt das Spiel einfarbige Boeden.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/Scripts/env.sh"
EDITOR="$UE_DIR/Engine/Binaries/Linux/UnrealEditor-Cmd"
[ -x "$EDITOR" ] || { echo "Editor fehlt: $EDITOR. Zuerst: Scripts/engine.sh build" >&2; exit 1; }

TEXTURES="$OWG_BASE/texturen"
RESULT="$ROOT/Dist/import-textures.ok"
NAMES="$(python3 - "$ROOT/Content/OWG/Data/Biomes.json" <<'PY'
import json, sys
names = {row[field] for row in json.load(open(sys.argv[1], encoding="utf-8")) for field in ("Ground", "Shore")} - {"None"}
print(*sorted(names | {"Ground_Snow", "Ground_Sand", "Ground_Mud", "Rock_Granite"}))
PY
)"
WALLS="$(python3 - "$ROOT/Content/OWG/Data/Buildables.json" <<'PY'
import json, sys
rows = json.load(open(sys.argv[1], encoding="utf-8"))
print(*sorted({name for row in rows for name in (row["Surface"], *row["EpochSurface"].values())} - {"None"}))
PY
)"
# shellcheck disable=SC2086
"$ROOT/Tools/textures/fototexturen.py" --out "$TEXTURES" --only $NAMES $WALLS

LOG="$ROOT/Dist/import-textures.log"
mkdir -p "$ROOT/Dist"
rm -f "$RESULT"
echo "Starte Unreal ohne Fenster, das dauert einige Minuten. Protokoll: $LOG"
run_ue OWG_TEXTURES="$TEXTURES" OWG_TEXTURE_NAMES="$NAMES" OWG_WALL_NAMES="$WALLS" OWG_OWN_TEXTURES="$ROOT/Tools/textures/eigene" OWG_RESULT="$RESULT" \
  "$EDITOR" "$ROOT/OpenWorldGame.uproject" -run=pythonscript -script="$ROOT/Tools/textures/import_unreal.py" \
  -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nullrhi -nosplash -stdout -utf8output >"$LOG" 2>&1 || true
# Unreal meldet manchmal Fehler, die nichts mit uns zu tun haben. Es zaehlt, ob das Skript bis zum Ende gekommen ist.
if [ ! -f "$RESULT" ]; then
  echo "=== Import fehlgeschlagen (alles in $LOG)" >&2
  grep -E "OWG:|LogPython: Error|Fatal error|Assertion failed" "$LOG" | head -n 20 >&2 || tail -n 20 "$LOG" >&2
  exit 1
fi
grep -E "OWG:.*fehl" "$LOG" | sed 's/^.*OWG:/Hinweis:/' | sort -u || true
rm -f "$RESULT"
echo "Fertig: $(ls "$ROOT/Content/OWG/World" | wc -l) Dateien in Content/OWG/World"
