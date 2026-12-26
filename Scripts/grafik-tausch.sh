#!/usr/bin/env bash
# Tauscht nur die fertigen Unreal-Grafiken (Boeden, Baeume, Bauteile) ueber GitHub, ohne Code und ohne neuen Import.
# Bedienung ueber ./grafik-push (hochladen) und ./grafik-pull (holen). Beide fragen vorher nach und loeschen nie etwas.
# Die Grafiken liegen bei GitHub neben "main" unter refs/owg/grafik. "git pull" und ./holen laden sie deshalb nicht mit. Es gibt dort immer nur
# den neuesten Stand und den davor (refs/owg/grafik-vorher), sonst wuerde das Projekt mit jedem Import um hunderte MB wachsen.
# Nicht dabei: die Figuren in Content/Characters. Sie gehoeren Epic, jeder Rechner holt sie mit Scripts/figur-holen.sh aus seiner Engine.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
halt() { printf '\n[HALT] %s\n\n' "$1" >&2; exit 1; }
MODE="${1:-}"
case "$MODE" in push|pull) ;; *) halt "Bitte ./grafik-pull oder ./grafik-push benutzen." ;; esac
FOLDERS=(Content/OWG/World Content/OWG/Nature Content/OWG/Props)
REF=refs/owg/grafik
LIMIT_FILE=$((95 * 1000 * 1000))      # GitHub nimmt keine Datei ueber 100 MB
LIMIT_ALL=$((1900 * 1000 * 1000))     # und hoechstens 2 GB auf einmal

if [ "$MODE" = push ]; then
  # shellcheck source=Scripts/github-zugang.sh
  . Scripts/github-zugang.sh
fi

# Eigene Ablage neben dem Projekt, damit weder "git status" noch Git LFS etwas davon merken
URL="$(git remote get-url origin)"
STATE="$(git log -1 --format=%h)"
SSH_COMMAND="$(git config core.sshCommand || true)"
[ -z "$SSH_COMMAND" ] || export GIT_SSH_COMMAND="$SSH_COMMAND"
STORE="$(git rev-parse --absolute-git-dir)/owg-grafik"
[ -d "$STORE" ] || git init -q --bare "$STORE"
mkdir -p "$STORE/info"
echo '* -text -filter -diff -merge' > "$STORE/info/attributes"
g() { git --git-dir="$STORE" --work-tree="$PWD" "$@"; }
g config core.bare false
g config gc.auto 0
rm -f "$STORE/index" "$STORE/index.lock"

echo "Frage GitHub ..."
online="$(g ls-remote "$URL" "$REF")" || halt "GitHub ist nicht erreichbar, oder dieser Rechner darf nicht lesen."
online="${online%%[[:space:]]*}"
if [ -n "$online" ]; then
  g cat-file -e "$online^{tree}" 2>/dev/null && g rev-parse -q --verify refs/online >/dev/null && [ "$(g rev-parse refs/online)" = "$online" ] ||
    g fetch --progress --depth 1 "$URL" "+$REF:refs/online" || halt "Das Holen ist abgebrochen. Einfach noch einmal starten."
  g read-tree "$online"
  g update-index -q --refresh >/dev/null || true
fi

# Liest "GROESSE ORDNER/..." und zeigt je Ordner Anzahl und Groesse
show() {
  awk '{ split($2, p, "/"); d = p[1] "/" p[2] "/" p[3]; n[d]++; b[d] += $1; t += $1 }
    END { for (d in n) printf "  %5d Dateien  %6.0f MB  %s\n", n[d], b[d] / 1e6, d; printf "  Zusammen %.0f MB\n", t / 1e6 }' | sort
}
ask() { local answer; read -r -p "$1 (j/n) " answer || answer=n; [[ "$answer" =~ ^[jJyY] ]] || halt "Nichts kopiert, nichts veraendert."; }

