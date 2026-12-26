#!/usr/bin/env python3
"""Bringt fertige Bilder aus ~/owg-bilder ins Spiel. Braucht nur Python, fuer Items und Buildables muss ComfyUI laufen. Anleitung: Docs/COMFYUI.md

uebernehmen.py Items Buildables                 Symbole freistellen, verkleinern und nach Content/OWG/UI legen
uebernehmen.py Items --only Gladius             nur dieses
uebernehmen.py UI_Parts                         Rahmen, Knoepfe und Leisten, ersetzt die vorhandenen
uebernehmen.py Scenes                           Hintergruende der drei Epochen im Hauptmenue
uebernehmen.py Textures --only Wall_Planks      diese Textur statt der Fototextur benutzen
Schon uebernommene Bilder werden nur erneuert, wenn das Original neuer ist.
"""
import argparse, json, shutil, sys
from pathlib import Path

from generate import DATA, NoPicture, call, render, save, upload

ROOT = DATA.parent.parent.parent
UI = ROOT / "Content/OWG/UI"
OWN_TEXTURES = ROOT / "Tools/textures/eigene"
ICON_SIZE = 128
CUTTER = "birefnet.safetensors"


def cut_icon(source, args):
    graph = {"1": {"class_type": "LoadImage", "inputs": {"image": upload(source, args)}},
             "2": {"class_type": "LoadBackgroundRemovalModel", "inputs": {"bg_removal_name": CUTTER}},
             "3": {"class_type": "RemoveBackground", "inputs": {"bg_removal_model": ["2", 0], "image": ["1", 0]}},
             "4": {"class_type": "OWGCutout", "inputs": {"image": ["1", 0], "mask": ["3", 0], "size": ICON_SIZE, "tolerance": 0.12}},
             "7": {"class_type": "SaveImage", "inputs": {"images": ["4", 0], "filename_prefix": "owg/symbol"}}}
    try:
        return render(graph, args)[0]
    except NoPicture:
        # Der Freisteller erkennt kein Motiv, etwa bei einem Haufen Muenzen. Dann den einfarbigen Hintergrund vom Rand her wegnehmen.
        del graph["4"]["inputs"]["mask"], graph["2"], graph["3"]
        return render(graph, args)[0]


def check_cutter(args):
    info = json.loads(call(f"{args.url}/api/object_info/LoadBackgroundRemovalModel"))
    if not info:
        sys.exit("[FEHLER] ComfyUI ist zu alt. Aktualisieren: Docs/COMFYUI.md, Teil D")
    kind, *options = info["LoadBackgroundRemovalModel"]["input"]["required"]["bg_removal_name"]
    if CUTTER not in (kind if isinstance(kind, list) else options[0]["options"]):
        sys.exit(f"[FEHLER] ComfyUI/models/background_removal/{CUTTER} fehlt (Docs/COMFYUI.md, Teil B). Nach dem Laden ComfyUI neu starten.")
    if "mask" not in json.loads(call(f"{args.url}/api/object_info/OWGCutout"))["OWGCutout"]["input"].get("optional", {}):
        sys.exit("[FEHLER] ComfyUI hat noch das alte Zusatzmodul geladen. ComfyUI neu starten.")


def main():
    prompts = json.loads((Path(__file__).resolve().parent / "prompts.json").read_text("utf-8"))["sections"]
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("sections", nargs="+", choices=["Items", "Buildables", "UI_Parts", "Scenes", "Textures"], metavar="Bereich")
    parser.add_argument("--only", nargs="+", default=[], metavar="NAME")
    parser.add_argument("--out", type=Path, default=Path.home() / "owg-bilder")
    parser.add_argument("--url", default="http://127.0.0.1:8188")
    args = parser.parse_args()
    if "Textures" in args.sections and not args.only:
        parser.error("Texturen bitte einzeln mit --only auswaehlen, die Fototexturen sind meist besser")
    unknown = set(args.only) - {name for section in args.sections for name in prompts[section]["prompts"]}
    if unknown:
        parser.error(f"unbekannt: {', '.join(sorted(unknown))}")

    checked = False
    for section in args.sections:
        names = [n for n in prompts[section]["prompts"] if (not args.only or n in args.only) and (section != "Scenes" or n.startswith("Epoch_"))]
        done, missing, failed = 0, [], []
        for name in names:
            source = args.out / section / f"{name}.png"
            target = {"Items": UI / "Items", "Buildables": UI / "Buildables", "Textures": OWN_TEXTURES}.get(section, UI) / f"{name}.png"
            if not source.exists():
                missing.append(name)
                continue
            if target.exists() and target.stat().st_mtime >= source.stat().st_mtime and section in ("Items", "Buildables"):
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            if section in ("Items", "Buildables"):
                if not checked:
                    check_cutter(args)
                    checked = True
                try:
                    save(target, cut_icon(source, args))
                except NoPicture as error:
                    failed.append(name)
                    print(f"{section}/{name}: uebersprungen ({error})", flush=True)
                    continue
                print(f"{section}/{name}", flush=True)
            else:
                shutil.copyfile(source, target)
                if section == "Textures":
                    shutil.copyfile(source.with_name(f"{name}_N.png"), target.with_name(f"{name}_N.png"))
            done += 1
        print(f"{section}: {done} uebernommen, {len(missing)} noch nicht erzeugt" + (f" ({', '.join(missing[:8])}{' ...' if len(missing) > 8 else ''})" if missing else ""))
        if failed:
            print(f"Ohne Symbol geblieben, bitte neu malen: {', '.join(failed)}   Zum Beispiel:  ./grafik versuch {failed[0]}")


if __name__ == "__main__":
    main()
