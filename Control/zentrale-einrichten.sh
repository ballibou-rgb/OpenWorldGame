#!/usr/bin/env bash
# Richtet die Zentrale auf einem eigenen Linux-Server ein (Debian oder Ubuntu, als root). Vorher muss die Adresse auf ihn zeigen.
#   sudo Control/zentrale-einrichten.sh konto.example.com [PFAD/servers.json]
# Mit Pfad uebernimmt die Zentrale eine vorhandene Serverliste: Sie liest sie ein und schreibt sie danach selbst. Das Original bleibt als .alt liegen.
# Laeuft dort schon ein Webserver, bleibt er unangetastet. Das Skript zeigt dann nur, was in seine Einstellungen gehoert.
# Sonst kommt Caddy dazu und holt das HTTPS-Zertifikat selbst. Noch einmal ausgefuehrt, aktualisiert es nur das Programm.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
[ "$(id -u)" -eq 0 ] || { echo "Bitte mit sudo ausfuehren." >&2; exit 1; }
DOMAIN="${1:-}"; LIST="${2:-}"
[[ "$DOMAIN" =~ ^[a-z0-9.-]+\.[a-z]+$ ]] || { sed -n '2,7p' "$0"; exit 2; }

# Wer belegt die Webports? Ein vorhandener nginx oder Apache darf nicht mit Caddy zusammenstossen.
WEB="$(ss -tlnpH 'sport = :80 or sport = :443' | grep -oE '"[^"]+"' | tr -d '"' | sort -u | tr '\n' ' ')"
OWN_CADDY=0
if [ -z "$WEB" ] || [ "$WEB" = "caddy " ]; then OWN_CADDY=1; fi
python3 -c 'import sys; sys.exit(sys.version_info < (3, 9))' || { echo "Python 3.9 oder neuer fehlt." >&2; exit 1; }
if [ "$OWN_CADDY" = 1 ] && ! command -v caddy >/dev/null; then apt-get update; apt-get install -y caddy; fi
id owg-zentrale >/dev/null 2>&1 || useradd --system --home-dir /var/lib/owg-zentrale --shell /usr/sbin/nologin owg-zentrale
install -d -m 755 /opt/owg-zentrale
install -m 644 "$ROOT"/Control/{regeln,zentrale_kern,zentrale_seite,zentrale_web}.py /opt/owg-zentrale/
install -d -m 755 /opt/owg-zentrale/web
install -m 644 "$ROOT"/Control/web/* /opt/owg-zentrale/web/
install -m 755 "$ROOT/Control/zentrale.py" /opt/owg-zentrale/
install -d -m 700 -o owg-zentrale -g owg-zentrale /var/lib/owg-zentrale
install -d -m 755 -o owg-zentrale -g owg-zentrale /var/lib/owg-zentrale/bilder  # eigene Bilder fuer die Webseite
install -d -m 750 -g owg-zentrale /etc/owg
if [ ! -f /etc/owg/zentrale.json ]; then
  (umask 077; python3 - > /etc/owg/zentrale.json <<'PY'
import json, secrets
print(json.dumps({"ordner": "/var/lib/owg-zentrale", "geheimnis": secrets.token_hex(32), "shop_kennzeichen": secrets.token_urlsafe(32), "port": 7780,
                  "mail": None, "mail_beispiel": {"server": "smtp.example.com", "port": 465, "benutzer": "...", "passwort": "...", "absender": "OpenWorldGame <spiel@example.com>"}}, indent=1))
PY
  )
  chown root:owg-zentrale /etc/owg/zentrale.json; chmod 640 /etc/owg/zentrale.json
fi
# Die Liste liegt in einem eigenen Ordner. So braucht der Dienst kein Schreibrecht im Ordner der Webseite.
install -d -m 755 -o owg-zentrale -g owg-zentrale /var/lib/owg-serverliste
python3 - <<'PY'
import json
path = "/etc/owg/zentrale.json"
config = json.load(open(path, encoding="utf-8"))
if not config.get("serverliste"):
    config["serverliste"] = "/var/lib/owg-serverliste/servers.json"
    text = json.dumps(config, ensure_ascii=False, indent=1)
    open(path, "w", encoding="utf-8").write(text + "\n")
PY
cat > /etc/systemd/system/owg-zentrale.service <<'EOF'
[Unit]
Description=OpenWorldGame Zentrale
After=network-online.target
Wants=network-online.target

[Service]
User=owg-zentrale
ExecStart=/usr/bin/python3 -B /opt/owg-zentrale/zentrale.py start
Restart=always
RestartSec=3
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateTmp=yes
ReadWritePaths=/var/lib/owg-zentrale /var/lib/owg-serverliste

[Install]
WantedBy=multi-user.target
EOF
cat > /etc/cron.daily/owg-zentrale <<'EOF'
#!/bin/sh
# Taegliche Sicherung, 14 Tage. Zusaetzlich regelmaessig auf einen anderen Rechner kopieren, samt /etc/owg/zentrale.json.
cd /var/lib/owg-zentrale || exit 0
python3 -c "import sqlite3,time; a=sqlite3.connect('zentrale.db'); b=sqlite3.connect('sicherung-'+time.strftime('%Y%m%d')+'.db'); a.backup(b)"
chmod 600 sicherung-*.db
ls -1 sicherung-*.db | head -n -14 | xargs -r rm --
EOF
chmod 755 /etc/cron.daily/owg-zentrale
if [ "$OWN_CADDY" = 1 ]; then
mkdir -p /etc/caddy/conf.d
printf '%s {\n\treverse_proxy 127.0.0.1:7780\n}\n' "$DOMAIN" > /etc/caddy/conf.d/owg-zentrale.caddy
grep -qs 'import conf.d/\*' /etc/caddy/Caddyfile || printf '\nimport conf.d/*\n' >> /etc/caddy/Caddyfile
fi
systemctl daemon-reload
systemctl enable --now owg-zentrale
systemctl restart owg-zentrale
if [ "$OWN_CADDY" = 1 ]; then systemctl enable --now caddy; systemctl reload caddy; fi
sleep 2
if [ -n "$LIST" ] && [ ! -L "$LIST" ]; then
  [ -f "$LIST" ] || { echo "Datei fehlt: $LIST" >&2; exit 1; }
  runuser -u owg-zentrale -- python3 -B /opt/owg-zentrale/zentrale.py einlesen - < "$LIST"
  systemctl restart owg-zentrale  # schreibt die Liste sofort neu
  for _ in 1 2 3 4 5 6 7 8 9 10; do [ -s /var/lib/owg-serverliste/servers.json ] && break; sleep 1; done
  [ -s /var/lib/owg-serverliste/servers.json ] || { echo "Die neue Liste ist nicht entstanden, die alte bleibt unveraendert." >&2; exit 1; }
  cp -a "$LIST" "$LIST.alt"
  ln -sfn /var/lib/owg-serverliste/servers.json "$LIST"
  echo "Serverliste uebernommen: $LIST (Original: $LIST.alt)"
fi
systemctl is-active --quiet owg-zentrale || { journalctl -u owg-zentrale -n 20 --no-pager >&2; exit 1; }
if [ "$OWN_CADDY" = 0 ]; then
  cat <<EOF
Auf diesem Server laeuft schon ein Webserver: $WEB
Fuer $DOMAIN mit HTTPS gehoert dort hinein:
  nginx:   location / { proxy_pass http://127.0.0.1:7780; proxy_set_header X-Forwarded-For \$proxy_add_x_forwarded_for; }
  Apache:  ProxyPass / http://127.0.0.1:7780/      (Module proxy und proxy_http)

EOF
fi
cat <<EOF
Zentrale laeuft. Als Naechstes:
  sudo -u owg-zentrale python3 -B /opt/owg-zentrale/zentrale.py verwalter DEIN-NAME
  dann https://$DOMAIN/verwaltung im Browser oeffnen
EOF
