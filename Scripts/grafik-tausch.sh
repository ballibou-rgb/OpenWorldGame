#!/usr/bin/env bash
# ./grafik-push laedt auf jedem Rechner alle Grafiken hoch, die er hat. ./grafik-pull holt auf jedem Rechner alle Grafiken. Kein Code, keine Rueckfragen.
# Zwei Sorten:
#   Vorlagen (Symbole, Modelle, Texturen, SOURCES): liegen in "main" wie alles andere.
#   Fertige Unreal-Dateien daraus (READY): liegen bei GitHub neben "main" unter refs/owg/fertig/<Kennung der Vorlagen>, immer nur der neueste Satz.
#     "git pull" laedt sie nicht mit. Gibt es zu den Vorlagen keinen passenden Satz, stellt grafik-pull ihn mit der Engine dieses Rechners selbst her.
# Nicht dabei: Content/Characters. Die Figuren gehoeren Epic, jeder Rechner holt sie mit Scripts/figur-holen.sh aus seiner Engine.
# Fuer andere Skripte: "stempel" merkt sich, woraus importiert wurde. "bekannt" nennt geholte Vorlagen, die der eigene Codestand noch nicht kennt,
# "aufraeumen" nimmt sie zurueck, bevor git sie selbst bringt.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
halt() { printf '\n[HALT] %s\n\n' "$1" >&2; exit 1; }
MODE="${1:-}"
case "$MODE" in push|pull|stempel|bekannt|aufraeumen) ;; *) halt "Bitte ./grafik-pull oder ./grafik-push benutzen." ;; esac
SOURCES=(Content/OWG/UI Tools/models/natur Tools/models/bauteile Tools/textures/eigene)
READY=(Content/OWG/World Content/OWG/Nature Content/OWG/Props)
LIMIT_FILE=$((95 * 1000 * 1000))      # GitHub nimmt keine Datei ueber 100 MB
LIMIT_ALL=$((1900 * 1000 * 1000))     # und hoechstens 2 GB auf einmal
STORE="$(git rev-parse --absolute-git-dir)/owg-grafik"
FETCHED="$STORE/geholt"               # Vorlagen, die grafik-pull oder grafik-push neben dem Codestand abgelegt hat: "BLOB<Tab>PFAD"
mkdir -p "$STORE"; touch "$FETCHED"
WORK="$(mktemp -d)"; trap 'rm -rf "$WORK"' EXIT
export LC_ALL=C
q() { git -c core.quotePath=false "$@"; }

# Alle Listen haben die Form "BLOB<Tab>PFAD"
in_commit() { q ls-tree -r "$1" -- "${SOURCES[@]}" | awk '{ blob = $3; sub(/^[^\t]*\t/, ""); print blob "\t" $0 }'; }
in_folder() {
  q ls-files -co --exclude-standard -- "${@:-${SOURCES[@]}}" | sort -u | while IFS= read -r file; do if [ -f "$file" ]; then printf '%s\n' "$file"; fi; done > "$WORK/namen"
  git hash-object --stdin-paths < "$WORK/namen" | paste - "$WORK/namen"
}
without() { awk 'NR == FNR { seen[$0]; next } !($0 in seen)' "$2" "$1"; }   # Zeilen aus $1, die nicht in $2 stehen
paths() { cut -f2-; }
size() { tr '\n' '\0' | xargs -0 -r stat -c %s | awk '{ t += $1 } END { printf "%.0f", t / 1e6 }'; }
remember() { # neue Eintraege von der Eingabe, je Pfad zaehlt nur der letzte
  cat "$FETCHED" - | awk -F'\t' '{ last[$2] = $0 } END { for (p in last) print last[p] }' | sort > "$WORK/geholt"
  mv "$WORK/geholt" "$FETCHED"
}
known_here() { # was dieser Rechner nur bekommen hat: zuletzt Geholtes, sonst der eigene Codestand. Alles andere ist hier entstanden.
  in_commit "$(git merge-base HEAD origin/main)" | awk -F'\t' 'NR == FNR { seen[$2]; print; next } !($2 in seen)' "$FETCHED" -
}
id_of_sources() { in_folder Tools/models/natur Tools/models/bauteile Tools/textures/eigene | git hash-object --stdin; }
have_ready() { [ -f Content/OWG/World/M_Ground.uasset ] && [ -d Content/OWG/Nature ]; }
have_engine() ( # shellcheck disable=SC1091
  . Scripts/env.sh; [ -x "$UE_DIR/Engine/Binaries/Linux/UnrealEditor-Cmd" ] )

