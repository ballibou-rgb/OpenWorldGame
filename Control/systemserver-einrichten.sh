#!/usr/bin/env bash
# Richtet den Systemserver fuer den eigenen Benutzer ein, ohne root. Aufruf auf jedem Rechner, der Spielserver betreiben soll:
#   Control/systemserver-einrichten.sh ORDNER [ADRESSE_DER_VERWALTUNG]
# Beispiel:                      Control/systemserver-einrichten.sh /media/raid1/owg/server https://konto.uiengine.eu
# Zum Testen ohne Verwaltung:    Control/systemserver-einrichten.sh /media/raid1/owg/test ohne
# Adresse, Ports und Anzahl der Spielserver stehen in der Verwaltung. Den Key fragt er zum Schluss ab und speichert ihn nicht.
# Noch einmal ausgefuehrt, aktualisiert es die Dienste und laesst Einstellungen und Spielserver unveraendert.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
[ "$(id -u)" -ne 0 ] || { echo "Bitte als normaler Benutzer ausfuehren, nicht als root." >&2; exit 1; }
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}/owg/systemserver.json"
UNITS="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
[ -z "${XDG_RUNTIME_DIR:-}" ] && [ -S "/run/user/$(id -u)/bus" ] && export XDG_RUNTIME_DIR="/run/user/$(id -u)"
systemctl --user show-environment >/dev/null 2>&1 || { echo "systemd des Benutzers nicht erreichbar. Direkt per SSH als $(id -un) anmelden, nicht mit su." >&2; exit 1; }

if [ ! -f "$CONFIG" ]; then
  [ $# -ge 1 ] || { sed -n '2,7p' "$0"; exit 2; }
  FOLDER="$(realpath -m "$1")"; CENTRAL="${2:-https://konto.uiengine.eu}"
  [ "$CENTRAL" != ohne ] || CENTRAL=""
  mkdir -p "$(dirname "$CONFIG")" "$FOLDER"
  (umask 077; python3 - "$FOLDER" "$CENTRAL" > "$CONFIG" <<'PY'
import json, sys
print(json.dumps({"ordner": sys.argv[1], "zentrale": sys.argv[2], "min_frei_mb": 3000, "systemd": "user"}, indent=1))
PY
  )
  echo "Einstellungen: $CONFIG"
fi
FOLDER="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["ordner"])' "$CONFIG")"

mkdir -p "$UNITS"
cat > "$UNITS/owg-systemserver.service" <<EOF
[Unit]
Description=OpenWorldGame Systemserver
After=network-online.target

[Service]
ExecStart=/usr/bin/env python3 -B "$ROOT/Control/systemserver.py" "$CONFIG"
Restart=always
RestartSec=5

[Install]
WantedBy=default.target
EOF
cat > "$UNITS/owg-server@.service" <<EOF
# Startet und stoppt nur der Systemserver.
[Unit]
Description=OpenWorldGame Spielserver %i
StartLimitIntervalSec=600
StartLimitBurst=4

[Service]
EnvironmentFile=$FOLDER/instanzen/%i.env
ExecStart="$ROOT/Scripts/run-server.sh"
Restart=on-failure
RestartSec=10
TimeoutStopSec=60
SuccessExitStatus=130 143
MemoryMax=6G
EOF
systemctl --user daemon-reload
systemctl --user enable owg-systemserver >/dev/null 2>&1
systemctl --user restart owg-systemserver
if [ "$(loginctl show-user "$(id -un)" -p Linger --value 2>/dev/null)" != yes ]; then
  echo "Damit er auch ohne Anmeldung laeuft, einmalig: sudo loginctl enable-linger $(id -un)"
fi
for _ in 1 2 3 4 5 6 7 8 9 10; do
  if OWG_AGENT="$CONFIG" "$ROOT/Control/owgctl" liste >/dev/null 2>&1; then
    echo "Der Systemserver ist eingerichtet."
    [ -z "$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["zentrale"])' "$CONFIG")" ] || OWG_AGENT="$CONFIG" "$ROOT/Control/owgctl" key
    OWG_AGENT="$CONFIG" "$ROOT/Control/owgctl" liste
    exit 0
  fi
  sleep 1
done
echo "Der Systemserver antwortet nicht:" >&2
journalctl --user -u owg-systemserver -n 20 --no-pager >&2
exit 1
