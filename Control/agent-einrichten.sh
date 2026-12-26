#!/usr/bin/env bash
# Richtet den Agent fuer den eigenen Benutzer ein, ohne root. Aufruf auf jedem Rechner, der Spielserver betreibt:
#   Control/agent-einrichten.sh ORDNER [BIND_IP] [ADRESSE_DER_ZENTRALE]
# Beispiel nur fuer diesen Rechner:   Control/agent-einrichten.sh /media/raid1/owg/server 10.10.1.1
# Mit Zentrale:                       Control/agent-einrichten.sh /srv/owg 203.0.113.5 https://konto.example.com
# Noch einmal ausgefuehrt, aktualisiert es die Dienste und laesst Einstellungen und Server unveraendert.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
[ "$(id -u)" -ne 0 ] || { echo "Bitte als normaler Benutzer ausfuehren, nicht als root." >&2; exit 1; }
CONFIG="${XDG_CONFIG_HOME:-$HOME/.config}/owg/agent.json"
UNITS="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"
[ -z "${XDG_RUNTIME_DIR:-}" ] && [ -S "/run/user/$(id -u)/bus" ] && export XDG_RUNTIME_DIR="/run/user/$(id -u)"
systemctl --user show-environment >/dev/null 2>&1 || { echo "systemd des Benutzers nicht erreichbar. Direkt per SSH als $(id -un) anmelden, nicht mit su." >&2; exit 1; }

if [ ! -f "$CONFIG" ]; then
  [ $# -ge 1 ] || { sed -n '2,6p' "$0"; exit 2; }
  FOLDER="$(realpath -m "$1")"; BIND="${2:-}"; CENTRAL="${3:-}"; TOKEN=""
  if [ -n "$CENTRAL" ]; then
    read -rsp "Kennzeichen dieses Rechners (aus der Verwaltung der Zentrale): " TOKEN; echo
  fi
  mkdir -p "$(dirname "$CONFIG")" "$FOLDER"
  (umask 077; OWG_TOKEN="$TOKEN" python3 - "$FOLDER" "$BIND" "$CENTRAL" > "$CONFIG" <<'PY'
import json, os, sys
folder, bind, central = sys.argv[1:]
print(json.dumps({"ordner": folder, "bind_ip": bind, "ports": [7777, 7876], "min_frei_mb": 3000, "systemd": "user",
                  "zentrale": central, "kennzeichen": os.environ["OWG_TOKEN"]}, indent=1))
PY
  )
  echo "Einstellungen: $CONFIG"
fi
FOLDER="$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["ordner"])' "$CONFIG")"

mkdir -p "$UNITS"
cat > "$UNITS/owg-agent.service" <<EOF
[Unit]
Description=OpenWorldGame Agent
After=network-online.target

[Service]
ExecStart=/usr/bin/env python3 -B "$ROOT/Control/agent.py" "$CONFIG"
Restart=always
RestartSec=5

[Install]
WantedBy=default.target
EOF
cat > "$UNITS/owg-server@.service" <<EOF
# Startet und stoppt nur der Agent. Bedienung: $ROOT/Control/owgctl
[Unit]
Description=OpenWorldGame Server %i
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
systemctl --user enable owg-agent >/dev/null 2>&1
systemctl --user restart owg-agent
if [ "$(loginctl show-user "$(id -un)" -p Linger --value 2>/dev/null)" != yes ]; then
  echo "Damit die Server auch ohne Anmeldung laufen, einmalig: sudo loginctl enable-linger $(id -un)"
fi
for _ in 1 2 3 4 5 6 7 8 9 10; do
  if OWG_AGENT="$CONFIG" "$ROOT/Control/owgctl" liste >/dev/null 2>&1; then
    echo "Agent laeuft."; OWG_AGENT="$CONFIG" "$ROOT/Control/owgctl" liste; exit 0
  fi
  sleep 1
done
echo "Der Agent antwortet nicht:" >&2
journalctl --user -u owg-agent -n 20 --no-pager >&2
exit 1