case "$MODE" in
  stempel) if have_ready; then id_of_sources > "$STORE/stempel"; fi; exit 0 ;;
  bekannt|aufraeumen)
    in_folder > "$WORK/hier"; in_commit HEAD > "$WORK/stand"
    without "$WORK/hier" "$WORK/stand" | awk 'NR == FNR { seen[$0]; next } $0 in seen' "$FETCHED" - | paths > "$WORK/liste"
    if [ "$MODE" = bekannt ]; then cat "$WORK/liste"; exit 0; fi
    paths < "$WORK/stand" > "$WORK/namen_stand"
    grep -vxFf "$WORK/namen_stand" "$WORK/liste" | tr '\n' '\0' | xargs -0 -r rm -f -- || true
    { grep -xFf "$WORK/namen_stand" "$WORK/liste" || true; } > "$WORK/zurueck"
    if [ -s "$WORK/zurueck" ]; then git --literal-pathspecs restore --worktree --source=HEAD --pathspec-from-file="$WORK/zurueck"; fi
    : > "$FETCHED"
    exit 0 ;;
esac

if [ "$MODE" = push ]; then
  # shellcheck source=Scripts/github-zugang.sh
  . Scripts/github-zugang.sh
fi
URL="$(git remote get-url origin)"
get_main() { git fetch -q origin "+main:refs/remotes/origin/main" || halt "GitHub ist nicht erreichbar, oder dieser Rechner darf nicht lesen."; }
echo "Frage GitHub ..."
get_main
online="$(git ls-remote "$URL" 'refs/owg/fertig/*')"

# Fuer die fertigen Dateien eine eigene Ablage, damit weder "git status" noch Git LFS etwas davon merken
SSH_COMMAND="$(git config core.sshCommand || true)"
[ -z "$SSH_COMMAND" ] || export GIT_SSH_COMMAND="$SSH_COMMAND"
BOX="$STORE/ablage"
g() { git --git-dir="$BOX" --work-tree="$PWD" "$@"; }
open_box() { # nach jedem Lauf wieder weg, sonst laege jede Datei doppelt auf der Platte
  rm -rf "$BOX"; git init -q --bare "$BOX"; mkdir -p "$BOX/info"
  echo '* -text -filter -diff -merge' > "$BOX/info/attributes"
  g config core.bare false; g config core.compression 1
  trap 'rm -rf "$WORK" "$BOX"' EXIT
}

if [ "$MODE" = pull ]; then
  # 1. Vorlagen
  in_folder > "$WORK/hier"; in_commit origin/main > "$WORK/dort"
  without "$WORK/dort" "$WORK/hier" > "$WORK/holen"
  if [ -s "$WORK/holen" ]; then
    paths < "$WORK/holen" > "$WORK/liste"
    # Eigenes, das noch nirgends hochgeladen ist, wandert zur Seite.
    known_here > "$WORK/fremd"
    without "$WORK/hier" "$WORK/fremd" | paths > "$WORK/eigen"
    old="Dist/grafik-vorher-$(date +%F-%H%M%S)"; moved=0
    while IFS= read -r file; do
      mkdir -p "$old/$(dirname "$file")"; mv -- "$file" "$old/$file"; moved=$((moved + 1))
    done < <(grep -xFf "$WORK/liste" "$WORK/eigen" || true)
    [ "$moved" -eq 0 ] || echo "$moved eigene Dateien waren noch nicht hochgeladen. Sie liegen jetzt in $old"
    git --literal-pathspecs restore --worktree --source=origin/main --pathspec-from-file="$WORK/liste" || halt "Nicht alle Dateien konnten geschrieben werden. Ist die Platte voll?  df -h ."
    remember < "$WORK/holen"
    echo "Bilder und Modelle: $(wc -l < "$WORK/liste") neue Dateien geholt."
  else
    echo "Bilder und Modelle: schon auf dem neuesten Stand."
  fi

  # 2. Fertige Unreal-Dateien: passen schon, liegen auf GitHub, oder selbst herstellen
  id="$(id_of_sources)"
  if have_ready && [ "$(cat "$STORE/stempel" 2>/dev/null || true)" = "$id" ]; then
    echo "Unreal-Dateien: schon auf dem neuesten Stand."
  elif grep -q "refs/owg/fertig/$id\$" <<<"$online"; then
    echo "Unreal-Dateien: hole sie von GitHub ..."
    open_box
    g fetch --progress --depth 1 "$URL" "+refs/owg/fertig/$id:refs/online" || halt "Das Holen ist abgebrochen. Einfach noch einmal starten:  ./grafik-pull"
    g read-tree refs/online
    g checkout-index -a -f || halt "Nicht alle Dateien konnten geschrieben werden. Ist die Platte voll?  df -h ."
    echo "$id" > "$STORE/stempel"
  elif have_engine; then
    echo "Unreal-Dateien: stelle ich jetzt hier mit der Engine her. Das dauert, eventuell kommt mehrmals die Frage nach deinem Passwort."
    if ! { Scripts/import-textures.sh && Scripts/import-nature.sh; }; then halt "Der Import hat nicht geklappt. Schick Claude diese Ausgabe."; fi
    id_of_sources > "$STORE/stempel"
  else
    printf '\nALLES GEHOLT.  Dieser Rechner hat keine Unreal Engine, mehr ist hier nicht zu tun.\n'
    exit 0
  fi
  if [ -x Scripts/figur-holen.sh ] && have_engine; then Scripts/figur-holen.sh || true; fi
  printf '\nALLE GRAFIKEN SIND DA.  Sichtbar werden sie nach dem Bauen:  Scripts/build.sh client\n'
  exit 0
