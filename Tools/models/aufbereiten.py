#!/usr/bin/env python3
"""Macht aus den Scans von Poly Haven (Lizenz CC0) kleine Modelle fuers Spiel: Tools/models/natur/. Braucht: pip install numpy scipy pillow meshoptimizer

Das Ergebnis liegt schon im Repo. Nur noetig, um Modelle zu aendern oder zu ergaenzen.
aufbereiten.py [--only Fir_A Rock_A]    laedt fehlende Scans nach --roh (Standard: ~/owg-bilder/Scans, etwa 700 MB)
"""
import argparse
import concurrent.futures
import json
import struct
import urllib.request
from pathlib import Path

import meshoptimizer
import numpy as np
from PIL import Image, ImageFilter
from scipy.ndimage import distance_transform_edt
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components

HERE = Path(__file__).resolve().parent
# Name im Spiel -> Scan und die Teile daraus. "streuen": so viele Stueck zufaellig auf so vielen Metern verteilt
MODELS = {
    "Fir_A": ("fir_sapling_medium", ["fir_sapling_medium_a"]), "Fir_B": ("fir_sapling_medium", ["fir_sapling_medium_b"]),
    "Fir_C": ("fir_sapling_medium", ["fir_sapling_medium_c"]),
    "Broadleaf_A": ("jacaranda_tree", [""]), "Broadleaf_B": ("tree_small_02", [""]), "Broadleaf_C": ("island_tree_01", [""]), "Broadleaf_D": ("island_tree_02", [""]),
    "Acacia_A": ("searsia_burchellii", ["_large"]), "Acacia_B": ("searsia_burchellii", ["_medium"]),
    "Tropical_A": ("pachira_aquatica_01", ["bark_d", "leaves_d"]), "Tropical_B": ("pachira_aquatica_01", ["bark_c", "leaves_c"]),
    "DeadTree_A": ("dead_quiver_trunk", [""]), "Stump_A": ("tree_stump_01", [""]),
    "Rock_A": ("rock_moss_set_01", ["rock01"]), "Rock_B": ("rock_moss_set_01", ["rock02"]), "Rock_C": ("rock_moss_set_01", ["rock04"]), "Rock_D": ("rock_moss_set_01", ["rock06"]),
    "Boulder_A": ("boulder_01", [""]), "Boulder_B": ("namaqualand_boulder_02", [""]), "Stone_A": ("stone_01", [""]), "Stone_B": ("rock_07", [""]),
    "Fern_A": ("fern_02", ["fern_02_b"]), "Fern_B": ("fern_02", ["fern_02_c"]),
    "Bush_A": ("shrub_02", ["shrub_02_a"]), "Bush_B": ("shrub_02", ["shrub_02_b"]), "Bush_C": ("shrub_02", ["shrub_02_d"]),
    "Herb_A": ("shrub_03", [""], 7, 0.22), "Herb_B": ("nettle_plant", ["tall", "medium"], 9, 0.16), "Herb_C": ("weed_plant_02", [""], 5, 0.2),
    "Flower_A": ("dandelion_01", [""], 5, 0.3),
    "Grass_A": ("grass_medium_02", ["_c", "_d", "_e"], 26, 0.55), "Grass_B": ("grass_bermuda_01", ["medium", "tall", "small"], 60, 0.35),
}
TREES = ("Fir", "Broadleaf", "Acacia")
# Dreiecke je Stufe: Laub, Holz. Bei allem anderen zaehlt die Summe.
TREE_LODS = ((40000, 12000), (11000, 3000), (4000, 700))
GROW = (2.3, 3.6, 5.5)  # hoechstens so viel groesser werden die uebrigen Zweige je Stufe
OTHER_LODS = {"Rock": (6000, 1500, 300), "Boulder": (6000, 1500, 300), "Stump": (5000, 1200, 250), "DeadTree": (5000, 1200, 250), "Stone": (1200, 300, 80),
              "Tropical": (16000, 5000, 1200), "Bush": (5000, 1500, 400), "Fern": (2400, 800, 240), "Grass": (4200, 1300, 360), "Herb": (5000, 1500, 400), "Flower": (5000, 1500, 400)}
DTYPES = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}


# ---------------------------------------------------------------- Laden

def fetch(url):
    return urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "asset-downloader/1.0"}), timeout=170).read()


