#!/usr/bin/env bash
# Startet eine Server-Instanz. Mehrere Instanzen: je eigener PORT.
# Beispiel: PORT=7778 EPOCH_MODE=Fixed EPOCH=Epoch.Norse MAX_PLAYERS=8 Scripts/run-server.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SERVER="${SERVER_DIR:-$ROOT/Dist/LinuxServer}/OpenWorldGameServer.sh"
[ -f "$SERVER" ] || { echo "Server fehlt: $SERVER. Zuerst: Scripts/build.sh server" >&2; exit 1; }

PORT="${PORT:-7777}"
ARGS=(-log -port="$PORT" -LOG="Server-$PORT.log")
[ -z "${EPOCH_MODE:-}" ]  || ARGS+=(-OWGEpochMode="$EPOCH_MODE")
[ -z "${EPOCH:-}" ]       || ARGS+=(-OWGEpoch="$EPOCH")
[ -z "${MAX_PLAYERS:-}" ] || ARGS+=(-OWGMaxPlayers="$MAX_PLAYERS")
exec bash "$SERVER" "${ARGS[@]}" "$@"
