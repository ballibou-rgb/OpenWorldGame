#!/usr/bin/env bash
# Prueft den Linux-Buildserver, holt den UE5-Quellcode und baut die Engine.
# Aufruf: Scripts/engine.sh check|fetch|build|verify
set -euo pipefail
. "$(cd "$(dirname "$0")" && pwd)/env.sh"

# Engine-Version des Projekts. Nur bewusst und fuer alle gemeinsam aendern.
UE_TAG="${UE_TAG:-5.8.4-release}"
UE_REPO="${UE_REPO:-git@github.com:EpicGames/UnrealEngine.git}"

MIN_DISK_GB=200; GOOD_DISK_GB=300

export GIT_TERMINAL_PROMPT=0
export GIT_SSH_COMMAND="${GIT_SSH_COMMAND:-ssh -o BatchMode=yes}"

FAILED=0
ok()   { echo "[ OK ]   $*"; }
warn() { echo "[WARN]   $*"; }
bad()  { echo "[FEHLER] $*"; FAILED=1; }
die()  { echo "[FEHLER] $*" >&2; exit 1; }

no_root() {
  [ "$(id -u)" -ne 0 ] || die "Nicht als root ausfuehren: Unreal verweigert den Start als root."
}

# level IST MINDESTWERT EMPFOHLEN TEXT
level() {
  if   [ "$1" -lt "$2" ]; then bad  "$4: $1 GB (mindestens $2 GB)"
  elif [ "$1" -lt "$3" ]; then warn "$4: $1 GB (empfohlen ab $3 GB)"
  else ok "$4: $1 GB"; fi
}

cmd_check() {
  local cmd parent disk ram swap out libs
  if [ "$(id -u)" -eq 0 ]; then bad "Als root gestartet, bitte normalen Benutzer verwenden"; fi

  if [ "$(uname -m)" = x86_64 ]; then ok "Architektur: x86_64"
  else bad "Architektur: $(uname -m) (x86_64 noetig)"; fi
  ok "System: $(. /etc/os-release && echo "$PRETTY_NAME"), $(nproc) CPU-Threads"

  parent="$UE_DIR"
  while [ ! -d "$parent" ]; do parent="$(dirname "$parent")"; done
  disk="$(df -BG --output=avail "$parent" | tail -1 | tr -dc 0-9)"
  if [ -d "$UE_DIR/.git" ]; then ok "Frei bei $UE_DIR: $disk GB (Quellcode schon vorhanden)"
  else level "$disk" "$MIN_DISK_GB" "$GOOD_DISK_GB" "Frei fuer $UE_DIR"; fi

  # Manche Datenplatten sind so eingehaengt, dass dort keine Programme starten duerfen.
  if [ ! -w "$parent" ]; then bad "Keine Schreibrechte in $parent fuer Benutzer $(id -un)"
  elif findmnt -no OPTIONS -T "$parent" 2>/dev/null | grep -qw noexec; then
    bad "$parent ist mit 'noexec' eingehaengt, dort kann die Engine nicht laufen"
  else ok "Speicherort: $UE_DIR"; fi

  if [ "$LIMIT_MB" -lt "$MIN_LIMIT_MB" ]; then
    bad "Gerade frei: $RAM_MB MB RAM, das reicht nicht einmal fuer eine Aufgabe"
  else
    ok "Gerade frei: $RAM_MB MB RAM. Der Build nutzt hoechstens $LIMIT_MB MB und $OWG_JOBS Aufgabe(n) gleichzeitig"
  fi
  if [ $((LIMIT_MB + LIMIT_SWAP_MB)) -lt "$WANTED_MB" ]; then
    warn "RAM und Auslagerung fuer den Build: $((LIMIT_MB + LIMIT_SWAP_MB)) MB. Unter $WANTED_MB MB koennen grosse Schritte abbrechen."
    echo "           Abhilfe: Scripts/add-swap.sh"
  else
    ok "RAM und Auslagerung fuer den Build: $((LIMIT_MB + LIMIT_SWAP_MB)) MB"
  fi
  if ram_limit_works; then ok "RAM-Grenze greift"
  else
    bad "RAM-Grenze greift nicht. Meldung des Systems:"
    "${RAM_LIMIT[@]}" true 2>&1 | sed 's/^/           /' || true
    if [ "$LIMIT_MODE" = systemd ]; then
      echo "           Abhilfe: sudo loginctl enable-linger $(id -un), dann direkt per SSH als $(id -un) anmelden"
    else
      echo "           Abhilfe: sudo oder doas einrichten und siehe Docs/LINUX.md"
    fi
  fi

  if getconf GNU_LIBC_VERSION >/dev/null 2>&1; then ok "C-Bibliothek: $(getconf GNU_LIBC_VERSION)"
  else bad "Keine glibc gefunden. Mit musl laeuft Unreal nicht."; fi

  for cmd in git curl python3 xz unzip ssh ionice findmnt; do
    if command -v "$cmd" >/dev/null; then ok "Programm: $cmd"
    else bad "Programm fehlt: $cmd (Pakete: siehe Docs/LINUX.md)"; fi
  done
  # Erst ganz einlesen: Mit pipefail wuerde "ldconfig | grep -q" auch bei einem Treffer manchmal scheitern.
  libs="$(PATH="$PATH:/sbin:/usr/sbin" ldconfig -p 2>/dev/null || true)"
  if ! grep -q libicuuc <<<"$libs"; then
    warn "Bibliothek ICU nicht gefunden, die Build-Werkzeuge brauchen sie moeglicherweise (siehe Docs/LINUX.md)"
  fi

  if command -v git >/dev/null; then
    if out="$(git ls-remote --tags "$UE_REPO" "refs/tags/$UE_TAG" 2>&1)"; then
      if grep -q "refs/tags/$UE_TAG" <<<"$out"; then ok "Epic-Repo erreichbar, Tag $UE_TAG vorhanden"
      else bad "Epic-Repo erreichbar, aber Tag $UE_TAG fehlt"; fi
    else
      bad "Kein Zugriff auf $UE_REPO"
      sed 's/^/           /' <<<"$out"
    fi
  fi

  [ "$FAILED" -eq 0 ] || die "Pruefung nicht bestanden, siehe oben."
  echo "Pruefung bestanden."
}