def download(asset, folder):
    if (folder / asset / "fertig").exists():
        return
    files = json.loads(fetch(f"https://api.polyhaven.com/files/{asset}"))
    entry = files["gltf"]["1k"]["gltf"]
    wanted = {f"{asset}.gltf": entry["url"], **{name: value["url"] for name, value in entry["include"].items()}}
    for name, value in files.items():
        if "alpha" in name.lower() or "opacity" in name.lower():
            url = value["1k"]["png"]["url"]
            wanted["textures/" + url.rsplit("/", 1)[1]] = url
    for name, url in wanted.items():
        path = folder / asset / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(fetch(url))
    (folder / asset / "fertig").touch()
    print("geladen:", asset, flush=True)


class Scan:
    def __init__(self, folder, asset):
        self.folder = folder / asset
        self.data = json.loads((self.folder / f"{asset}.gltf").read_text("utf-8"))
        self.buffers = [np.fromfile(self.folder / b["uri"], np.uint8) for b in self.data["buffers"]]

    def read(self, index):
        accessor = self.data["accessors"][index]
        view = self.data["bufferViews"][accessor["bufferView"]]
        kind, width = DTYPES[accessor["componentType"]], WIDTHS[accessor["type"]]
        size = np.dtype(kind).itemsize * width
        start, stride = view.get("byteOffset", 0) + accessor.get("byteOffset", 0), view.get("byteStride") or size
        raw = np.lib.stride_tricks.as_strided(self.buffers[view["buffer"]][start:], (accessor["count"], size), (stride, 1)).copy()
        return raw.reshape(-1).view(kind).reshape(accessor["count"], width)

    def parts(self, node):
        """Je Material ein Teil, gedreht und skaliert wie im Scan, aber ohne dessen Platz in der Reihe"""
        w = node.get("rotation", [0, 0, 0, 1])
        x, y, z, w = w
        turn = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                         [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]], np.float32)
        scale = np.array(node.get("scale", [1, 1, 1]), np.float32)
        for primitive in self.data["meshes"][node["mesh"]]["primitives"]:
            attributes, material = primitive["attributes"], self.data["materials"][primitive["material"]]
            yield {"material": material, "points": (self.read(attributes["POSITION"]).astype(np.float32) * scale) @ turn.T, "normals": self.read(attributes["NORMAL"]).astype(np.float32) @ turn.T,
                   "uv": self.read(attributes["TEXCOORD_0"]).astype(np.float32), "triangles": self.read(primitive["indices"]).reshape(-1, 3).astype(np.uint32)}

    def image(self, reference):
        return self.folder / self.data["images"][self.data["textures"][reference["index"]]["source"]]["uri"]


# ---------------------------------------------------------------- Verkleinern

def components(part):
    """Zusammenhaengende Stuecke: ein Blatt, ein Zweig"""
    t = part["triangles"]
    graph = coo_matrix((np.ones(len(t) * 2, np.int8), (np.r_[t[:, 0], t[:, 1]], np.r_[t[:, 1], t[:, 2]])), (len(part["points"]),) * 2)
    return connected_components(graph, directed=False)


def compact(part, triangles):
    used, inverse = np.unique(triangles, return_inverse=True)
    return {**part, "points": part["points"][used], "normals": part["normals"][used], "uv": part["uv"][used], "triangles": inverse.reshape(-1, 3).astype(np.uint32)}


def simplify(part, target):
    if len(part["triangles"]) <= target:
        return part
    count, label = components(part)
    if count > 200:  # viele duenne Zweige: die groessten behalten, der Rest faellt unter dem Laub nicht auf
        low, high = np.full((count, 3), np.inf), np.full((count, 3), -np.inf)
        np.minimum.at(low, label, part["points"])
        np.maximum.at(high, label, part["points"])
        order = np.argsort(-np.linalg.norm(high - low, axis=1))
        sizes = np.bincount(label[part["triangles"][:, 0]], minlength=count)[order]
        keep = np.zeros(count, bool)
        keep[order[:max(1, int(np.searchsorted(np.cumsum(sizes), target * 5)))]] = True
        part = compact(part, part["triangles"][keep[label[part["triangles"][:, 0]]]])
    points, indices = np.ascontiguousarray(part["points"]), np.ascontiguousarray(part["triangles"].reshape(-1))
    result = np.zeros_like(indices)
    size = meshoptimizer.simplify(result, indices, points, len(indices), len(points), points.strides[0], target * 3, 0.08)
    if size > target * 3 * 1.5:  # Raender und Nahtstellen blockieren: dann ohne Ruecksicht auf sie
        size = meshoptimizer.simplify_sloppy(result, indices, points, len(indices), len(points), points.strides[0], target * 3, 0.5)
    return compact(part, result[:size].reshape(-1, 3))


