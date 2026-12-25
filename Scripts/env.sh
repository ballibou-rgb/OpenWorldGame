# Wird von den anderen Skripten eingelesen, nicht direkt ausfuehren.
# Speicherort festlegen: echo 'OWG_BASE=/media/raid1/owg' > Scripts/local.env
SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -z "${OWG_BASE:-}" ] && [ -f "$SCRIPTS_DIR/local.env" ]; then
  # shellcheck disable=SC1091
  . "$SCRIPTS_DIR/local.env"
fi
OWG_BASE="${OWG_BASE:-$HOME}"
UE_DIR="${UE_DIR:-$OWG_BASE/UnrealEngine}"

RAM_GB="$(awk '/^MemTotal/{print int($2/1048576)}' /proc/meminfo)"
# Gleichzeitige Compiler: hoechstens einer je 3 GB RAM. Festlegen: OWG_JOBS=4 in Scripts/local.env
if [ -z "${OWG_JOBS:-}" ]; then
  OWG_JOBS=$((RAM_GB / 3))
  if [ "$OWG_JOBS" -gt "$(nproc)" ]; then OWG_JOBS="$(nproc)"; fi
  if [ "$OWG_JOBS" -lt 1 ]; then OWG_JOBS=1; fi
fi

# Fuehrt einen Unreal-Befehl mit niedriger Prioritaet aus, damit der Rechner per SSH erreichbar bleibt.
# Wo systemd es erlaubt, bleiben zusaetzlich 2 GB RAM fuer das System frei: Wird es eng, bricht nur der Build ab.
# Unreal legt grosse Zwischenspeicher im Home-Ordner an, deshalb bekommt es bei eigenem Speicherort dort ein eigenes Home.
run_ue() {
  local home="$HOME" limit=()
  if [ "$OWG_BASE" != "$HOME" ]; then
    home="$OWG_BASE/home"
    mkdir -p "$home"
  fi
  if [ "$RAM_GB" -gt 4 ]; then
    limit=(systemd-run --user --scope --quiet -p "MemoryMax=$((RAM_GB - 2))G" -p MemorySwapMax=8G)
    if ! "${limit[@]}" true 2>/dev/null; then
      echo "Hinweis: RAM-Grenze nicht verfuegbar, es gilt nur die Begrenzung auf $OWG_JOBS Aufgaben." >&2
      limit=()
    fi
  fi
  "${limit[@]}" nice -n 15 env HOME="$home" "$@"
}
