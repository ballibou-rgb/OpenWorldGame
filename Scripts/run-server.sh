#!/usr/bin/env bash
# Startet eine Server-Instanz. Mehrere Instanzen: je eigener PORT, daraus folgt auch eine eigene Welt.
# Beispiel: PORT=7778 EPOCH_MODE=Fixed EPOCH=Norse MAX_PLAYERS=8 RESOURCE_MULTIPLIER=2 Scripts/run-server.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SERVER="${SERVER_DIR:-$ROOT/Dist/LinuxServer}/OpenWorldGameServer.sh"
[ -f "$SERVER" ] || { echo "Server fehlt: $SERVER. Zuerst: Scripts/build.sh server" >&2; exit 1; }

PORT="${PORT:-7777}"
# Spielstaende liegen ausserhalb von Dist, damit ein neuer Build sie nicht loescht.
ARGS=(-log -port="$PORT" -LOG="Server-$PORT.log"
  -OWGWorld="${WORLD:-World-$PORT}" -OWGSaveDir="${DATA_DIR:-$ROOT/ServerData}")
[ -z "${EPOCH_MODE:-}" ]  || ARGS+=(-OWGEpochMode="$EPOCH_MODE")
[ -z "${EPOCH:-}" ]       || ARGS+=(-OWGEpoch="$EPOCH")
[ -z "${MAX_PLAYERS:-}" ] || ARGS+=(-OWGMaxPlayers="$MAX_PLAYERS")
[ -z "${RESOURCE_MULTIPLIER:-}" ] || ARGS+=(-OWGResourceMultiplier="$RESOURCE_MULTIPLIER")
[ -z "${PVP:-}" ]             || ARGS+=(-OWGPvp="$PVP")
[ -z "${DAY_MINUTES:-}" ]     || ARGS+=(-OWGDayMinutes="$DAY_MINUTES")
[ -z "${DAYS_PER_SEASON:-}" ] || ARGS+=(-OWGDaysPerSeason="$DAYS_PER_SEASON")
exec bash "$SERVER" "${ARGS[@]}" "$@"
