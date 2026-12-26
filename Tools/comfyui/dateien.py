#!/usr/bin/env python3
"""Prueft und laedt die Modelldateien fuer ComfyUI. Loescht nie etwas. Braucht nur Python.

dateien.py                 zeigt: was wir brauchen und ob es heil ist, was sonst noch Platz belegt
dateien.py --laden         laedt, was fehlt oder unvollstaendig ist (Bilder, Symbole und 3D)
dateien.py --laden bilder  nur fuer Bilder und Symbole, dateien.py --laden 3d nur fuer Modelle
dateien.py --fehlt 3d      kurze Pruefung ohne Auflistung, laedt nur Fehlendes: malen, schnell, frei, 3d. Das ruft ./grafik selbst auf
Ein Abbruch schadet nicht, der naechste Start laedt an derselben Stelle weiter.
"""
import argparse, hashlib, os, shutil, sys, time, urllib.error, urllib.parse, urllib.request
from pathlib import Path

HOST = "https://huggingface.co"
COMFY = "Comfy-Org"
# Wozu es gehoert, Ordner unter models/, Adresse, wofuer
NEEDED = [
    ("malen bilder", "checkpoints", "stabilityai/stable-diffusion-xl-base-1.0/resolve/main/sd_xl_base_1.0.safetensors", "malt alle Bilder"),
    ("schnell bilder", "loras", "ByteDance/SDXL-Lightning/resolve/main/sdxl_lightning_4step_lora.safetensors", "schnelle Fassung, --fast"),
    ("frei bilder 3d", "background_removal", f"{COMFY}/BiRefNet/resolve/main/background_removal/birefnet.safetensors", "stellt Symbole frei, auch fuer 3D"),
    ("3d", "diffusion_models", f"{COMFY}/TRELLIS.2/resolve/main/diffusion_models/trellis_2_int8_convrot.safetensors", "macht aus Bildern Modelle"),
    ("3d", "vae", f"{COMFY}/Pixal3D/resolve/main/vae/trellis_2_shape_vae_bf16.safetensors", "Form"),
    ("3d", "vae", f"{COMFY}/Pixal3D/resolve/main/vae/trellis_2_texture_vae_bf16.safetensors", "Farbe"),
    ("3d", "clip_vision", f"{COMFY}/Pixal3D/resolve/main/clip_vision/dino_v3_L_naf_fp32.safetensors", "erkennt das Bild"),
]
ENDINGS = {".safetensors", ".ckpt", ".pt", ".pth", ".bin", ".gguf", ".sft", ".onnx", ".part"}
RESERVE = 3 * 10**9


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None


def ask(url):
    """Groesse und Pruefsumme des Originals. Sie stehen nur in der ersten Antwort, vor der Weiterleitung zum Speicher."""
    opener = urllib.request.build_opener(NoRedirect)
    for _ in range(5):
        try:
            answer = opener.open(urllib.request.Request(url, method="HEAD", headers={"User-Agent": "model-downloader/1.0"}), timeout=30)
        except urllib.error.HTTPError as error:
            if error.code not in (301, 302, 303, 307, 308):
                raise
            answer = error
        size, mark = answer.headers.get("X-Linked-Size"), (answer.headers.get("X-Linked-Etag") or "").strip('"')
        if size and len(mark) == 64:
            return int(size), mark
        if not answer.headers.get("Location"):
            break
        url = urllib.parse.urljoin(url, answer.headers["Location"])
    raise OSError("keine Angaben zur Datei erhalten")


def digest(path):
    value = hashlib.sha256()
    with open(path, "rb") as file:
        while block := file.read(1 << 22):
            value.update(block)
    return value.hexdigest()


def gb(size):
    return f"{size / 1e9:6.2f} GB"


def load(url, target, size, mark):
    target.parent.mkdir(parents=True, exist_ok=True)
    partial = target.with_name(target.name + ".part")
    have = partial.stat().st_size if partial.exists() else 0
    if have > size:
        partial.unlink()
        have = 0
    if have < size:
        request = urllib.request.Request(url, headers={"User-Agent": "model-downloader/1.0", **({"Range": f"bytes={have}-"} if have else {})})
        with urllib.request.urlopen(request, timeout=60) as answer:
            if have and answer.status != 206:
                have = 0
            shown = time.monotonic()
            with open(partial, "ab" if have else "wb") as file:
                while block := answer.read(1 << 20):
                    file.write(block)
                    have += len(block)
                    if time.monotonic() - shown > 5:
                        shown = time.monotonic()
                        print(f"\r    {have * 100 // size:3} %  {gb(have)} von {gb(size)}", end="", flush=True)
            print("\r" + " " * 50 + "\r", end="")
    if partial.stat().st_size != size:
        raise OSError("Verbindung abgebrochen, bitte noch einmal starten")
    if digest(partial) != mark:
        partial.unlink()
        raise OSError("Pruefsumme falsch, die Teildatei ist verworfen. Bitte noch einmal starten")
    partial.replace(target)


