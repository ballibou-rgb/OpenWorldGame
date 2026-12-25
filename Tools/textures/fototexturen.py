#!/usr/bin/env python3
"""Holt fotografierte Texturen von ambientCG (Lizenz CC0: frei, auch im Verkauf, ohne Namensnennung). Braucht nur Python.

fototexturen.py                       alles, was noch fehlt
fototexturen.py --only Ground_Grass   nur diese
Andere Vorlage waehlen: auf https://ambientcg.com aussuchen, unten die Kennung eintragen, die alten Dateien loeschen, neu starten.
"""
import argparse, html, io, sys, time, urllib.error, urllib.request, zipfile
from pathlib import Path

# Unser Name -> Kennung bei ambientCG
SOURCES = {
    "Ground_Grass": "Grass004", "Ground_DryGrass": "Ground003", "Ground_ForestFloor": "Ground070", "Ground_Needles": "Ground077",
    "Ground_Moss": "Moss002", "Ground_Dirt": "Ground048", "Ground_Mud": "Ground023", "Ground_Farmland": "Ground104",
    "Ground_Sand": "Ground093C", "Ground_Beach": "Ground054", "Ground_Gravel": "Gravel022", "Ground_Snow": "Snow010A",
    "Ground_Ice": "Ice002", "Ground_Tundra": "Ground068", "Ground_CrackedEarth": "Ground103", "Ground_Lava": "Lava004",
    "Ground_JungleFloor": "Ground037", "Rock_Granite": "Rock030", "Rock_Limestone": "Rock062", "Rock_Sandstone": "Rock029",
    "Wall_Planks": "Planks009", "Wall_Logs": "Logs001", "Wall_FieldStone": "Bricks089", "Wall_CastleStone": "Bricks096",
    "Wall_RomanBrick": "Bricks094", "Wall_RomanBlocks": "Bricks083", "Wall_Plaster": "Plaster001", "Wall_Clay": "Clay002",
    "Wall_Marble": "Marble012", "Floor_Planks": "Planks037A", "Floor_Flagstone": "PavingStones131", "Floor_Mosaic": "Tiles131",
    "Floor_Cobblestone": "PavingStones046", "Floor_RomanRoad": "PavingStones128", "Roof_Shingles": "WoodSiding013",
    "Roof_Thatch": "ThatchedRoof001A", "Roof_RomanTiles": "RoofingTiles013A", "Roof_Slate": "RoofingTiles001", "Roof_Turf": "Grass001",
    "Bark_Oak": "Bark012", "Bark_Pine": "Bark014", "Material_Iron": "Metal017", "Material_Bronze": "Metal013",
    "Material_Leather": "Leather014", "Material_Linen": "Fabric019",
}
# Endung im Archiv -> Endung bei uns. NormalDX ist das Format von Unreal.
MAPS = {"_Color.jpg": "", "_NormalDX.jpg": "_N", "_Roughness.jpg": "_R"}


def fetch(base, asset, size):
    url = f"{base}/get?file={asset}_{size}-JPG.zip"
    request = urllib.request.Request(url, headers={"User-Agent": "texture-downloader/1.0"})
    with urllib.request.urlopen(request, timeout=120) as response:
        return zipfile.ZipFile(io.BytesIO(response.read()))


def write_overview(out):
    """Jede Textur viermal nebeneinander, damit man die Wiederholung sieht"""
    parts = ['<!DOCTYPE html><meta charset="utf-8"><title>Fototexturen</title><style>body{background:#181818;color:#ddd;'
             "font-family:sans-serif}figure{display:inline-block;margin:6px}div{width:240px;height:240px;background-size:120px}"
             "figcaption{font-size:12px}</style>"]
    for name, asset in SOURCES.items():
        if (out / f"{name}.jpg").exists():
            parts.append(f"<figure><div style=\"background-image:url('{name}.jpg')\"></div>"
                         f"<figcaption>{html.escape(name)} ({html.escape(asset)})</figcaption></figure>")
    (out / "uebersicht.html").write_text("\n".join(parts), encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", nargs="+", default=list(SOURCES), choices=list(SOURCES), metavar="NAME")
    parser.add_argument("--size", default="1K", choices=["1K", "2K"], help="Kantenlaenge (Standard: 1K)")
    parser.add_argument("--out", type=Path, default=Path.home() / "owg-bilder" / "Fototexturen")
    parser.add_argument("--base", default="https://ambientcg.com", help=argparse.SUPPRESS)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    failed = []
    todo = [name for name in args.only if not (args.out / f"{name}.jpg").exists()]
    for index, name in enumerate(todo, 1):
        asset = SOURCES[name]
        try:
            archive = fetch(args.base, asset, args.size)
            files = {ending: next((n for n in archive.namelist() if n.endswith(ending)), None) for ending in MAPS}
            missing = [ending for ending, member in files.items() if not member and ending != "_Roughness.jpg"]
            if missing:
                raise ValueError(f"im Archiv fehlt {', '.join(missing)}")
            # Die Farbe zuletzt: An ihr erkennt ein neuer Lauf, dass alles da ist.
            for ending in reversed(MAPS):
                if files[ending]:
                    (args.out / f"{name}{MAPS[ending]}.jpg").write_bytes(archive.read(files[ending]))
            print(f"{index}/{len(todo)} {name} ({asset})", flush=True)
        except (OSError, ValueError, zipfile.BadZipFile) as error:
            failed.append(name)
            print(f"{index}/{len(todo)} [FEHLER] {name} ({asset}): {error}", flush=True)
        time.sleep(1)  # die Seite ist kostenlos, nicht ueberlasten
    write_overview(args.out)
    print(f"Fertig: {len(todo) - len(failed)} Texturen. Uebersicht: {args.out / 'uebersicht.html'}")
    if failed:
        sys.exit(f"Nicht geladen: {', '.join(failed)}")


if __name__ == "__main__":
    main()
