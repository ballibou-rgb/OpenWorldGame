#!/usr/bin/env python3
"""Macht aus den Bildern von Bauteilen, Tieren, Menschen und Pflanzen 3D-Modelle, mit TRELLIS.2 in ComfyUI. Braucht nur Python. Anleitung: Docs/COMFYUI.md, Teil D

modelle.py --list                     was ein Modell bekommt und was schon fertig ist
modelle.py --only Workbench Chest     nur diese
modelle.py                            alle, die noch fehlen
modelle.py --only Chest --variants 2  zwei weitere Versuche, sie heissen Chest_2.glb und Chest_3.glb
modelle.py --fast                     nur 4 Durchlaeufe je Schritt, gut zum Ausprobieren
modelle.py --blitz                    wie --fast, dazu halbe Aufloesung ohne die zweite Stufe, am schnellsten
modelle.py --improve                  schnelle Modelle neu und richtig, ebenso alle, deren Bild inzwischen neuer ist
Eingang: ~/owg-bilder/Buildables, Animals, People oder Nature/<Name>.png   Ergebnis: ~/owg-bilder/Modelle/<Name>.glb, danach Tools/models/bauteile.py
"""
import argparse, json, sys, time, urllib.parse, zlib
from pathlib import Path

from generate import DATA, FIGURES, base_name, call, load_fast, save, upload

# Waende, Boeden und Tueren bleiben Kaesten mit Fototextur, sonst passen sie nicht nahtlos aneinander. Boote ebenso, dort steht man auf dem Kasten.
FUNCTIONS = ("OpenFire", "Light", "Station", "Storage", "CoolStorage", "Siege", "Ballista", "Bed", "Inscription")
EXTRA = ("Grave", "StoneHearth", "BearTrap", "Windmill", "PigeonLoft", "WritingDesk", "WarBanner", "RatTrap", "SpineTrap", "WindowWall", "GrandCathedral")
FAST_STEPS = 4
# "solid" gibt es in ComfyUI erst seit dem 18.10.2026. Aeltere legen eine Huelle um das Modell und werfen die innere weg.
REMESH_NEW = {"sign_mode": "solid", "sign_mode.fill": 20.0, "sign_mode.qef": False}
REMESH_OLD = {"sign_mode": "udf", "sign_mode.qef": False, "sign_mode.drop_inverted_components": True, "sign_mode.drop_enclosed_components": False}
FILES = {"UNETLoader": ("unet_name", "diffusion_models"), "VAELoader": ("vae_name", "vae"), "CLIPVisionLoader": ("clip_name", "clip_vision"),
         "LoadBackgroundRemovalModel": ("bg_removal_name", "background_removal"), "LoadMoGeModel": ("model_name", "geometry_estimation")}


