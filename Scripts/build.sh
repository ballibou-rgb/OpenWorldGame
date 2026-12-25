#!/usr/bin/env bash
# Baut und packt den Linux-Server oder Linux-Client nach Dist/.
# Aufruf: UE_DIR=/pfad/zur/engine Scripts/build.sh server|client
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
UE_DIR="${UE_DIR:-$HOME/UnrealEngine}"

case "${1:-}" in
  server) ARGS=(-server -noclient -serverplatform=Linux -serverconfig=Development -target=OpenWorldGameServer) ;;
  client) ARGS=(-client -platform=Linux -clientconfig=Development -target=OpenWorldGameClient) ;;
  *) echo "Aufruf: $0 server|client" >&2; exit 2 ;;
esac

exec "$UE_DIR/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$ROOT/OpenWorldGame.uproject" "${ARGS[@]}" \
  -build -cook -stage -pak -archive -archivedirectory="$ROOT/Dist" \
  -unattended -utf8output
