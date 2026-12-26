#!/usr/bin/env bash
# Baut und packt den Linux-Server oder Linux-Client nach Dist/.
# Aufruf: Scripts/build.sh server|client
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
. "$ROOT/Scripts/env.sh"

case "${1:-}" in
  server) ARGS=(-server -noclient -serverplatform=Linux -serverconfig=Development -target=OpenWorldGameServer) ;;
  client) ARGS=(-client -platform=Linux -clientconfig=Development -target=OpenWorldGameClient) ;;
  *) echo "Aufruf: $0 server|client" >&2; exit 2 ;;
esac

if [ "$1" = client ] && [ ! -d "$ROOT/Content/OWG/World" ]; then
  echo "Hinweis: Ohne Scripts/import-textures.sh bekommt der Client nur einfarbige Boeden."
fi
if [ "$1" = client ] && [ ! -d "$ROOT/Content/OWG/Nature" ]; then
  echo "Hinweis: Ohne Scripts/import-nature.sh bekommt der Client Zylinder und Kugeln statt Baeumen und Felsen."
fi

echo "Baue mit $OWG_JOBS Aufgabe(n) gleichzeitig, hoechstens $LIMIT_MB MB RAM und $LIMIT_SWAP_MB MB Auslagerung"
LOG="$ROOT/Dist/build-$1.log"
mkdir -p "$ROOT/Dist"
if ! run_ue "$UE_DIR/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$ROOT/OpenWorldGame.uproject" "${ARGS[@]}" \
  -build -cook -stage -pak -archive -archivedirectory="$ROOT/Dist" \
  -ubtargs="-MaxParallelActions=$OWG_JOBS" -unattended -utf8output 2>&1 | tee "$LOG"; then
  echo
  echo "=== Build fehlgeschlagen (alles in $LOG)"
  "$ROOT/Scripts/build-errors.sh" "$1"
  exit 1
fi
if [ "$1" = client ]; then
  install -m 755 "$ROOT/Scripts/spielstart.sh" "$ROOT/Dist/LinuxClient/spielstart.sh"
fi
echo "Fertig: $ROOT/Dist"
