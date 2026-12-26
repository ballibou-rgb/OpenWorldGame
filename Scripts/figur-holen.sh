#!/usr/bin/env bash
# Kopiert die Beispielfiguren von Unreal (Manny und Quinn, mit Skelett und Animationen) aus der Engine ins Projekt,
# nach Content/Characters. Einmal vor dem Client-Build. Ohne sie zeigt das Spiel Zylinder. Mehr dazu: Docs/FIGUR.md
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/Scripts/env.sh"
TARGET="$ROOT/Content/Characters/Mannequins"
NEEDED=(Meshes/SKM_Manny_Simple.uasset Meshes/SKM_Quinn_Simple.uasset Anims/Unarmed/ABP_Unarmed.uasset)

complete() { local file; for file in "${NEEDED[@]}"; do [ -f "$1/$file" ] || return 1; done; }

if complete "$TARGET"; then echo "Fertig: Figuren sind schon da."; exit 0; fi
while IFS= read -r mesh; do
  source_dir="$(dirname "$(dirname "$mesh")")"
  if complete "$source_dir"; then
    mkdir -p "$TARGET"
    cp -r "$source_dir/." "$TARGET/"
    echo "Fertig: Figuren kopiert, $(du -sh "$TARGET" | cut -f1) in Content/Characters"
    exit 0
  fi
  echo "Unvollstaendig: $source_dir" >&2
done < <(find "$UE_DIR/Templates" "$UE_DIR/Samples" -name SKM_Manny_Simple.uasset 2>/dev/null)
echo "Hinweis: keine vollstaendigen Figuren in $UE_DIR gefunden, das Spiel zeigt weiter Zylinder. Bitte diese Ausgabe schicken:" >&2
find "$UE_DIR/Templates" "$UE_DIR/Samples" \( -name 'SKM_*' -o -name 'ABP_*' \) 2>/dev/null | head -n 20 >&2
exit 1
