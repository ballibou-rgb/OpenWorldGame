#!/usr/bin/env python3
"""Macht aus den Rohmodellen von Tools/comfyui/modelle.py Spielmodelle: Tools/models/bauteile/. Anleitung: Docs/COMFYUI.md, Teil D
Laeuft mit dem Python von ComfyUI, einmalig dazu: ~/ComfyUI/venv/bin/pip install meshoptimizer

bauteile.py                      alle Modelle aus ~/owg-bilder/Modelle
bauteile.py --only Chest         nur dieses
bauteile.py --turn Chest=90      um 90 Grad drehen. Wird gemerkt.
Jedes Modell wird gerade gestellt, auf die Groesse aus den Spieldaten gebracht und bekommt drei Stufen fuer nah, mittel und fern.
"""
import argparse
import io
import json
import struct
import sys
from pathlib import Path

import numpy as np
from PIL import Image

from aufbereiten import DTYPES, WIDTHS, simplify, write_glb

HERE = Path(__file__).resolve().parent
DATA = HERE.parent.parent / "Content/OWG/Data/Buildables.json"
SHARES = (1.0, 0.25, 0.06)
MOST_STRETCH = 1.25  # so stark darf ein Modell verzerrt werden, um in seinen Platz zu passen
TEXTURE_SIZE = 1024
EPOCHS = ("Roman", "Medieval", "Norse")
# Laenge in Metern, wo die uebliche Rechnung nicht passt. Sonst ist ein Tier anderthalbmal so lang wie seine Hoehe in Animals.json.
LENGTHS = {"Animal_Bee": 0.6, "Animal_Whale": 9.0, "Animal_Orca": 5.5, "Animal_Shark": 3.2, "Animal_Dolphin": 2.4, "Animal_Ostrich": 2.2, "Animal_WaspNest": 0.4, "Animal_Crocodile": 3.0}
VARIETY = ("Young", "Old", "CoatA", "CoatB", "Scarred", "Alpha")  # alle so gross wie das erwachsene Tier, das Spiel macht sie kleiner oder groesser


def load_rows():
    """Groesse jedes Modells. Bauteile muessen in ihren Platz passen, alles andere behaelt seine Form: length oder height in Metern."""
    read = lambda name: json.loads((DATA.parent / f"{name}.json").read_text("utf-8"))
    rows = {row["Name"]: row for row in read("Buildables")}
    rows.update({f"{name}_{epoch}": row for name, row in list(rows.items()) for epoch in EPOCHS})
    for row in read("Animals"):
        name = f"Animal_{row['Name']}"
        rows[name] = {"height": row["Size"]} if row["bHuman"] else {"length": LENGTHS.get(name, row["Size"] * 1.5)}
    rows.update({f"{name}_{kind}": row for name, row in list(rows.items()) if name.startswith("Animal_") for kind in VARIETY})
    rows.update({f"Master{row['Name']}": {"height": 1.8} for row in read("Masters")})
    rows.update({row["Name"]: {"height": row["LookHeight"] or row["Height"]} for row in read("ResourceNodes")})
    rows["CartModel"] = {"length": 3.0}
    return rows


def read_glb(path):
    raw = path.read_bytes()
    length = struct.unpack_from("<I", raw, 12)[0]
    data, blob = json.loads(raw[20:20 + length]), raw[28 + length:]

    def view(index):
        entry = data["bufferViews"][index]
        start = entry.get("byteOffset", 0)
        return blob[start:start + entry["byteLength"]]

    def read(index):
        accessor = data["accessors"][index]
        kind, width = DTYPES[accessor["componentType"]], WIDTHS[accessor["type"]]
        return np.frombuffer(view(accessor["bufferView"]), kind, accessor["count"] * width, accessor.get("byteOffset", 0)).reshape(-1, width)

    primitive = data["meshes"][0]["primitives"][0]
    material, attributes = data["materials"][primitive["material"]], primitive["attributes"]

    def image(reference):
        return Image.open(io.BytesIO(view(data["images"][data["textures"][reference["index"]]["source"]]["bufferView"]))).convert("RGB")

    maps = material["pbrMetallicRoughness"]
    part = {"points": read(attributes["POSITION"]).astype(np.float32), "normals": read(attributes["NORMAL"]).astype(np.float32),
            "uv": read(attributes["TEXCOORD_0"]).astype(np.float32), "triangles": read(primitive["indices"]).reshape(-1, 3).astype(np.uint32)}
    return part, image(maps["baseColorTexture"]), image(maps["metallicRoughnessTexture"]), image(material["normalTexture"])


def turned(points, degrees):
    a = np.radians(degrees)
    return points @ np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]], np.float32).T


