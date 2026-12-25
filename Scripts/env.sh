# Wird von den anderen Skripten eingelesen, nicht direkt ausfuehren.
# Speicherort festlegen: echo 'OWG_BASE=/media/raid1/owg' > Scripts/local.env
SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -z "${OWG_BASE:-}" ] && [ -f "$SCRIPTS_DIR/local.env" ]; then
  # shellcheck disable=SC1091
  . "$SCRIPTS_DIR/local.env"
fi
OWG_BASE="${OWG_BASE:-$HOME}"
UE_DIR="${UE_DIR:-$OWG_BASE/UnrealEngine}"

# Nur was gerade frei ist, zaehlt: Auf dem Rechner koennen virtuelle Maschinen und andere Dienste laufen.
RAM_MB="$(awk '/^MemAvailable/{print int($2/1024)}' /proc/meminfo)"
SWAP_MB="$(awk '/^SwapFree/{print int($2/1024)}' /proc/meminfo)"
# Ein Viertel des freien RAM bleibt unangetastet, mindestens 1 GB und hoechstens 4 GB.
RESERVE_MB=$((RAM_MB / 4))
if [ "$RESERVE_MB" -lt 1024 ]; then RESERVE_MB=1024; fi
if [ "$RESERVE_MB" -gt 4096 ]; then RESERVE_MB=4096; fi
LIMIT_MB=$((RAM_MB - RESERVE_MB))
# Vom Auslagerungsspeicher bleibt immer 1 GB fuer den Rest des Systems.
LIMIT_SWAP_MB=$((SWAP_MB > 1024 ? SWAP_MB - 1024 : 0))
MIN_LIMIT_MB=2048
# So viel brauchen die groessten Schritte zusammen (RAM und Auslagerung), grob geschaetzt
WANTED_MB=16384

# Gleichzeitige Compiler: einer je 3 GB, mindestens einer. Festlegen: OWG_JOBS=2 in Scripts/local.env
if [ -z "${OWG_JOBS:-}" ]; then
  OWG_JOBS=$((LIMIT_MB / 3072))
  if [ "$OWG_JOBS" -gt "$(nproc)" ]; then OWG_JOBS="$(nproc)"; fi
  if [ "$OWG_JOBS" -lt 1 ]; then OWG_JOBS=1; fi
fi

if [ -d /run/systemd/system ]; then
  # Debian, Ubuntu, Gentoo mit systemd. Nach "su" oder in einer alten tmux-Sitzung fehlt der Weg zum systemd des Benutzers.
  LIMIT_MODE=systemd
  if [ -z "${XDG_RUNTIME_DIR:-}" ] && [ -S "/run/user/$(id -u)/bus" ]; then
    export XDG_RUNTIME_DIR="/run/user/$(id -u)"
  fi
  RAM_LIMIT=(systemd-run --user --scope --quiet -p "MemoryMax=${LIMIT_MB}M" -p "MemorySwapMax=${LIMIT_SWAP_MB}M"
    -p CPUWeight=20 -p IOWeight=20)
else
  # Gentoo mit OpenRC und andere: Grenze direkt im Kernel setzen, dafuer ist einmal root noetig.
  LIMIT_MODE=cgroup
  RAM_LIMIT=("$SCRIPTS_DIR/with-limit.sh" "$(id -u)" "$(id -g)" "$LIMIT_MB" "$LIMIT_SWAP_MB")
  if [ "$(id -u)" -ne 0 ]; then
    if command -v sudo >/dev/null; then RAM_LIMIT=(sudo -- "${RAM_LIMIT[@]}")
    elif command -v doas >/dev/null; then RAM_LIMIT=(doas -- "${RAM_LIMIT[@]}")
    else RAM_LIMIT=(false); fi
  fi
fi

# Prueft, ob Linux die RAM-Grenze wirklich durchsetzt, nicht nur, ob der Befehl angenommen wird.
ram_limit_works() {
  if [ "$LIMIT_MODE" = cgroup ]; then
    # with-limit.sh prueft die Grenze selbst und startet sonst nichts.
    "${RAM_LIMIT[@]}" true
    return
  fi
  local max
  # shellcheck disable=SC2016
  max="$("${RAM_LIMIT[@]}" sh -c 'cat "/sys/fs/cgroup$(sed -n s/^0:://p /proc/self/cgroup)/memory.max"' 2>/dev/null)" || return 1
  [[ "$max" =~ ^[0-9]+$ ]]
}

# Fuehrt einen Unreal-Befehl mit niedriger Prioritaet und fester RAM-Grenze aus. Wird es eng, bricht nur der
# Build ab, die Reserve bleibt fuer den Rest des Systems. Ohne wirksame Grenze startet nichts.
# Unreal legt grosse Zwischenspeicher im Home-Ordner an, deshalb bekommt es bei eigenem Speicherort dort ein eigenes Home.
run_ue() {
  local home="$HOME" limit=("${RAM_LIMIT[@]}")
  if [ "$OWG_BASE" != "$HOME" ]; then
    home="$OWG_BASE/home"
    mkdir -p "$home"
  fi
  if [ "$LIMIT_MB" -lt "$MIN_LIMIT_MB" ]; then
    echo "[FEHLER] Nur $RAM_MB MB RAM frei, das reicht nicht einmal fuer eine Aufgabe. Nichts gestartet." >&2
    return 1
  fi
  if [ "${OWG_LIMITED_OUTSIDE:-}" = 1 ]; then
    limit=() # cloud-build.sh begrenzt schon den ganzen Container
  elif ! ram_limit_works; then
    echo "[FEHLER] Die RAM-Grenze greift auf diesem System nicht. Nichts gestartet." >&2
    return 1
  fi
  "${limit[@]}" nice -n 19 ionice -c 3 \
    env HOME="$home" PATH="$PATH" LANG="${LANG:-C.UTF-8}" TERM="${TERM:-dumb}" "$@"
}
