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

run_ue "$UE_DIR/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$ROOT/OpenWorldGame.uproject" "${ARGS[@]}" \
  -build -cook -stage -pak -archive -archivedirectory="$ROOT/Dist" \
  -unattended -utf8output
