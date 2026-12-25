# Wird von den anderen Skripten eingelesen, nicht direkt ausfuehren.
# Speicherort festlegen: echo 'OWG_BASE=/media/raid1/owg' > Scripts/local.env
SCRIPTS_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -z "${OWG_BASE:-}" ] && [ -f "$SCRIPTS_DIR/local.env" ]; then
  # shellcheck disable=SC1091
  . "$SCRIPTS_DIR/local.env"
fi
OWG_BASE="${OWG_BASE:-$HOME}"
UE_DIR="${UE_DIR:-$OWG_BASE/UnrealEngine}"

# Fuehrt einen Unreal-Befehl aus. Unreal legt grosse Zwischenspeicher im Home-Ordner an,
# deshalb bekommt es bei eigenem Speicherort dort auch ein eigenes Home.
run_ue() {
  if [ "$OWG_BASE" = "$HOME" ]; then
    "$@"
  else
    mkdir -p "$OWG_BASE/home"
    HOME="$OWG_BASE/home" "$@"
  fi
}