cmd_fetch() {
  no_root
  if [ -d "$UE_DIR/.git" ]; then
    # HEAD muss genau der Projekt-Tag sein, sonst nichts anfassen.
    [ "$(git -C "$UE_DIR" describe --tags --exact-match 2>/dev/null)" = "$UE_TAG" ] ||
      die "$UE_DIR enthaelt nicht $UE_TAG. Bitte pruefen oder UE_DIR anders setzen."
    echo "Quellcode $UE_TAG ist schon da."
  else
    mkdir -p "$(dirname "$UE_DIR")"
    git clone --depth 1 --branch "$UE_TAG" "$UE_REPO" "$UE_DIR"
  fi
  cd "$UE_DIR"
  # In einem Rutsch, damit sudo oder doas nur einmal am Anfang nach dem Passwort fragt
  run_ue bash -ec "./Setup.sh; ./GenerateProjectFiles.sh"
  echo "Fertig. Weiter mit: Scripts/engine.sh build"
}

cmd_build() {
  no_root
  local build="$UE_DIR/Engine/Build/BatchFiles/Linux/Build.sh"
  [ -x "$build" ] || die "Engine fehlt in $UE_DIR. Zuerst: Scripts/engine.sh fetch"
  # In einem Rutsch, damit sudo oder doas nur einmal am Anfang nach dem Passwort fragt
  # shellcheck disable=SC2016
  run_ue bash -ec '
    for target in ShaderCompileWorker UnrealPak UnrealEditor; do
      echo "=== $target ==="
      "$1" "$target" Linux Development -WaitMutex -MaxParallelActions="$2"
    done' _ "$build" "$OWG_JOBS"
  cmd_verify
}

cmd_verify() {
  local bin="$UE_DIR/Engine/Binaries/Linux" f missing
  for f in ShaderCompileWorker UnrealPak UnrealEditor UnrealEditor-Cmd; do
    if [ ! -x "$bin/$f" ]; then bad "Fehlt: $bin/$f"; continue; fi
    missing="$(ldd "$bin/$f" 2>/dev/null | grep 'not found' || true)"
    if [ -n "$missing" ]; then bad "$f: Bibliotheken fehlen"; echo "$missing"
    else ok "$f"; fi
  done
  [ "$FAILED" -eq 0 ] || die "Engine ist nicht vollstaendig."
  echo "Engine $UE_TAG ist einsatzbereit: $UE_DIR"
}

case "${1:-}" in
  check|fetch|build|verify) "cmd_$1" ;;
  *) echo "Aufruf: $0 check|fetch|build|verify" >&2; exit 2 ;;
esac