def workflow(image, seed, args):
    """Wie die mitgelieferte Vorlage "Pixal3D & Trellis2: Image to Model", nur mit weniger Dreiecken und kleineren Bildern."""
    def node(kind, **inputs):
        return {"class_type": kind, "inputs": inputs}

    def sampler(model, stage, seed, steps, scheduler="normal", cfg=7.5):
        return node("KSampler", model=[model, 0], positive=[stage, 0], negative=[stage, 1], latent_image=[stage, 2], seed=seed, steps=steps, cfg=cfg,
                    sampler_name="euler", scheduler=scheduler, denoise=1.0)

    steps = (lambda count: FAST_STEPS) if args.fast else (lambda count: count)
    graph = {
        "image": node("LoadImage", image=image),
        "cutter": node("LoadBackgroundRemovalModel", bg_removal_name="birefnet.safetensors"),
        "mask": node("RemoveBackground", bg_removal_model=["cutter", 0], image=["image", 0]),
        "crop": node("ImageCropToMask", images=["image", 0], masks=["mask", 0], width=1024, height=1024, pad_factor=1.1, grow_mask=0, background="#000000"),
        "eyes": node("CLIPVisionLoader", clip_name="dino_v3_L_naf_fp32.safetensors"),
        "model": node("UNETLoader", unet_name="trellis_2_int8_convrot.safetensors", weight_dtype="default"),
        "view": node("Trellis2Conditioning", clip_vision_model=["eyes", 0], image=["crop", 0]),
        "shape_vae": node("VAELoader", vae_name="trellis_2_shape_vae_bf16.safetensors"),
        "texture_vae": node("VAELoader", vae_name="trellis_2_texture_vae_bf16.safetensors"),
        # 1. grobe Form
        "a1": node("CFGOverride", model=["model", 0], cfg=1.0, start_percent=0.667, end_percent=1.0),
        "a2": node("RescaleCFG", model=["a1", 0], multiplier=0.7),
        "a3": node("ModelSamplingSD3", model=["a2", 0], shift=5.0),
        "a4": node("EmptyTrellis2LatentStructure", batch_size=1),
        "a5": node("KSampler", model=["a3", 0], positive=["view", 0], negative=["view", 1], latent_image=["a4", 0], seed=seed, steps=steps(12), cfg=7.5,
                   sampler_name="euler", scheduler="normal", denoise=1.0),
        "a6": node("VaeDecodeStructureTrellis2", samples=["a5", 0], vae=["shape_vae", 0], resolution="32"),
        # 2. genaue Form in zwei Stufen
        "b1": node("CFGOverride", model=["model", 0], cfg=1.0, start_percent=0.769, end_percent=1.0),
        "b2": node("RescaleCFG", model=["b1", 0], multiplier=0.5),
        "b3": node("Trellis2ShapeStage", positive=["view", 0], negative=["view", 1], voxel=["a6", 0]),
        "b4": sampler("b2", "b3", seed + 1, steps(20)),
        "b5": node("Trellis2UpsampleStage", positive=["b3", 0], negative=["b3", 1], shape_latent=["b4", 0], vae=["shape_vae", 0], target_resolution=args.detail),
        "b6": sampler("b2", "b5", seed + 1, steps(12), "simple"),
        "b7": node("VaeDecodeShapeTrellis", samples=["b6", 0], vae=["shape_vae", 0]),
        # 3. Farbe, Metall und Rauheit
        "c1": node("Trellis2TextureStage", positive=["b5", 0], negative=["b5", 1], shape_latent=["b6", 0]),
        "c2": sampler("model", "c1", seed + 2, steps(12), cfg=1.0),
        "c3": node("VaeDecodeTextureTrellis", samples=["c2", 0], vae=["texture_vae", 0], shape_subdivides=["b7", 1]),
    }
    if args.pixal:
        graph["model"]["inputs"]["unet_name"] = "pixal3d_int8_convrot.safetensors"
        graph["depth"] = node("LoadMoGeModel", model_name="moge_2_vitl_normal_fp16.safetensors")
        graph["geometry"] = node("MoGeInference", moge_model=["depth", 0], image=["crop", 0], resolution_level=9, fov_x_degrees=0.0, batch_size=4, force_projection=True, apply_mask=True, refine_steps=3)
        graph["angle"] = node("MoGeGeometryToFOV", moge_geometry=["geometry", 0], axis="horizontal", unit="degrees")
        graph["view"] = node("Pixal3DConditioning", clip_vision_model=["eyes", 0], image=["crop", 0], camera_angle_x=["angle", 0])
    if args.blitz:
        # Ohne die Verfeinerung von 512 auf 1024. Form und Farbe rechnen dann mit etwa einem Viertel der Punkte.
        del graph["b5"], graph["b6"]
        graph["b7"]["inputs"]["samples"] = ["b4", 0]
        graph["c1"]["inputs"].update(positive=["b3", 0], negative=["b3", 1], shape_latent=["b4", 0])
    graph.update(finish(["b7", 0], ["c3", 0], args.triangles, 1024 if args.fast else 2048))
    if args.blitz:
        graph["d1"]["inputs"]["resolution"] = 256
    return graph