def straighten(points):
    """Winkel, bei dem das Modell am wenigsten Grundflaeche braucht. Runde Dinge bleiben, wie sie sind."""
    sample = points[:: max(1, len(points) // 4000)]
    areas = [np.ptp(turned(sample, a)[:, [0, 2]], 0).prod() for a in range(-45, 45)]
    best = int(np.argmin(areas)) - 45
    return best if min(areas) < 0.93 * areas[45] else 0


def build(name, row, folder, out, turn):
    part, color, surface, normal = read_glb(folder / f"{name}.glb")
    if "SizeX" in row:
        target = np.array([row["SizeX"], row["SizeZ"], row["SizeY"]], np.float32)  # Hoehe ist hier die zweite Achse
        angle = straighten(part["points"])
        size = np.ptp(turned(part["points"], angle), 0)
        if (size[0] > size[2]) != (target[0] > target[2]) and max(target[0], target[2]) > 1.15 * min(target[0], target[2]):
            angle += 90
    else:
        # Tiere und Karren liegen laengs zur Laufrichtung, Menschen und Pflanzen bleiben stehen, wie sie sind.
        angle = 0
        if "length" in row:
            angle = straighten(part["points"])
            size = np.ptp(turned(part["points"], angle), 0)
            angle += 90 if size[2] > size[0] else 0
        size = np.ptp(turned(part["points"], angle + turn), 0)
        target = size * (row["length"] / size.max() if "length" in row else row["height"] / size[1])
    angle += turn
    points = turned(part["points"], angle)
    size = np.ptp(points, 0)
    scale = target / size
    middle = float(np.exp(np.log(scale).mean()))
    scale = np.clip(scale, middle / MOST_STRETCH, middle * MOST_STRETCH)
    scale *= min(1.0, float((1.05 * target / (size * scale)).min()))
    points = points * scale
    points -= np.array([(points[:, 0].min() + points[:, 0].max()) / 2, points[:, 1].min(), (points[:, 2].min() + points[:, 2].max()) / 2], np.float32)
    material = f"Teil_{name}"
    part = {**part, "points": points.astype(np.float32), "normals": (turned(part["normals"], angle) / scale).astype(np.float32), "name": material, "leaf": False}

    report = []
    for level, share in enumerate(SHARES):
        small = simplify(part, max(60, int(len(part["triangles"]) * share)))
        write_glb(out / f"{name}_LOD{level}.glb", [small])
        report.append(len(small["triangles"]))
    square = (TEXTURE_SIZE, TEXTURE_SIZE)
    color.resize(square, Image.LANCZOS).save(out / f"{material}_C.jpg", quality=88)
    pixels = np.asarray(normal).copy()
    pixels[..., 1] = 255 - pixels[..., 1]  # OpenGL nach DirectX, so will es Unreal
    Image.fromarray(pixels).resize(square, Image.LANCZOS).save(out / f"{material}_N.jpg", quality=90)
    values = np.asarray(surface)  # Gruen = Rauheit, Blau = Metall. Bei uns: Rot = Rauheit, Gruen = Metall
    Image.fromarray(np.stack([values[..., 1], values[..., 2], values[..., 2]], -1)).resize(square, Image.LANCZOS).save(out / f"{material}_R.jpg", quality=88, subsampling=0)
    size = np.ptp(points, 0)
    print(f"{name:24} {size[0]:.2f} x {size[2]:.2f} m, {size[1]:.2f} m hoch (Platz {target[0]:.2f} x {target[2]:.2f} x {target[1]:.2f}), gedreht {angle}, Dreiecke {report}", flush=True)
    return {"name": name, "turn": turn, "materials": [{"name": material, "leaf": False, "metal": True}]}


def main():
    rows = load_rows()
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", nargs="+", default=[], choices=list(rows), metavar="NAME")
    parser.add_argument("--turn", nargs="+", default=[], metavar="NAME=GRAD")
    parser.add_argument("--roh", type=Path, default=Path.home() / "owg-bilder" / "Modelle")
    parser.add_argument("--out", type=Path, default=HERE / "bauteile")
    args = parser.parse_args()
    try:
        turns = {name: int(degrees) for name, degrees in (entry.split("=") for entry in args.turn)}
    except ValueError:
        parser.error("--turn erwartet zum Beispiel Chest=90")
    wanted = args.only or list(turns) or [name for name in rows if (args.roh / f"{name}.glb").exists()]
    missing = [name for name in wanted if name not in rows or not (args.roh / f"{name}.glb").exists()]
    if missing or not wanted:
        sys.exit(f"[FEHLER] Kein Rohmodell in {args.roh}: {', '.join(missing) or 'Ordner ist leer'}")
    args.out.mkdir(parents=True, exist_ok=True)
    known = args.out / "bauteile.json"
    entries = {e["name"]: e for e in json.loads(known.read_text("utf-8"))} if known.exists() else {}
    failed = []
    for name in wanted:
        try:
            entries[name] = build(name, rows[name], args.roh, args.out, turns.get(name, entries.get(name, {}).get("turn", 0)))
        except Exception as error:  # Ein kaputtes Modell soll die anderen nicht aufhalten.
            failed.append(name)
            print(f"{name}: uebersprungen ({type(error).__name__}: {error})", flush=True)
    known.write_text(json.dumps([entries[n] for n in rows if n in entries], indent=1) + "\n", "utf-8")
    if failed:
        print(f"Nicht brauchbar, bitte neu machen: {', '.join(failed)}   Zum Beispiel:  ./grafik 3d {failed[0]}")
    print(f"Fertig: {len(wanted) - len(failed)} Modelle in {args.out}")


if __name__ == "__main__":
    main()