def fetch_missing(models, tags, host):
    """Schnell: vergleicht nur die Groesse. Ohne Internet gilt, was da ist."""
    todo = []
    for kinds, folder, address, _ in NEEDED:
        if not set(tags) & set(kinds.split()):
            continue
        target, url = models / folder / address.rsplit("/", 1)[1], f"{host}/{address}"
        try:
            size, mark = ask(url)
        except OSError as error:
            if target.exists():
                continue
            sys.exit(f"[FEHLER] {folder}/{target.name} fehlt und laesst sich nicht laden: {error}")
        if not target.exists() or target.stat().st_size != size:
            todo.append((url, target, size, mark))
    if not todo:
        return
    needed = sum(entry[2] for entry in todo)
    print(f"Es fehlen {len(todo)} Dateien, zusammen {gb(needed).strip()}. Ich lade sie jetzt, einmalig.", flush=True)
    if needed + RESERVE > shutil.disk_usage(models).free:
        sys.exit(f"[FEHLER] Zu wenig Platz auf der Platte. Gebraucht werden {gb(needed + RESERVE).strip()}.")
    for index, (url, target, size, mark) in enumerate(todo, 1):
        print(f"{index}/{len(todo)} {target.name} ({gb(size).strip()})", flush=True)
        try:
            load(url, target, size, mark)
        except OSError as error:
            sys.exit(f"\n[FEHLER] {target.name}: {error}")
    print("Alles geladen und geprueft.", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--laden", nargs="?", const="alles", choices=["alles", "bilder", "3d"])
    parser.add_argument("--fehlt", nargs="+", choices=["malen", "schnell", "frei", "3d"])
    parser.add_argument("--comfy", type=Path, default=Path(os.environ.get("COMFY", Path.home() / "ComfyUI")))
    parser.add_argument("--host", default=HOST, help=argparse.SUPPRESS)
    args = parser.parse_args()
    models = args.comfy / "models"
    if not models.is_dir():
        sys.exit(f"[FEHLER] {models} gibt es nicht. Ordner angeben: --comfy PFAD")

    if args.fehlt:
        fetch_missing(models, args.fehlt, args.host)
        return

    print(f"=== Das brauchen wir ({models}), der Vergleich mit dem Original dauert ein paar Minuten")
    todo, ours, failed = [], set(), False
    for part, folder, address, purpose in NEEDED:
        target, url = models / folder / address.rsplit("/", 1)[1], f"{args.host}/{address}"
        ours |= {target, target.with_name(target.name + ".part")}
        try:
            size, mark = ask(url)
        except OSError as error:
            failed = True
            print(f"  UNKLAR   {folder}/{target.name}: Original nicht erreichbar ({error})")
            continue
        state = "fehlt" if not target.exists() else "unvollst." if target.stat().st_size != size else "ok" if digest(target) == mark else "beschaed."
        print(f"  {state:9} {gb(size)}  {folder}/{target.name}  ({purpose})", flush=True)
        if state != "ok":
            todo.append((part, url, target, size, mark))

    others = []
    places = [p for folder in (models, args.comfy / "custom_nodes") for p in folder.rglob("*") if p.is_file()] + [p for p in args.comfy.iterdir() if p.is_file()]
    for path in places:
        if path not in ours and path.suffix.lower() in ENDINGS:
            others.append((path.stat().st_size, path))
    print("\n=== Sonstige Modelldateien, unser Projekt braucht sie nicht")
    for size, path in sorted(others, reverse=True):
        print(f"  {gb(size)}  {time.strftime('%d.%m.%Y', time.localtime(path.stat().st_mtime))}  {path}" + ("  -> " + os.readlink(path) if path.is_symlink() else ""))
    print(f"  zusammen {gb(sum(size for size, path in others if not path.is_symlink()))}" if others else "  keine")

    print("\n=== Andere grosse Ordner")
    for folder in (args.comfy / "output", args.comfy / "input", args.comfy / "temp", args.comfy / "custom_nodes", args.comfy / "venv", Path.home() / ".cache/huggingface", Path.home() / ".cache/pip"):
        if folder.is_dir():
            print(f"  {gb(sum(p.stat().st_size for p in folder.rglob('*') if p.is_file() and not p.is_symlink()))}  {folder}")
    nodes = args.comfy / "custom_nodes"
    if nodes.is_dir():
        print("  Zusatzmodule:", ", ".join(sorted(p.name for p in nodes.iterdir() if p.is_dir() and p.name != "__pycache__")) or "keine")

    free = shutil.disk_usage(models).free
    wanted = [entry for entry in todo if args.laden in (None, "alles") or args.laden in entry[0].split()]
    already = sum(p.stat().st_size for p in (e[2].with_name(e[2].name + ".part") for e in wanted) if p.exists())
    needed = sum(entry[3] for entry in wanted) - already
    print(f"\nFrei: {gb(free)}, noch zu laden: {gb(needed)}")
    if not args.laden:
        return
    if needed + RESERVE > free:
        sys.exit(f"[FEHLER] Zu wenig Platz. Es sollen mindestens {gb(RESERVE).strip()} frei bleiben.")
    for index, (_, url, target, size, mark) in enumerate(wanted, 1):
        print(f"{index}/{len(wanted)} {target.name} ({gb(size).strip()})", flush=True)
        try:
            load(url, target, size, mark)
        except OSError as error:
            sys.exit(f"\n[FEHLER] {target.name}: {error}")
    if failed:
        sys.exit("[FEHLER] Nicht alle Originale waren erreichbar, bitte spaeter noch einmal starten.")
    print("Fertig: alles geladen und geprueft. ComfyUI jetzt neu starten.")


if __name__ == "__main__":
    main()
