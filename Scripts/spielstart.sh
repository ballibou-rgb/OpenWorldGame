#!/usr/bin/env bash
# Startet den Linux-Client. build.sh legt dieses Skript in den Ordner LinuxClient.
# Symbol im Startmenue und auf dem Desktop anlegen: ./spielstart.sh --einrichten
# Nach dem Verschieben des Ordners noch einmal einrichten.
set -euo pipefail
DIR="$(cd "$(dirname "$(readlink -f "$0")")" && pwd)"
BINARY="$DIR/OpenWorldGame/Binaries/Linux/OpenWorldGameClient"
[ -f "$BINARY" ] || { echo "Spiel fehlt: $BINARY" >&2; exit 1; }
[ -x "$BINARY" ] || chmod +x "$BINARY"

if [ "${1:-}" = --einrichten ]; then
  [ "$(id -u)" -ne 0 ] || { echo "Bitte als normaler Benutzer ausfuehren, nicht als root." >&2; exit 1; }
  case "$DIR" in *[\"\\\`\$%]*) echo "Der Ordnername enthaelt Sonderzeichen: $DIR" >&2; exit 1 ;; esac
  [ -x "$DIR/spielstart.sh" ] || chmod +x "$DIR/spielstart.sh"
  apps="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
  mkdir -p "$apps"
  cat > "$apps/openworldgame.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=OpenWorldGame
Comment=Open-World-Survival
Exec="$DIR/spielstart.sh"
Icon=applications-games
Terminal=false
Categories=Game;
EOF
  echo "Im Startmenue eingetragen: OpenWorldGame"
  desktop="$(xdg-user-dir DESKTOP 2>/dev/null || true)"
  desktop="${desktop:-$HOME/Desktop}"
  if [ -d "$desktop" ] && [ "$desktop" != "$HOME" ]; then
    install -m 755 "$apps/openworldgame.desktop" "$desktop/openworldgame.desktop"
    echo "Symbol auf dem Desktop angelegt: $desktop"
  fi
  exit 0
fi

exec "$BINARY" OpenWorldGame "$@"
