# shellcheck shell=bash
# Wird von ./hochladen und ./grafik-push eingelesen, nicht direkt ausfuehren. Richtet beim ersten Mal den Schreibzugang zu GitHub ein.
KEY="$HOME/.ssh/owg_github"
# Darf dieser Rechner schreiben? --dry-run veraendert nichts.
may_push() { GIT_TERMINAL_PROMPT=0 git push --dry-run origin HEAD:refs/heads/zugang-pruefen >/dev/null 2>&1; }
if ! may_push; then
  echo "=== Einmalig: Zugang zu GitHub einrichten"
  PROJECT="$(git remote get-url origin | sed -E 's#^(https://github.com/|git@github.com:)##; s#\.git$##')"
  command -v ssh-keygen >/dev/null || halt "Das Programm ssh fehlt. Debian, als root:  apt install openssh-client"
  mkdir -p "$HOME/.ssh" && chmod 700 "$HOME/.ssh"
  [ -f "$KEY" ] || ssh-keygen -q -t ed25519 -N "" -C "OpenWorldGame $(hostname)" -f "$KEY"
  printf '\n1. Diese Seite im Browser oeffnen:\n   https://github.com/%s/settings/keys/new\n' "$PROJECT"
  printf '2. Bei "Title" eintragen:  %s\n3. Bei "Key" diese ganze Zeile einfuegen:\n\n%s\n\n' "$(hostname)" "$(cat "$KEY.pub")"
  printf '4. "Allow write access" ANKREUZEN und auf "Add key" klicken.\n\n'
  read -r -p "Fertig? Dann hier Enter druecken. " _ || halt "Abgebrochen."
  git config core.sshCommand "ssh -i '$KEY' -o IdentitiesOnly=yes -o StrictHostKeyChecking=accept-new"
  git remote set-url origin "git@github.com:$PROJECT.git"
  may_push || halt "GitHub laesst mich noch nicht schreiben. War 'Allow write access' angekreuzt? Sonst den Schluessel dort loeschen und den Befehl noch einmal starten."
  echo "Zugang klappt."
fi