def finish(mesh, colors, triangles, texture=2048):
    """Vom feinen Rohmodell zum Spielmodell: verkleinern, Oberflaeche abwickeln, Bilder aufbringen"""
    def node(kind, **inputs):
        return {"class_type": kind, "inputs": inputs}
    return {
        "d1": node("RemeshMesh", **{"mesh": mesh, "resolution": 512, **REMESH_NEW, "band": 1.0, "project_back": 0.0,
                                    "fix_poles": False, "smooth_iters": 0, "drop_small_components": 0.01, "precluster_max_verts": 20000000}),
        "d2": node("DecimateMesh", **{"mesh": ["d1", 0], "target_face_count": triangles, "placement_mode": "midpoint"}),
        "d3": node("MeshSmoothNormals", mesh=["d2", 0], crease_angle=180.0),
        "d4": node("UnwrapMesh", mesh=["d3", 0], segmenter="pec", resolution=texture, padding=2, weld_distance=0.0002),
        "d5": node("BakeTextureFromVoxel", mesh=["d4", 0], voxel_colors=colors, texture_size=texture, reference_mesh=mesh),
        "d6": node("BakeNormalMapFromMesh", low_poly=["d4", 0], high_poly=["d1", 0], resolution=texture, cage_distance=0.05, ignore_backfaces=True),
        "d7": node("ApplyTextureToMesh", mesh=["d4", 0], base_color=["d5", 0], metallic=["d5", 1], roughness=["d5", 2], normal_map=["d6", 0]),
        "ende": node("SaveGLB", mesh=["d7", 0], filename_prefix="owg/modell"),
    }


def knows_solid(args):
    info = json.loads(call(f"{args.url}/api/object_info/RemeshMesh"))
    return '"solid"' in json.dumps(info)


def render(graph, args):
    job = json.loads(call(f"{args.url}/api/prompt", {"prompt": graph}))["prompt_id"]
    while True:
        entry = json.loads(call(f"{args.url}/api/history/{job}")).get(job)
        if entry:
            break
        time.sleep(2)
    files = [f for value in entry["outputs"].get("ende", {}).values() if isinstance(value, list) for f in value if isinstance(f, dict) and str(f.get("filename", "")).endswith(".glb")]
    if not files:
        errors = [m[1].get("exception_message", "") for m in entry.get("status", {}).get("messages", []) if m[0] == "execution_error"]
        raise RuntimeError(errors[0].strip() if errors else "ComfyUI hat kein Modell geliefert")
    return call(f"{args.url}/api/view?" + urllib.parse.urlencode({key: files[0].get(key, "") for key in ("filename", "subfolder", "type")}))


def check_files(graph, args):
    """Sagt vor dem Start, welche Datei fehlt, statt nach Minuten abzubrechen"""
    missing = []
    for node in graph.values():
        if node["class_type"] in FILES:
            field, folder = FILES[node["class_type"]]
            info = json.loads(call(f"{args.url}/api/object_info/{node['class_type']}"))
            if not info:
                sys.exit(f"[FEHLER] ComfyUI kennt {node['class_type']} nicht, es ist zu alt. Aktualisieren: Docs/COMFYUI.md, Teil D")
            kind, *options = info[node["class_type"]]["input"]["required"][field]
            known = kind if isinstance(kind, list) else options[0]["options"]
            if node["inputs"][field] not in known:
                missing.append(f"  ComfyUI/models/{folder}/{node['inputs'][field]}")
    if missing:
        sys.exit("[FEHLER] Diese Dateien fehlen (Docs/COMFYUI.md, Teil D). Nach dem Laden ComfyUI neu starten:\n" + "\n".join(sorted(set(missing))))