if [ "$MODE" = pull ]; then
  [ -n "$online" ] || halt "Auf GitHub liegen noch keine Grafiken. Auf dem Rechner, der sie hat (datanet), zuerst:  ./grafik-push"
  changed="$(g diff-files --name-only)"
  if [ -z "$changed" ]; then
    echo "Schon alles da, nichts zu tun."
  else
    echo "=== Das wird geholt  ($(g log -1 --format=%s "$online"))"
    g ls-files -s | awk '{print $2, $4}' > "$STORE/liste"
    while IFS= read -r file; do
      echo "$(g cat-file -s "$(awk -v f="$file" '$2 == f {print $1}' "$STORE/liste")") $file"
    done <<<"$changed" | show
    old="Dist/grafik-vorher-$(date +%F-%H%M%S)"
    mapfile -t replaced < <(g diff-files --name-only --diff-filter=M)
    [ "${#replaced[@]}" -eq 0 ] || echo "  ${#replaced[@]} davon gibt es hier schon anders. Die bisherigen werden in $old aufgehoben."
    ask "Holen?"
    for file in "${replaced[@]}"; do mkdir -p "$old/$(dirname "$file")"; mv -- "$file" "$old/$file"; done
    g checkout-index --stdin <<<"$changed" || halt "Nicht alle Dateien konnten geschrieben werden. Ist die Platte voll?  df -h ."
  fi
  g update-ref refs/abgeglichen "$online"
  if [ -x Scripts/figur-holen.sh ]; then Scripts/figur-holen.sh || true; fi
  printf '\nGRAFIKEN SIND DA.  Sichtbar werden sie nach dem Bauen:  Scripts/build.sh client\n'
  exit 0
fi

here=(); for folder in "${FOLDERS[@]}"; do if [ -d "$folder" ]; then here+=("$folder"); fi; done
[ "${#here[@]}" -gt 0 ] || halt "Hier gibt es keine fertigen Grafiken. Entweder holen mit ./grafik-pull oder selbst machen mit Scripts/alles-bauen.sh grafik"
big="$(find "${here[@]}" -type f -size +"$LIMIT_FILE"c)"
[ -z "$big" ] || halt "Zu gross fuer GitHub (hoechstens 95 MB je Datei):"$'\n'"$big"

echo "Sammle die Grafiken, das kann einige Minuten dauern ..."
# --ignore-removal: Was hier fehlt, bleibt auf GitHub trotzdem erhalten.
g add -f --ignore-removal -- "${here[@]}"
empty="$(g hash-object -t tree -w /dev/null)"
base="${online:-$empty}"
changed="$(g diff-index --cached --name-only "$base")"
if [ -z "$changed" ]; then g update-ref refs/abgeglichen "$online"; echo "Auf GitHub ist schon alles davon, nichts zu tun."; exit 0; fi
echo "=== Das wird hochgeladen (oeffentlich sichtbar)"
xargs -d '\n' stat -c '%s %n' <<<"$changed" | show
total="$(xargs -d '\n' stat -c %s <<<"$changed" | awk '{t += $1} END {printf "%.0f", t}')"
[ "$total" -le "$LIMIT_ALL" ] || halt "Zusammen $((total / 1000000)) MB, GitHub nimmt hoechstens 2 GB auf einmal. Schick Claude diese Ausgabe."
swapped="$(g diff-index --cached --name-only --diff-filter=M "$base" | wc -l)"
if [ "$swapped" -gt 0 ]; then
  echo "  $swapped davon ersetzen eine andere Fassung auf GitHub."
  if [ "$(g rev-parse -q --verify refs/abgeglichen || true)" != "$online" ]; then
    echo "  ACHTUNG: Ein anderer Rechner hat inzwischen etwas hochgeladen, das hier noch fehlt. Im Zweifel n druecken und zuerst ./grafik-pull starten."
  fi
fi
ask "Hochladen?"
new="$(GIT_AUTHOR_NAME=OpenWorldGame GIT_AUTHOR_EMAIL=owg@localhost GIT_COMMITTER_NAME=OpenWorldGame GIT_COMMITTER_EMAIL=owg@localhost \
  g commit-tree "$(g write-tree)" -m "Grafiken von $(hostname), $(date '+%d.%m.%Y %H:%M'), Code $STATE")"
refs=("+$new:$REF"); [ -z "$online" ] || refs+=("+$online:$REF-vorher")
# lease: bricht ab, falls genau jetzt ein anderer Rechner hochlaedt
g push --progress --force-with-lease="$REF:$online" "$URL" "${refs[@]}" ||
  halt "Das Hochladen hat nicht geklappt. Einfach noch einmal starten. Kommt es wieder, schick Claude diese Ausgabe."
g update-ref refs/online "$new"
g update-ref refs/abgeglichen "$new"
g prune --expire=now || true
printf '\nGRAFIKEN HOCHGELADEN.  Auf dem anderen Rechner jetzt:  ./grafik-pull\n'