def make_cards(part, target, random, mask, most):
    """Ersetzt jeden Zweig durch ein ebenes Rechteck mit demselben Bildausschnitt. Fehlen Zweige, werden die uebrigen groesser."""
    count, label = components(part)
    weight = np.bincount(label, minlength=count).astype(np.float64)
    ones = np.ones(len(label))
    uv = np.c_[part["uv"].astype(np.float64), ones]
    # Ausgleichsrechnung je Zweig: Punkt = Matrix * (u, v, 1)
    left = np.stack([[np.bincount(label, uv[:, a] * uv[:, b], count) for b in range(3)] for a in range(3)]).transpose(2, 0, 1)
    right = np.stack([[np.bincount(label, uv[:, a] * part["points"][:, c], count) for c in range(3)] for a in range(3)]).transpose(2, 0, 1)
    left += np.eye(3) * 1e-7
    solution = np.linalg.solve(left, right)
    low, high = np.full((count, 2), np.inf), np.full((count, 2), -np.inf)
    np.minimum.at(low, label, part["uv"])
    np.maximum.at(high, label, part["uv"])
    normals = np.stack([np.bincount(label, part["normals"][:, c], count) for c in range(3)], 1)
    span = (high - low).prod(1)
    # Rindenstuecke haben keinen Umriss, als Rechteck waeren sie Bretter. Der Ast darunter ist schon als Holz da.
    total = np.pad(mask, ((1, 0), (1, 0))).astype(np.float64).cumsum(0).cumsum(1) / 255
    height, width = mask.shape
    x0, y0 = np.floor(np.clip(low, 0, 1).T * [[width], [height]]).astype(int)
    x1, y1 = np.ceil(np.clip(high, 0, 1).T * [[width], [height]]).astype(int)
    filled = (total[y1, x1] - total[y0, x1] - total[y1, x0] + total[y0, x0]) / np.maximum(1, (x1 - x0) * (y1 - y0))
    # Stark gebogene Zweige lassen sich nicht durch eine Ebene ersetzen.
    near, far = np.full((count, 3), np.inf), np.full((count, 3), -np.inf)
    np.minimum.at(near, label, part["points"])
    np.maximum.at(far, label, part["points"])
    size = np.linalg.norm(solution[:, 0] * (high - low)[:, :1], axis=1) + np.linalg.norm(solution[:, 1] * (high - low)[:, 1:], axis=1)
    order = random.permutation(np.flatnonzero((weight >= 3) & (span > 1e-6) & (filled < 0.88) & (size < 2.5 * np.linalg.norm(far - near, axis=1))))
    keep = order[:target // 2]
    grow = min(most, (len(order) / max(1, len(keep))) ** 0.5)
    corners = np.stack([np.stack([(high if cx else low)[keep, 0], (high if cy else low)[keep, 1]], 1) for cx, cy in ((0, 0), (1, 0), (1, 1), (0, 1))], 1)
    points = np.einsum("nij,njk->nik", np.concatenate([corners, np.ones((*corners.shape[:2], 1))], 2), solution[keep])
    middle = points.mean(1, keepdims=True)
    points = middle + (points - middle) * grow
    # Licht wie bei einer runden Krone: halb die Richtung des Blatts, halb von der Mitte des Baums nach aussen
    center = np.median(part["points"], 0)
    outward = middle[:, 0] - center
    outward /= np.linalg.norm(outward, axis=1, keepdims=True) + 1e-6
    own = normals[keep] / (np.linalg.norm(normals[keep], axis=1, keepdims=True) + 1e-6)
    own *= np.sign((own * outward).sum(1, keepdims=True) + 1e-6)
    shade = own * 0.5 + outward * 0.6
    shade /= np.linalg.norm(shade, axis=1, keepdims=True) + 1e-6
    first = np.arange(len(keep), dtype=np.uint32)[:, None] * 4
    triangles = np.concatenate([first + [0, 1, 2], first + [0, 2, 3]], 0).astype(np.uint32)
    return {**part, "points": points.reshape(-1, 3).astype(np.float32), "normals": np.repeat(shade, 4, 0).astype(np.float32), "uv": corners.reshape(-1, 2).astype(np.float32), "triangles": triangles}


def scatter(groups, count, radius, random):
    """Ein Bueschel aus einzelnen Halmen"""
    result = []
    for index in range(count):
        angle, distance = random.uniform(0, 2 * np.pi), radius * random.uniform() ** 0.6
        turn, size = random.uniform(0, 2 * np.pi), random.uniform(0.75, 1.2)
        matrix = np.array([[np.cos(turn), 0, np.sin(turn)], [0, 1, 0], [-np.sin(turn), 0, np.cos(turn)]], np.float32)
        for part in groups[index % len(groups)]:
            base = part["points"] - np.array([np.median(part["points"][:, 0]), 0, np.median(part["points"][:, 2])], np.float32)
            result.append({**part, "points": (base * size) @ matrix.T + np.array([np.cos(angle) * distance, 0, np.sin(angle) * distance], np.float32), "normals": part["normals"] @ matrix.T})
    return result


def merge(parts):
    by_material = {}
    for part in parts:
        by_material.setdefault(part["name"], []).append(part)
    merged = []
    for group in by_material.values():
        offsets = np.cumsum([0] + [len(p["points"]) for p in group])
        merged.append({**group[0], **{k: np.concatenate([p[k] for p in group]) for k in ("points", "normals", "uv")},
                       "triangles": np.concatenate([p["triangles"] + o for p, o in zip(group, offsets)]).astype(np.uint32)})
    return merged


# ---------------------------------------------------------------- Schreiben

def write_glb(path, parts):
    """Ein Netz, je Material ein Abschnitt. Ohne Bilder, die kommen beim Import ueber den Materialnamen dazu."""
    blob, views, accessors, primitives = bytearray(), [], [], []

    def add(array, kind, component, target, bounds=False):
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": array.nbytes, "target": target})
        accessors.append({"bufferView": len(views) - 1, "componentType": component, "count": array.size // WIDTHS[kind], "type": kind,
                          **({"min": array.min(0).tolist(), "max": array.max(0).tolist()} if bounds else {})})
        blob.extend(array.tobytes())
        return len(accessors) - 1

    for index, part in enumerate(parts):
        normals = part["normals"] / (np.linalg.norm(part["normals"], axis=1, keepdims=True) + 1e-9)
        primitives.append({"material": index, "indices": add(part["triangles"].reshape(-1).astype(np.uint32), "SCALAR", 5125, 34963), "attributes": {
            "POSITION": add(part["points"].astype("<f4"), "VEC3", 5126, 34962, True), "NORMAL": add(normals.astype("<f4"), "VEC3", 5126, 34962),
            "TEXCOORD_0": add(part["uv"].astype("<f4"), "VEC2", 5126, 34962)}})
    while len(blob) % 4:
        blob.append(0)
    name = path.stem
    data = {"asset": {"version": "2.0", "generator": "OpenWorldGame"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": name}],
            "meshes": [{"name": name, "primitives": primitives}], "materials": [{"name": p["name"], "doubleSided": p["leaf"]} for p in parts],
            "buffers": [{"byteLength": len(blob)}], "bufferViews": views, "accessors": accessors}
    text = json.dumps(data, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    path.write_bytes(struct.pack("<III", 0x46546C67, 2, 28 + len(text) + len(blob)) + struct.pack("<II", len(text), 0x4E4F534A) + text + struct.pack("<II", len(blob), 0x004E4942) + bytes(blob))


def write_textures(scan, material, name, leaf, out):
    if (out / f"{name}_C.jpg").exists():
        return
    maps = material["pbrMetallicRoughness"]
    color = np.asarray(Image.open(scan.image(maps["baseColorTexture"])).convert("RGB"))
    if leaf:
        source = scan.image(maps["baseColorTexture"]).name
        stem = source.replace("_diff_1k.jpg", "")
        alpha = next(f for f in sorted((scan.folder / "textures").iterdir()) if f.name.startswith(stem) and ("alpha" in f.name or "opacity" in f.name))
        mask = np.asarray(Image.open(alpha).convert("L"))
        # Den Rand der Blaetter nach aussen verlaengern, sonst gibt es in der Ferne schwarze Saeume.
        nearest = distance_transform_edt(mask < 128, return_distances=False, return_indices=True)
        color = color[nearest[0], nearest[1]]
        if "fir" in name:  # Nadeln sind so duenn, dass sie in der Ferne verschwaenden
            mask = np.asarray(Image.fromarray(mask).filter(ImageFilter.MaxFilter(5)))
        Image.fromarray(mask).save(out / f"{name}_A.jpg", quality=80)
    Image.fromarray(color).save(out / f"{name}_C.jpg", quality=86)
    normal = np.asarray(Image.open(scan.image(material["normalTexture"])).convert("RGB")).copy()
    normal[..., 1] = 255 - normal[..., 1]  # OpenGL nach DirectX, so will es Unreal
    Image.fromarray(normal).resize((512, 512) if leaf else (1024, 1024), Image.LANCZOS).save(out / f"{name}_N.jpg", quality=88)
    rough = Image.open(scan.image(maps["metallicRoughnessTexture"])).convert("RGB").getchannel("G")
    rough.resize((512, 512), Image.LANCZOS).save(out / f"{name}_R.jpg", quality=80)


def is_leaf(material, name):
    return any(word in name for word in ("leaves", "twig", "fern", "grass", "shrub", "nettle", "dandelion", "weed")) and "branches" not in name


def build(model, folder, out):
    asset, wanted, *spread = MODELS[model]
    scan, random = Scan(folder, asset), np.random.default_rng(sum(map(ord, model)))
    groups = []
    for node in scan.data["nodes"]:
        if any(word in node["name"] for word in wanted):
            group = []
            for part in scan.parts(node):
                # Der Name folgt aus dem Bild: Zwei Materialien mit demselben Bild sind bei uns eines.
                source = scan.image(part["material"]["pbrMetallicRoughness"]["baseColorTexture"]).name.replace("_diff_1k.jpg", "")
                leaf = is_leaf(part["material"], part["material"]["name"]) or is_leaf(part["material"], source)
                part["name"], part["leaf"] = source + ("_leaf" if leaf and "leaves" not in source and "twig" not in source and asset == "searsia_burchellii" else ""), leaf
                write_textures(scan, part["material"], part["name"], leaf, out)
                group.append(part)
            groups.append(group)
    parts = merge(scatter(groups, *spread, random) if spread else [part for group in groups for part in group])
    # Mitte ueber den Nullpunkt, Unterkante auf den Boden
    points = np.concatenate([p["points"] for p in parts])
    foot = points[points[:, 1] < points[:, 1].min() + 0.05 * np.ptp(points[:, 1])] if model.startswith(TREES) else points
    shift = np.array([(foot[:, 0].min() + foot[:, 0].max()) / 2, points[:, 1].min(), (foot[:, 2].min() + foot[:, 2].max()) / 2], np.float32)
    for part in parts:
        part["points"] = part["points"] - shift
    report = []
    for level in range(3):
        if model.startswith(TREES):
            leaves, wood = TREE_LODS[level]
            total = sum(len(p["triangles"]) for p in parts if not p["leaf"])
            small = [make_cards(p, leaves, random, np.asarray(Image.open(out / f"{p['name']}_A.jpg")), GROW[level]) if p["leaf"] else simplify(p, max(60, int(wood * (len(p["triangles"]) / total) ** 0.6))) for p in parts]
        else:
            target, total = OTHER_LODS[model.rsplit("_", 1)[0]][level], sum(len(p["triangles"]) for p in parts)
            small = [simplify(p, max(12, target * len(p["triangles"]) // total)) for p in parts]
        write_glb(out / f"{model}_LOD{level}.glb", small)
        report.append(sum(len(p["triangles"]) for p in small))
    size = np.ptp(np.concatenate([p["points"] for p in parts]), 0)
    print(f"{model:12} {size[0]:.1f} x {size[2]:.1f} m, {size[1]:.1f} m hoch, Dreiecke {report}", flush=True)
    return {"name": model, "materials": [{"name": p["name"], "leaf": p["leaf"]} for p in parts]}


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--roh", type=Path, default=Path.home() / "owg-bilder" / "Scans")
    parser.add_argument("--out", type=Path, default=HERE / "natur")
    parser.add_argument("--only", nargs="+", default=list(MODELS), choices=list(MODELS), metavar="NAME")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        list(pool.map(lambda asset: download(asset, args.roh), sorted({MODELS[m][0] for m in args.only})))
    known = args.out / "natur.json"
    entries = {e["name"]: e for e in json.loads(known.read_text("utf-8"))} if known.exists() else {}
    entries.update({m: build(m, args.roh, args.out) for m in args.only})
    known.write_text(json.dumps([entries[m] for m in MODELS if m in entries], indent=1) + "\n", "utf-8")


if __name__ == "__main__":
    main()
