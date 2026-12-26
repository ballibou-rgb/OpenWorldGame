#!/usr/bin/env python3
"""Fuehrt Weltgenerator, Gelaende und Wasser ohne Engine wirklich aus. 

run.py [ANZAHL_WELTEN]          pruefen
run.py --karte WELTCODE BILD.png [KACHELN]  Karte einer Welt zeichnen, KACHELN je Seite: 12 bis 32
run.py --kugel WELTCODE BILD.png [KACHELN]  dieselbe Welt als Kugel, wie im Spiel auf der Karte
"""
import json
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
FILES = ["OWGGlobe", "OWGLand", "OWGTerrain", "OWGWeather", "OWGWorldGenerator"]


def save_png(pixels, width, height, path):
    lines = b"".join(b"\0" + pixels[y * width * 3:(y + 1) * width * 3] for y in range(height))
    chunk = lambda kind, data: struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(lines, 9)) + chunk(b"IEND", b""))


def draw(points, colors, path):
    """Karte mit Schattierung von Nordwesten, Norden oben"""
    side = int(len(points) ** 0.5)
    lines = []
    for y in range(side):
        line = bytearray([0])
        for x in range(side):
            height, biome = points[y * side + x]
            slope = height - points[max(y - 1, 0) * side + max(x - 1, 0)][0]
            if height < 0:
                deep = min(1.0, -height / 1500)
                rgb = [c * (1 - 0.6 * deep) for c in (52, 116, 150)]
            else:
                rgb = [c * max(0.45, min(1.5, 0.9 + slope / 350)) for c in (colors[biome] if height > 120 else (206, 190, 146))]
            line += bytes(min(255, int(c)) for c in rgb)
        lines.append(bytes(line))
    save_png(b"".join(line[1:] for line in lines), side, side, path)


compiler = next((c for c in ("clang++", "g++") if shutil.which(c)), None) or sys.exit("clang++ oder g++ fehlt")
with tempfile.TemporaryDirectory() as name:
    folder = Path(name)
    own = {f + ".h" for f in FILES} | {"Biomes.inc"}
    sources = [ROOT / f"Source/OWGWorld/{part}/{f}.{kind}" for f in FILES for part, kind in (("Public", "h"), ("Private", "cpp"))] + [HERE / "test.cpp"]
    for source in sources:
        text = re.sub(r'#include "([^"]+)"', lambda m: m[0] if m[1] in own else '#include "Shim.h"', source.read_text("utf-8"))
        (folder / source.name).write_text(text, "utf-8")
    shutil.copy(HERE / "Shim.h", folder)
    start = {row["StartBiome"] for row in json.loads((ROOT / "Content/OWG/Data/Epochs.json").read_text("utf-8"))}
    rows = json.loads((ROOT / "Content/OWG/Data/Biomes.json").read_text("utf-8"))
    (folder / "Biomes.inc").write_text(
        "struct FBiome { const TCHAR* Name; float Temperature; EOWGBiomeLayout Layout; float Height; float Relief; bool bOpenWater; bool bStart; };\nstatic const FBiome Biomes[] = {\n"
        + "".join(f'{{ TEXT("{r["Name"]}"), {r["Temperature"]}f, EOWGBiomeLayout::{r["Layout"]}, {float(r["Height"])}f, {float(r["Relief"])}f, {str(r["bOpenWater"]).lower()}, {str(r["Name"] in start).lower()} }},\n' for r in rows)
        + "};\n", "utf-8")
    subprocess.run([compiler, "-std=c++20", "-O2", "-Wall", "-Wno-unused-variable", "-Wno-range-loop-construct", *map(str, folder.glob("*.cpp")), "-o", str(folder / "test")], check=True)
    if sys.argv[1:2] == ["--kugel"]:
        (folder / "farben").write_text("\n".join(" ".join(map(str, bytes.fromhex(row["Color"]))) for row in rows))
        subprocess.run([str(folder / "test"), sys.argv[2], str(folder / "punkte"), sys.argv[4] if len(sys.argv) > 4 else "12", str(folder / "farben"), str(folder / "kugel")], check=True)
        save_png((folder / "kugel").read_bytes(), 1920, 640, sys.argv[3])
        print(f"Kugel: {sys.argv[3]}")
        sys.exit()
    if sys.argv[1:2] == ["--karte"]:
        subprocess.run([str(folder / "test"), sys.argv[2], str(folder / "punkte"), *sys.argv[4:5]], check=True)
        points = [tuple(map(int, line.split())) for line in (folder / "punkte").read_text().splitlines()]
        draw(points, [tuple(bytes.fromhex(row["Color"])) for row in rows], sys.argv[3])
        print(f"Karte: {sys.argv[3]}")
        sys.exit()
    sys.exit(subprocess.run([str(folder / "test"), *sys.argv[1:]]).returncode)