fi

# ---- push, 1. Vorlagen: ein Commit direkt auf dem neuesten "main", der eigene Codestand bleibt, wie er ist
for try in 1 2 3; do
  in_folder > "$WORK/hier"; in_commit origin/main > "$WORK/dort"
  known_here | cat - "$WORK/dort" > "$WORK/fremd"
  without "$WORK/hier" "$WORK/fremd" > "$WORK/neu"
  if ! [ -s "$WORK/neu" ]; then echo "Bilder und Modelle: auf GitHub ist schon alles."; break; fi
  paths < "$WORK/neu" > "$WORK/liste"
  big="$(tr '\n' '\0' < "$WORK/liste" | xargs -0 -r stat -c '%s %n' | awk -v m="$LIMIT_FILE" '$1 > m')"
  [ -z "$big" ] || halt "Zu gross fuer GitHub (hoechstens 95 MB je Datei):"$'\n'"$big"
  echo "Bilder und Modelle: lade $(wc -l < "$WORK/liste") Dateien hoch ($(size < "$WORK/liste") MB) ..."
  rm -f "$WORK/index"
  GIT_INDEX_FILE="$WORK/index" git read-tree origin/main
  GIT_INDEX_FILE="$WORK/index" git --literal-pathspecs add -f --pathspec-from-file="$WORK/liste"
  tree="$(GIT_INDEX_FILE="$WORK/index" git write-tree)"
  export GIT_AUTHOR_NAME=OpenWorldGame GIT_AUTHOR_EMAIL=owg@localhost GIT_COMMITTER_NAME=OpenWorldGame GIT_COMMITTER_EMAIL=owg@localhost
  new="$(git commit-tree "$tree" -p origin/main -m "Grafiken von $(hostname), $(date '+%d.%m.%Y %H:%M')")"
  if git push -q origin "$new:refs/heads/main"; then
    git update-ref refs/remotes/origin/main "$new"
    remember < "$WORK/neu"
    break
  fi
  [ "$try" -lt 3 ] || halt "Das Hochladen klappt gerade nicht. Einfach spaeter noch einmal:  ./grafik-push"
  sleep 3; get_main   # jemand war schneller
done

# ---- push, 2. fertige Unreal-Dateien, falls es sie hier passend zu den Vorlagen gibt
id="$(id_of_sources)"
if grep -q "refs/owg/fertig/$id\$" <<<"$online"; then
  echo "Unreal-Dateien: auf GitHub ist schon alles."
elif ! have_ready; then
  echo "Unreal-Dateien: hat dieser Rechner nicht, das ist in Ordnung."
elif [ "$(cat "$STORE/stempel" 2>/dev/null || true)" != "$id" ]; then
  echo "Unreal-Dateien: hier sind sie aelter als die Bilder und Modelle, deshalb lasse ich sie weg. ./grafik-pull stellt neue her."
else
  here=(); for folder in "${READY[@]}"; do if [ -d "$folder" ]; then here+=("$folder"); fi; done
  total="$(find "${here[@]}" -type f -printf '%s\n' | awk '{ t += $1 } END { printf "%.0f", t }')"
  if [ -n "$(find "${here[@]}" -type f -size +"$LIMIT_FILE"c)" ] || [ "$total" -gt "$LIMIT_ALL" ]; then
    echo "Unreal-Dateien: zu gross fuer GitHub ($((total / 1000000)) MB). Nicht schlimm, ./grafik-pull stellt sie auf dem anderen Rechner selbst her."
  else
    echo "Unreal-Dateien: lade $((total / 1000000)) MB hoch, das kann dauern ..."
    open_box
    g add -f -- "${here[@]}"
    new="$(GIT_AUTHOR_NAME=OpenWorldGame GIT_AUTHOR_EMAIL=owg@localhost GIT_COMMITTER_NAME=OpenWorldGame GIT_COMMITTER_EMAIL=owg@localhost \
      g commit-tree "$(g write-tree)" -m "Unreal-Dateien von $(hostname), $(date '+%d.%m.%Y %H:%M')")"
    refs=("$new:refs/owg/fertig/$id")
    while read -r _ name; do [ -z "$name" ] || refs+=(":$name"); done <<<"$online"
    g push --progress "$URL" "${refs[@]}" || halt "Das Hochladen der Unreal-Dateien hat nicht geklappt. Einfach noch einmal starten:  ./grafik-push"
  fi
fi
printf '\nALLES HOCHGELADEN.  Auf jedem anderen Rechner:  ./grafik-pull\n'
