#!/usr/bin/env bash
# Startet eine Server-Instanz. Mehrere Instanzen: je eigener PORT, daraus folgt auch eine eigene Welt.
# Beispiel: PORT=7778 EPOCH_MODE=Fixed EPOCH=Norse MAX_PLAYERS=8 RESOURCE_MULTIPLIER=2 Scripts/run-server.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SERVER_DIR="${SERVER_DIR:-$ROOT/Dist/LinuxServer}"
SERVER="$SERVER_DIR/OpenWorldGameServer.sh"
BINARY="$SERVER_DIR/OpenWorldGame/Binaries/Linux/OpenWorldGameServer"
[ -f "$SERVER" ] || { echo "Server fehlt: $SERVER. Zuerst: Scripts/build.sh server" >&2; exit 1; }

PORT="${PORT:-7777}"
# Ohne Agent und Zentrale gibt es keine Key-Pruefung: Entwicklermodus, nur zum Testen.
DEV=(); [ "${OWG_LOGIN:-}" = ticket ] || DEV=(-OWGDev)
# Spielstaende liegen ausserhalb von Dist, damit ein neuer Build sie nicht loescht.
ARGS=("${DEV[@]}" -log -port="$PORT" -LOG="Server-$PORT.log"
  -OWGWorld="${WORLD:-Land-$PORT}" -OWGSaveDir="${DATA_DIR:-$ROOT/ServerData}")
# Hat der Rechner mehrere Netze, antwortet er sonst womoeglich von einer anderen Adresse, und der Client verwirft die Antwort.
[ -z "${BIND_IP:-}" ]         || ARGS+=(-multihome="$BIND_IP")
[ -z "${EPOCH_MODE:-}" ]  || ARGS+=(-OWGEpochMode="$EPOCH_MODE")
[ -z "${EPOCH:-}" ]       || ARGS+=(-OWGEpoch="$EPOCH")
[ -z "${MAX_PLAYERS:-}" ] || ARGS+=(-OWGMaxPlayers="$MAX_PLAYERS")
[ -z "${RESOURCE_MULTIPLIER:-}" ] || ARGS+=(-OWGResourceMultiplier="$RESOURCE_MULTIPLIER")
[ -z "${WORLD_CODE:-}" ]      || ARGS+=(-OWGWorldCode="$WORLD_CODE")
[ -z "${PVP:-}" ]             || ARGS+=(-OWGPvp="$PVP")
[ -z "${WAR_DELAY_MINUTES:-}" ] || ARGS+=(-OWGWarDelayMinutes="$WAR_DELAY_MINUTES")
[ -z "${MAX_PROFESSIONS:-}" ] || ARGS+=(-OWGMaxProfessions="$MAX_PROFESSIONS")
[ -z "${DAY_MINUTES:-}" ]     || ARGS+=(-OWGDayMinutes="$DAY_MINUTES")
[ -z "${DAYS_PER_SEASON:-}" ] || ARGS+=(-OWGDaysPerSeason="$DAYS_PER_SEASON")
# Direkt starten, damit ein Stopp-Signal von systemd, OpenRC oder Strg+C beim Server selbst ankommt und er noch speichert.
if [ -f "$BINARY" ]; then
  chmod +x "$BINARY" 2>/dev/null || true
  exec "$BINARY" OpenWorldGame "${ARGS[@]}" "$@"
fi
exec bash "$SERVER" "${ARGS[@]}" "$@"