def main():
    rows = json.loads((DATA / "Buildables.json").read_text("utf-8"))
    prompts = json.loads((Path(__file__).resolve().parent / "prompts.json").read_text("utf-8"))["sections"]
    folder_of = {name: section for section in ("Buildables", *FIGURES) for name in prompts[section]["prompts"]}
    shapes = {r["Name"] for r in rows if r["Function"] in FUNCTIONS or r["Name"] in EXTRA}
    wanted = [name for name in prompts["Buildables"]["prompts"] if (name if name in shapes else base_name(name)) in shapes]
    # Gibt es ein Teil in allen drei Epochen, braucht es die allgemeine Fassung nicht als Modell.
    wanted = [name for name in wanted if f"{name}_Roman" not in folder_of]
    wanted += [name for name in folder_of if folder_of[name] in FIGURES]
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--only", nargs="+", default=wanted, choices=list(folder_of), metavar="NAME")
    parser.add_argument("--section", choices=["Buildables", *FIGURES], help="nur dieser Bereich")
    parser.add_argument("--list", action="store_true", help="nur anzeigen, was fehlt")
    parser.add_argument("--variants", type=int, default=0, metavar="N", help="N weitere Versuche, nur mit --only")
    parser.add_argument("--detail", type=int, default=1024, choices=[1024, 1536], help="1536 ist genauer, braucht aber mehr Grafikspeicher")
    parser.add_argument("--triangles", type=int, default=15000, help="Dreiecke in der Nahansicht")
    parser.add_argument("--pixal", action="store_true", help="Pixal3D statt TRELLIS.2: naeher am Bild, das Modell steht aber oft schief")
    parser.add_argument("--fast", action="store_true", help=f"nur {FAST_STEPS} Durchlaeufe je Schritt")
    parser.add_argument("--blitz", action="store_true", help="wie --fast, dazu halbe Aufloesung")
    parser.add_argument("--improve", action="store_true", help="schnelle und veraltete Modelle durch gute ersetzen")
    parser.add_argument("--out", type=Path, default=Path.home() / "owg-bilder")
    parser.add_argument("--url", default="http://127.0.0.1:8188")
    args = parser.parse_args()
    args.fast |= args.blitz
    if args.variants and args.only is wanted:
        parser.error("--variants geht nur zusammen mit --only")
    if args.improve and (args.fast or args.variants):
        parser.error("--improve geht nicht zusammen mit --fast oder --variants")
    if args.section:
        args.only = [name for name in args.only if folder_of[name] == args.section]
    models = args.out / "Modelle"
    picture = lambda name: args.out / folder_of[name] / f"{name}.png"
    if args.list:
        for name in args.only:
            print(f"{name:24} {'fertig' if (models / f'{name}.glb').exists() else 'Bild da, Modell fehlt' if picture(name).exists() else 'Bild fehlt'}")
        return

    jobs, fast = [], load_fast(args.out)
    for name in args.only:
        if not picture(name).exists():
            print(f"{name}: kein Bild. Zuerst: Tools/comfyui/generate.py {folder_of[name]} --only {name}")
            continue
        if args.improve:
            old = models / f"{name}.glb"
            if old.exists() and (f"Modelle/{old.name}" in fast or old.stat().st_mtime < picture(name).stat().st_mtime):
                jobs.append((name, 1))
            continue
        number = 1
        while (models / (f"{name}.glb" if number == 1 else f"{name}_{number}.glb")).exists():
            number += 1
        jobs += [(name, n) for n in (range(number, number + args.variants) if args.variants else [1] if number == 1 else [])]
    remesh = REMESH_NEW
    if jobs:
        check_files(workflow("", 0, args), args)
        if not knows_solid(args):
            print("Hinweis: ComfyUI ist aelter als Oktober 2026, ich nehme das aeltere Verfahren.", flush=True)
            remesh = REMESH_OLD
    started, failed = time.monotonic(), []
    for index, (name, number) in enumerate(jobs, 1):
        seed = zlib.crc32(f"Modelle/{name}/{number}".encode())
        target = models / (f"{name}.glb" if number == 1 else f"{name}_{number}.glb")
        try:
            graph = workflow(upload(picture(name), args), seed, args)
            graph["d1"]["inputs"] = {**{key: value for key, value in graph["d1"]["inputs"].items() if not key.startswith("sign_mode")}, **remesh}
            save(target, render(graph, args))
        except RuntimeError as error:
            failed.append(name)
            print(f"{index}/{len(jobs)} [FEHLER] {name}: {error}", flush=True)
            continue
        (fast.add if args.fast else fast.discard)(f"Modelle/{target.name}")
        save(args.out / "schnell.json", json.dumps(sorted(fast), indent=1).encode())
        left = (time.monotonic() - started) / index * (len(jobs) - index)
        print(f"{index}/{len(jobs)} {target} | noch etwa {left / 60:.0f} min", flush=True)
    print(f"Fertig: {len(jobs) - len(failed)} Modelle in {models}")
    if failed:
        sys.exit(f"Nicht gelungen: {', '.join(failed)}")


if __name__ == "__main__":
    main()
