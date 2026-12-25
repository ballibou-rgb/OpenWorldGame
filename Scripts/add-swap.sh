#!/usr/bin/env bash
# Legt eine Auslagerungsdatei an, damit der Build auch mit wenig RAM durchlaeuft.
# Aufruf: sudo Scripts/add-swap.sh ORDNER [GB]      Beispiel: sudo Scripts/add-swap.sh /media/raid1 24
# Gilt bis zum Neustart. Entfernen: sudo swapoff ORDNER/owg.swap && sudo rm ORDNER/owg.swap
set -euo pipefail
DIR="${1:-}"; GB="${2:-24}"
[ -d "$DIR" ] && [[ "$GB" =~ ^[1-9][0-9]*$ ]] || { echo "Aufruf: sudo $0 ORDNER [GB]" >&2; exit 2; }
[ "$(id -u)" -eq 0 ] || { echo "Bitte mit sudo ausfuehren." >&2; exit 1; }
FILE="$DIR/owg.swap"
[ ! -e "$FILE" ] || { echo "$FILE gibt es schon." >&2; exit 1; }
free_gb="$(df -BG --output=avail "$DIR" | tail -1 | tr -dc 0-9)"
[ "$free_gb" -gt $((GB + 20)) ] || { echo "Zu wenig Platz: $free_gb GB frei in $DIR." >&2; exit 1; }

trap 'rm -f "$FILE"' ERR
install -m 600 /dev/null "$FILE"
# btrfs erlaubt Auslagerung nur in Dateien ohne Copy-on-Write.
if [ "$(stat -f -c %T "$DIR")" = btrfs ]; then chattr +C "$FILE"; fi
dd if=/dev/zero of="$FILE" bs=1M count=$((GB * 1024)) status=progress
mkswap "$FILE" >/dev/null
swapon --priority -10 "$FILE"
echo "Fertig: $GB GB Auslagerungsspeicher in $FILE"
free -h
