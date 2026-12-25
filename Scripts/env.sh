# Wird von den anderen Skripten eingelesen, nicht direkt ausfuehren.
# Speicherort festlegen: echo 'OWG_BASE=/media/raid1/owg' > Scripts/local.env
SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -z "${OWG_BASE:-}" ] && [ -f "$SCRIPTS_DIR/local.env" ]; then
  # shellcheck disable=SC1091
  . "$SCRIPTS_DIR/local.env"
fi
OWG_BASE="${OWG_BASE:-$HOME}"
UE_DIR="${UE_DIR:-$OWG_BASE/UnrealEngine}"

# Nur der gerade freie RAM zaehlt: Auf dem Rechner koennen virtuelle Maschinen und andere Dienste laufen.
RAM_GB="$(awk '/^MemAvailable/{print int($2/1048576)}' /proc/meminfo)"
# Gleichzeitige Compiler: hoechstens einer je 3 GB freiem RAM. Festlegen: OWG_JOBS=4 in Scripts/local.env
if [ -z "${OWG_JOBS:-}" ]; then
  OWG_JOBS=$((RAM_GB / 3))
  if [ "$OWG_JOBS" -gt "$(nproc)" ]; then OWG_JOBS="$(nproc)"; fi
  if [ "$OWG_JOBS" -lt 1 ]; then OWG_JOBS=1; fi
fi

MIN_FREE_GB=12
RESERVE_GB=4
RAM_LIMIT=(systemd-run --user --scope --quiet -p "MemoryMax=$((RAM_GB - RESERVE_GB))G" -p MemorySwapMax=0)

# Prueft, ob Linux die RAM-Grenze wirklich durchsetzt, nicht nur, ob der Befehl angenommen wird.
ram_limit_works() {
  local max
  # shellcheck disable=SC2016
  max="$("${RAM_LIMIT[@]}" sh -c 'cat "/sys/fs/cgroup$(sed -n s/^0:://p /proc/self/cgroup)/memory.max"' 2>/dev/null)" || return 1
  [[ "$max" =~ ^[0-9]+$ ]]
}

# Fuehrt einen Unreal-Befehl mit niedriger Prioritaet und fester RAM-Grenze aus. Wird es eng, bricht nur der
# Build ab, RESERVE_GB bleiben fuer den Rest des Systems. Ohne wirksame Grenze startet nichts.
# Unreal legt grosse Zwischenspeicher im Home-Ordner an, deshalb bekommt es bei eigenem Speicherort dort ein eigenes Home.
run_ue() {
  local home="$HOME" limit=("${RAM_LIMIT[@]}")
  if [ "$OWG_BASE" != "$HOME" ]; then
    home="$OWG_BASE/home"
    mkdir -p "$home"
  fi
  if [ "$RAM_GB" -lt "$MIN_FREE_GB" ]; then
    echo "[FEHLER] Nur $RAM_GB GB RAM frei, noetig sind $MIN_FREE_GB GB. Nichts gestartet." >&2
    return 1
  fi
  if [ "${OWG_LIMITED_OUTSIDE:-}" = 1 ]; then
    limit=() # cloud-build.sh begrenzt schon den ganzen Container
  elif ! ram_limit_works; then
    echo "[FEHLER] Die RAM-Grenze greift auf diesem System nicht. Nichts gestartet." >&2
    return 1
  fi
  "${limit[@]}" nice -n 15 env HOME="$home" "$@"
}
