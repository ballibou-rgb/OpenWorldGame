#!/usr/bin/env bash
# Baut den Linux-Server auf einem gemieteten Ubuntu- oder Debian-Server und startet ihn zur Probe.
# Als root ausfuehren, vorher: docker login ghcr.io. Ergebnis: Dist/openworldgame-server.tar.gz
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IMAGE="${IMAGE:-ghcr.io/epicgames/unreal-engine:dev-slim-5.8.4}"
[ ! -f "$ROOT/Scripts/local.env" ] || . "$ROOT/Scripts/local.env"
WORK="${WORK:-${OWG_BASE:-/opt}/owg-build}"
OUT="$ROOT/Dist"

[ "$(id -u)" -eq 0 ] || { echo "Bitte als root ausfuehren." >&2; exit 1; }
command -v docker >/dev/null || { echo "Docker fehlt: apt install -y docker.io" >&2; exit 1; }
ram="$(awk '/^MemTotal/{print int($2/1048576)}' /proc/meminfo)"
[ "$ram" -ge 15 ] || { echo "Nur $ram GB RAM, noetig sind mindestens 16 GB." >&2; exit 1; }

echo "=== 1/3 Engine laden ($IMAGE)"
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
  docker pull "$IMAGE"
fi

echo "=== 2/3 Server bauen"
# Im Image arbeitet ein normaler Benutzer (UID 1000), deshalb eine eigene Arbeitskopie fuer ihn.
# Intermediate bleibt stehen, damit der naechste Build schneller geht.
mkdir -p "$WORK" "$OUT"
rm -rf "$WORK"/{Config,Content,Scripts,Source,Dist}
git -C "$ROOT" archive HEAD | tar -x -C "$WORK"
chown -R 1000:1000 "$WORK"
# Der Container bekommt eine feste RAM-Grenze, 4 GB bleiben fuer den Rest des Systems.
free_gb="$(awk '/^MemAvailable/{print int($2/1048576)}' /proc/meminfo)"
[ "$free_gb" -ge 14 ] || { echo "Nur $free_gb GB RAM frei, noetig sind mindestens 14 GB." >&2; exit 1; }
limit="$((free_gb - 4))g"
in_container() { docker run --rm --memory "$limit" --memory-swap "$limit" -e OWG_LIMITED_OUTSIDE=1 -v "$WORK:/project" -w /project "$IMAGE" bash -c "$1"; }
in_container 'UE_DIR=/home/ue4/UnrealEngine Scripts/build.sh server' 2>&1 | tee "$OUT/build.log"

echo "=== 3/3 Probestart (60 Sekunden)"
in_container 'timeout --signal=INT --kill-after=20 60 Scripts/run-server.sh' 2>&1 | tee "$OUT/server.log" || true
grep -q "Welt bereit" "$OUT/server.log" ||
  { echo "Server gebaut, aber nicht richtig gestartet. Siehe $OUT/server.log" >&2; exit 1; }

tar -czf "$OUT/openworldgame-server.tar.gz" -C "$WORK" Dist/LinuxServer Scripts Deploy
echo "Fertig: $OUT/openworldgame-server.tar.gz"
