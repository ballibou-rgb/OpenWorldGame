#!/usr/bin/env bash
# Tauscht nur die fertigen Unreal-Grafiken (Boeden, Baeume, Bauteile, Figuren) mit dem Sammelrechner datanet, ohne Code und ohne neuen Import.
# Bedienung ueber ./grafik-pull (holen) und ./grafik-push (hinschicken). Fragt vorher nach und loescht nie etwas.
#   ./grafik-pull                              mit datanet
#   ./grafik-pull BENUTZER@RECHNER:/ORDNER     anderer Rechner, wird fuer beide Befehle gemerkt
# Nicht ueber GitHub: Die Figuren gehoeren Epic und duerfen nicht in ein oeffentliches Repo, und jeder Import wuerde es aufblaehen.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
halt() { printf '\n[HALT] %s\n\n' "$1" >&2; exit 1; }
FOLDERS=(Content/OWG/World Content/OWG/Nature Content/OWG/Props Content/Characters)

MODE="${1:-}"; shift || true
case "$MODE" in push|pull) ;; *) halt "Bitte ./grafik-pull oder ./grafik-push benutzen." ;; esac
TARGET="${1:-$(git config owg.grafikziel || echo dmant@10.10.1.1:/media/raid1/OpenWorldGame)}"
TARGET="${TARGET%/}"
[[ "$TARGET" =~ ^[A-Za-z0-9._@-]+:/[A-Za-z0-9._/-]+$ && "$TARGET" != -* ]] || halt "So muss das Ziel aussehen:  BENUTZER@RECHNER:/ORDNER"
HOST="${TARGET%%:*}"; DIR="${TARGET#*:}"
[ "$PWD" != "$DIR" ] || halt "Dieser Rechner ist selbst der Sammelrechner. Bitte auf dem anderen Rechner starten."
command -v rsync >/dev/null || halt "Das Programm rsync fehlt. Als root, Gentoo:  emerge --ask net-misc/rsync   Debian:  apt install rsync"

# Eine gemeinsame Verbindung, damit nur einmal nach dem Passwort gefragt wird. </dev/null, sonst liest ssh die Antwort auf "Weiter?" weg.
SOCKET="$(mktemp -d)"
SSH=(ssh -o ControlMaster=auto -o "ControlPath=$SOCKET/v" -o ControlPersist=600)
trap '"${SSH[@]}" -O exit "$HOST" 2>/dev/null || true; rm -rf "$SOCKET"' EXIT
echo "Verbinde mit $HOST, eventuell fragt er nach dem Passwort von dort."
there="$("${SSH[@]}" "$HOST" "if ! [ -f '$DIR/OpenWorldGame.uproject' ]; then echo KEIN_PROJEKT; elif ! command -v rsync >/dev/null; then echo KEIN_RSYNC; else
  cd '$DIR'; for f in ${FOLDERS[*]}; do if [ -d \$f ]; then echo \$f; fi; done; echo ENDE; fi" </dev/null)" ||
  halt "Keine Verbindung zu $HOST. Ist der Rechner an, und stimmen Name und Passwort?"
case "$there" in
  *KEIN_PROJEKT) halt "Auf $HOST liegt das Projekt nicht in $DIR." ;;
  *KEIN_RSYNC) halt "Auf $HOST fehlt das Programm rsync. Debian, dort als root:  apt install rsync" ;;
  *ENDE) ;;
  *) halt "Unerwartete Antwort von $HOST: $there" ;;
esac
[ $# -eq 0 ] || git config owg.grafikziel "$TARGET"

if [ "$MODE" = pull ]; then
  mapfile -t found < <(grep '^Content/' <<<"$there" || true)
  from=(); for folder in "${found[@]}"; do from+=("$HOST:$DIR/./$folder"); done
  to="./"; where="hier"
else
  from=(); for folder in "${FOLDERS[@]}"; do if [ -d "$folder" ]; then from+=("./$folder"); fi; done
  to="$HOST:$DIR/"; where="auf $HOST"
fi
[ "${#from[@]}" -gt 0 ] || halt "Dort, wo die Grafiken herkommen sollen, gibt es keine. Dort zuerst:  Scripts/alles-bauen.sh grafik"

# Ersetzte Dateien wandern am Ziel in diesen Ordner
OLD="Dist/grafik-vorher-$(date +%F-%H%M%S)"
copy() { rsync -rt --relative -e "${SSH[*]}" "$@" "${from[@]}" "$to"; }
list="$(copy --dry-run --out-format='%i %l %n' | grep -E '^[<>]f' || true)"
if [ -z "$list" ]; then echo "Alles schon gleich, nichts zu tun."; exit 0; fi
newer="$(copy --dry-run --update --out-format='%i %l %n' | grep -cE '^[<>]f' || true)"

echo "=== Das wird $([ "$MODE" = pull ] && echo geholt || echo geschickt)"
awk '{ split($3, p, "/"); d = p[2] == "OWG" ? p[1] "/" p[2] "/" p[3] : p[1] "/" p[2]; n[d]++; b[d] += $2; t += $2 }
  END { for (d in n) printf "  %5d Dateien  %6.0f MB  %s\n", n[d], b[d] / 1e6, d; printf "  Zusammen %.0f MB\n", t / 1e6 }' <<<"$list" | sort
replaced="$(grep -cvE '^[<>]f\+' <<<"$list" || true)"
older=$(($(wc -l <<<"$list") - newer))
[ "$replaced" -eq 0 ] || echo "  $replaced davon gibt es $where schon in einer anderen Fassung. Die bisherige wird in $OLD aufgehoben."
[ "$older" -eq 0 ] || echo "  ACHTUNG: $older davon sind $where NEUER. Im Zweifel n druecken."
read -r -p "Weiter? (j/n) " answer || answer=n
[[ "$answer" =~ ^[jJyY] ]] || halt "Nichts kopiert, nichts veraendert."

if [ "$replaced" -gt 0 ] && [ "$MODE" = push ]; then "${SSH[@]}" "$HOST" "mkdir -p '$DIR/$OLD'" </dev/null; fi
if [ "$replaced" -gt 0 ] && [ "$MODE" = pull ]; then mkdir -p "$OLD"; fi
copy --backup --backup-dir="$OLD" --partial --info=progress2 || halt "Abgebrochen. Einfach noch einmal starten, schon Kopiertes bleibt erhalten."
if [ "$MODE" = pull ]; then
  printf '\nGRAFIKEN GEHOLT.  Sichtbar werden sie nach dem Bauen:  Scripts/build.sh client\n'
else
  printf '\nGRAFIKEN GESCHICKT.  Auf dem anderen Rechner jetzt:  Scripts/build.sh client\n'
fi
