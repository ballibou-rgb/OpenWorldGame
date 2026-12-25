#!/usr/bin/env bash
# Startet einen Befehl mit fester RAM-Grenze ueber cgroups, fuer Systeme ohne systemd (z. B. Gentoo mit OpenRC).
# Wird von env.sh ueber sudo oder doas aufgerufen. Root ist nur zum Setzen der Grenze noetig,
# der Befehl selbst laeuft als der angegebene Benutzer.
# Aufruf: with-limit.sh UID GID RAM_MB SWAP_MB BEFEHL...
set -euo pipefail
[ "$(id -u)" -eq 0 ] || { echo "with-limit.sh braucht root." >&2; exit 1; }
[ $# -ge 5 ] || { echo "Aufruf: $0 UID GID RAM_MB SWAP_MB BEFEHL..." >&2; exit 2; }
user="$1"; group="$2"; ram=$(($3 * 1048576)); swap=$(($4 * 1048576)); shift 4
ROOT="${CGROUP_ROOT:-/sys/fs/cgroup}"
fail() { echo "RAM-Grenze nicht moeglich: $*" >&2; exit 1; }

if [ -f "$ROOT/cgroup.controllers" ]; then
  # cgroup v2
  grep -qw memory "$ROOT/cgroup.controllers" || fail "Der Kernel bietet keine Speicherbegrenzung (CONFIG_MEMCG)."
  base="$ROOT"
  echo +memory > "$ROOT/cgroup.subtree_control"
  echo +cpu > "$ROOT/cgroup.subtree_control" 2>/dev/null || true
elif [ -f "$ROOT/memory/memory.limit_in_bytes" ]; then
  # cgroup v1 oder gemischt
  base="$ROOT/memory"
else
  fail "Unter $ROOT gibt es keine Speicherbegrenzung. Unter OpenRC: rc_cgroup_mode=\"unified\" in /etc/rc.conf, Dienst cgroups starten."
fi

# Reste frueherer Laeufe. rmdir entfernt nur leere, also beendete Gruppen.
rmdir "$base"/owg-build.* 2>/dev/null || true
cg="$base/owg-build.$$"
mkdir "$cg"
if [ "$base" = "$ROOT" ]; then
  echo "$ram" > "$cg/memory.max"
  # Fehlt ohne Auslagerung im Kernel, dann gibt es auch nichts zu begrenzen.
  if [ -f "$cg/memory.swap.max" ]; then echo "$swap" > "$cg/memory.swap.max"; fi
  if [ -f "$cg/cpu.weight" ]; then echo 20 > "$cg/cpu.weight"; fi
  limit="$(cat "$cg/memory.max")"
else
  echo "$ram" > "$cg/memory.limit_in_bytes"
  if [ -f "$cg/memory.memsw.limit_in_bytes" ]; then echo $((ram + swap)) > "$cg/memory.memsw.limit_in_bytes"; fi
  limit="$(cat "$cg/memory.limit_in_bytes")"
fi
[ "$limit" -le "$ram" ] || fail "Der Kernel hat die Grenze nicht uebernommen."
echo $$ > "$cg/cgroup.procs"
grep -q "owg-build.$$" /proc/self/cgroup || [ -n "${CGROUP_ROOT:-}" ] || fail "Der Befehl ist nicht in der begrenzten Gruppe."

# Root-Rechte abgeben. Mit Python statt setpriv, das Gentoo nicht immer mitinstalliert.
exec python3 -I -c '
import os, pwd, sys
uid, gid = int(sys.argv[1]), int(sys.argv[2])
os.initgroups(pwd.getpwuid(uid).pw_name, gid)
os.setgid(gid)
os.setuid(uid)
os.execvp(sys.argv[3], sys.argv[3:])
' "$user" "$group" "$@"
