#!/usr/bin/env python3
"""Erzeugt Symbole und Bilder mit ComfyUI. Braucht nur Python, keine Zusatzpakete. Anleitung: Docs/COMFYUI.md

generate.py --check                          Prompts gegen die Spieldaten pruefen, ohne ComfyUI
generate.py Items --limit 5                  die ersten 5 fehlenden Symbole
generate.py Items --epochen                  nur die Fassungen je Epoche, z. B. Bread_Roman
generate.py                                  alles, was noch fehlt
generate.py --fast                           dasselbe in einem Bruchteil der Zeit, etwas ungenauer
generate.py --improve                        nur die schnellen Bilder spaeter in voller Qualitaet neu rechnen
generate.py Items --only Gladius --variants 4   4 weitere Versuche fuer ein Symbol
Texturen kacheln nahtlos und bekommen eine Normal-Map dazu (Name_N.png).
UI_Parts sind Rahmen, Knoepfe und Leisten. Sie entstehen ohne KI aus den fertigen UI_Materials.
Vorhandene Bilder werden nie ueberschrieben, ausser schnelle mit --improve. Nach einem Abbruch einfach noch einmal starten.
"""
import argparse, html, json, re, sys, time, urllib.error, urllib.parse, urllib.request, uuid, zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
DATA = HERE.parent.parent / "Content/OWG/Data"
# SDXL-Lightning: kommt mit 4 statt 30 Schritten aus und braucht ohne CFG nur den halben Aufwand je Schritt.
FAST_LORA = "sdxl_lightning_4step_lora.safetensors"
EPOCHS = ("Roman", "Medieval", "Norse")
# Diese Bilder sind nur Vorlagen fuer 3D-Modelle, als Symbole braucht sie niemand.
FIGURES = ("Animals", "People", "Nature", "Variety")
# Spielarten eines Tiers: Endung des Modells -> Zusatz zum Namen. Die Endungen stehen in AnimalTraits.json unter Model, dazu das Jungtier
VARIETY = {"Young": "Jungtier", "Old": "Alt", "CoatA": "Fell A", "CoatB": "Fell B", "Scarred": "Narben", "Alpha": "Alpha"}
PART_DEFAULTS = {"brightness": 1.0, "tint": "FFFFFF", "tint_strength": 0.0, "glow": "", "pressed": False, "rivets": False}


class NoPicture(RuntimeError):
    """ComfyUI laeuft, aber dieses eine Bild ist nicht gelungen."""


def base_name(name):
    """Chest_Roman ist die roemische Fassung von Chest"""
    base, _, epoch = name.rpartition("_")
    return base if epoch in EPOCHS else name


def add_own_texts(prompts, out):
    """Eigene Beschreibungen aus ./grafik text gehen vor. Sie liegen bei den Bildern, damit "git pull" nie daran scheitert."""
    path = out / "eigene-texte.json"
    for name, text in (json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}).items():
        for section in prompts.values():
            if name in section["prompts"]:
                section["prompts"][name] = text


def check(prompts):
    """Jeder Gegenstand und jedes Bauteil braucht einen Prompt, dazu nach Wunsch einen je Epoche."""
    ok = True
    for section in ("Items", "Buildables"):
        names = {row["Name"] for row in json.loads((DATA / f"{section}.json").read_text(encoding="utf-8"))}
        have = {name if name in names else base_name(name) for name in prompts[section]["prompts"]}
        for text, diff in (("Prompt fehlt", names - have), ("nicht in den Spieldaten", have - names), ("Grundfassung fehlt", {base_name(n) for n in prompts[section]["prompts"]} - set(prompts[section]["prompts"]))):
            if diff:
                ok = False
                print(f"{section}: {text}: {', '.join(sorted(diff))}")
    animals = {f"Animal_{row['Name']}" for row in json.loads((DATA / "Animals.json").read_text(encoding="utf-8")) if row["Category"] != "Catch"}
    masters = {f"Master{row['Name']}" for row in json.loads((DATA / "Masters.json").read_text(encoding="utf-8"))}
    nodes = {row["Name"] for row in json.loads((DATA / "ResourceNodes.json").read_text(encoding="utf-8"))} | {"CartModel"}
    figures = set(prompts["Animals"]["prompts"]) | set(prompts["People"]["prompts"])
    for text, diff in (("Prompt fehlt", (animals | masters) - figures), ("nicht in den Spieldaten", (figures - animals - masters) | (set(prompts["Nature"]["prompts"]) - nodes))):
        if diff:
            ok = False
            print(f"Tiere, Menschen, Pflanzen: {text}: {', '.join(sorted(diff))}")
    endings = {row["Model"] for row in json.loads((DATA / "AnimalTraits.json").read_text(encoding="utf-8"))} - {"None"} | {"Young"}
    wrong = sorted(n for n in prompts["Variety"]["prompts"] if n.rpartition("_")[0] not in animals or n.rpartition("_")[2] not in endings)
    if wrong or endings != set(VARIETY):
        ok = False
        print(f"Spielarten passen nicht zu den Tieren oder zu AnimalTraits.json: {', '.join(wrong) or sorted(endings ^ set(VARIETY))}")
    print("Prompts vollstaendig" if ok else "Prompts unvollstaendig")
    return ok


def call(url, payload=None):
    body = None if payload is None else json.dumps(payload).encode()
    return send(urllib.request.Request(url, body, {"Content-Type": "application/json"}), url)


def upload(path, args):
    """Legt ein Bild im Eingangsordner von ComfyUI ab und liefert den Namen fuer LoadImage."""
    mark = uuid.uuid4().hex
    fields = "".join(f'--{mark}\r\nContent-Disposition: form-data; name="{key}"\r\n\r\n{value}\r\n'
                     for key, value in (("overwrite", "true"), ("subfolder", "owg")))
    head = f'--{mark}\r\nContent-Disposition: form-data; name="image"; filename="{path.name}"\r\nContent-Type: image/png\r\n\r\n'
    body = (fields + head).encode() + path.read_bytes() + f"\r\n--{mark}--\r\n".encode()
    url = f"{args.url}/api/upload/image"
    answer = json.loads(send(urllib.request.Request(url, body, {"Content-Type": f"multipart/form-data; boundary={mark}"}), url))
    return f"{answer['subfolder']}/{answer['name']}"


def send(request, url):
    try:
        with urllib.request.urlopen(request, timeout=60) as response:
            return response.read()
    except urllib.error.HTTPError as error:
        sys.exit(f"[FEHLER] ComfyUI lehnt ab: {error.read().decode(errors='replace')[:1500]}")
    except OSError as error:
        sys.exit(f"[FEHLER] ComfyUI ist unter {url} nicht erreichbar: {error}")


def part_workflow(section, part, args):
    """Setzt einen Rahmen oder Knopf aus den fertigen Materialien zusammen."""
    options = dict(part)
    materials = {"rim": section["rim"], "fill": options.pop("fill")}
    graph = {"6": {"class_type": "OWGPart", "inputs": {**PART_DEFAULTS, **options}},
             "7": {"class_type": "SaveImage", "inputs": {"images": ["6", 0], "filename_prefix": "owg/teil"}}}
    for node, (key, material) in enumerate(materials.items(), 1):
        if not material:
            continue
        path = args.out / "UI_Materials" / f"{material}.png"
        if not path.exists():
            sys.exit(f"[FEHLER] {path} fehlt. Zuerst: Tools/comfyui/generate.py UI_Materials")
        graph[str(node)] = {"class_type": "LoadImage", "inputs": {"image": upload(path, args)}}
        graph["6"]["inputs"][key] = [str(node), 0]
    return graph


def workflow(section, text, seed, args):
    graph = {
        "1": {"class_type": "CheckpointLoaderSimple", "inputs": {"ckpt_name": args.model}},
        "2": {"class_type": "CLIPTextEncode", "inputs": {"clip": ["1", 1], "text": section["style"].replace("{look}", args.look).replace("{}", text)}},
        "3": {"class_type": "CLIPTextEncode", "inputs": {"clip": ["1", 1], "text": section["negative"]}},
        "4": {"class_type": "EmptyLatentImage", "inputs": {"width": section["width"], "height": section["height"], "batch_size": 1}},
        "5": {"class_type": "KSampler", "inputs": {
            "model": ["1", 0], "positive": ["2", 0], "negative": ["3", 0], "latent_image": ["4", 0], "seed": seed,
            "steps": args.steps, "cfg": args.cfg, "sampler_name": "dpmpp_2m", "scheduler": "karras", "denoise": 1.0}},
        "6": {"class_type": "VAEDecode", "inputs": {"samples": ["5", 0], "vae": ["1", 2]}},
        "7": {"class_type": "SaveImage", "inputs": {"images": ["6", 0], "filename_prefix": "owg/bild"}},
    }
    if args.fast:
        graph["13"] = {"class_type": "LoraLoaderModelOnly",
                       "inputs": {"model": ["1", 0], "lora_name": FAST_LORA, "strength_model": 1.0}}
        graph["5"]["inputs"].update(model=["13", 0], steps=4, cfg=1.0, sampler_name="euler", scheduler="sgm_uniform")
    if section.get("seamless"):
        graph["8"] = {"class_type": "OWGSeamlessModel", "inputs": {"model": graph["5"]["inputs"]["model"]}}
        graph["9"] = {"class_type": "SeamlessTilingVAE", "inputs": {"vae": ["1", 2], "tile_x": True, "tile_y": True}}
        graph["5"]["inputs"]["model"] = ["8", 0]
        graph["6"]["inputs"]["vae"] = ["9", 0]
    if section.get("normal"):
        graph["10"] = {"class_type": "OWGNormalMap", "inputs": {"image": ["6", 0], "strength": args.normal_strength}}
        graph["11"] = {"class_type": "SaveImage", "inputs": {"images": ["10", 0], "filename_prefix": "owg/normal"}}
    if section.get("cutout"):
        graph["12"] = {"class_type": "OWGCutout", "inputs": {"image": ["6", 0], "size": section["cutout"], "tolerance": 0.12}}
        graph["7"]["inputs"]["images"] = ["12", 0]
    return graph


def render(graph, args):
    """Liefert das Bild und bei Texturen dazu die Normal-Map, sonst None."""
    job = json.loads(call(f"{args.url}/api/prompt", {"prompt": graph}))["prompt_id"]
    while True:
        entry = json.loads(call(f"{args.url}/api/history/{job}")).get(job)
        if entry:
            break
        time.sleep(1)
    results = []
    for node in ("7", "11"):
        if node not in graph:
            results.append(None)
            continue
        images = entry["outputs"].get(node, {}).get("images")
        if not images:
            reasons = [m[1].get("exception_message", "") for m in entry.get("status", {}).get("messages", []) if m[0] == "execution_error"]
            raise NoPicture(reasons[0].strip() if reasons else "ComfyUI hat kein Bild geliefert")
        query = urllib.parse.urlencode({key: images[0][key] for key in ("filename", "subfolder", "type")})
        results.append(call(f"{args.url}/api/view?{query}"))
    return results


def save(path, data):
    """Erst vollstaendig schreiben, dann umbenennen: Ein Abbruch hinterlaesst kein halbes Bild."""
    path.parent.mkdir(parents=True, exist_ok=True)
    partial = path.with_suffix(".part")
    partial.write_bytes(data)
    partial.replace(path)


def variants(folder, name):
    """Vorhandene Versuche: Name.png, Name_2.png, ... als {Nummer: Datei}"""
    found = {}
    for path in folder.glob(f"{name}*.png"):
        match = re.fullmatch(re.escape(name) + r"(?:_(\d+))?", path.stem)
        if match:
            found[int(match[1] or 1)] = path
    return found


def load_fast(out):
    """Namen der Bilder, die mit --fast entstanden sind, z. B. Items/Gladius.png"""
    path = out / "schnell.json"
    return set(json.loads(path.read_text(encoding="utf-8"))) if path.exists() else set()


def load_origins(out):
    """Nach ./grafik nimm liegt Versuch 3 unter Nummer 1. Hier steht, welcher Versuch in einer Datei wirklich steckt."""
    path = out / "herkunft.json"
    return json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}


def write_overview(out, prompts):
    parts = ['<!DOCTYPE html><meta charset="utf-8"><title>OWG-Bilder</title><style>body{background:#181818;color:#ddd;'
             "font-family:sans-serif}figure{display:inline-block;margin:6px;width:200px;vertical-align:top}"
             "img{width:200px}figcaption{font-size:12px}</style>"]
    for section, data in prompts.items():
        parts.append(f"<h2>{section}</h2>")
        for name in data["prompts"]:
            for _, path in sorted(variants(out / section, name).items()):
                source = f"{section}/{html.escape(path.name)}"
                if data.get("seamless"):
                    # Viermal nebeneinander, damit eine sichtbare Naht auffaellt
                    image = f"<div style=\"width:200px;height:200px;background:url('{source}') 0 0/100px\"></div>"
                else:
                    image = f'<img loading="lazy" src="{source}">'
                parts.append(f"<figure>{image}<figcaption>{html.escape(path.stem)}</figcaption></figure>")
    (out / "uebersicht.html").write_text("\n".join(parts), encoding="utf-8")


def main():
    settings = json.loads((HERE / "prompts.json").read_text(encoding="utf-8"))
    prompts = settings["sections"]
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("sections", nargs="*", metavar="Bereich", help=f"{', '.join(prompts)} (Standard: alle)")
    parser.add_argument("--check", action="store_true", help="nur die Prompts pruefen")
    parser.add_argument("--only", nargs="+", default=[], metavar="NAME", help="nur diese Eintraege")
    parser.add_argument("--variants", type=int, default=0, metavar="N", help="N zusaetzliche Versuche, nur mit --only")
    parser.add_argument("--fast", action="store_true", help=f"schnelle Fassung, braucht models/loras/{FAST_LORA}")
    parser.add_argument("--improve", action="store_true", help="schnelle Bilder durch gute ersetzen")
    parser.add_argument("--epochen", action="store_true", help="nur Fassungen je Epoche")
    parser.add_argument("--limit", type=int, default=0, metavar="N", help="hoechstens N Bilder")
    parser.add_argument("--out", type=Path, default=Path.home() / "owg-bilder", help="Zielordner (Standard: ~/owg-bilder)")
    parser.add_argument("--url", default="http://127.0.0.1:8188", help="Adresse von ComfyUI")
    parser.add_argument("--model", default="sd_xl_base_1.0.safetensors")
    parser.add_argument("--normal-strength", type=float, default=4.0, help="Tiefe der Normal-Map bei Texturen")
    parser.add_argument("--steps", type=int, default=30)
    parser.add_argument("--cfg", type=float, default=6.0, help="wie streng der Prompt gilt")
    args = parser.parse_args()
    args.look = settings["look"]
    if args.check:
        sys.exit(not check(prompts))

    add_own_texts(prompts, args.out)
    sections = args.sections or list(prompts)
    known = {name for section in sections if section in prompts for name in prompts[section]["prompts"]}
    wrong = [s for s in sections if s not in prompts] + [n for n in args.only if n not in known]
    if wrong:
        parser.error(f"unbekannt: {', '.join(wrong)}")
    if args.variants and not args.only:
        parser.error("--variants geht nur zusammen mit --only")

    if args.improve and (args.fast or args.variants):
        parser.error("--improve geht nicht zusammen mit --fast oder --variants")

    fast, origins = load_fast(args.out), load_origins(args.out)
    jobs = []
    for section in sections:
        for name, text in prompts[section]["prompts"].items():
            if args.only and name not in args.only or args.epochen and (section not in ("Items", "Buildables") or base_name(name) not in prompts[section]["prompts"] or base_name(name) == name):
                continue
            last = max(variants(args.out / section, name), default=0)
            if args.improve:
                jobs += [(section, name, text, number) for number, path in sorted(variants(args.out / section, name).items())
                         if f"{section}/{path.name}" in fast]
                continue
            # Rahmen und Knoepfe werden berechnet, weitere Versuche saehen gleich aus.
            if args.variants and prompts[section].get("kind") != "parts":
                numbers = range(last + 1, last + 1 + args.variants)
            else:
                numbers = [] if last else [1]
            jobs += [(section, name, text, number) for number in numbers]
    if args.limit:
        jobs = jobs[:args.limit]

    started, failed, in_a_row = time.monotonic(), [], 0
    for index, (section, name, text, number) in enumerate(jobs, 1):
        # Fester Startwert je Name und Versuch, damit sich ein Bild spaeter wiederholen laesst
        file = f"{name}.png" if number == 1 else f"{name}_{number}.png"
        seed = zlib.crc32(f"{section}/{name}/{origins.get(f'{section}/{file}', number)}".encode())
        if prompts[section].get("kind") == "parts":
            graph = part_workflow(prompts[section], text, args)
        else:
            graph = workflow(prompts[section], text, seed, args)
        try:
            image, normal = render(graph, args)
        except NoPicture as error:
            failed.append(name)
            in_a_row += 1
            print(f"{index}/{len(jobs)} [FEHLER] {name}: {error}", flush=True)
            if in_a_row >= 3:
                sys.exit("[FEHLER] Dreimal hintereinander kein Bild, da stimmt etwas mit ComfyUI nicht. Als root: systemctl restart comfyui")
            continue
        in_a_row = 0
        target = args.out / section / file
        if normal:
            save(target.with_name(f"{target.stem}_N.png"), normal)
        save(target, image)
        if prompts[section].get("kind") != "parts":
            (fast.add if args.fast else fast.discard)(f"{section}/{target.name}")
            save(args.out / "schnell.json", json.dumps(sorted(fast), indent=1).encode())
        write_overview(args.out, prompts)
        left = (time.monotonic() - started) / index * (len(jobs) - index)
        print(f"{index}/{len(jobs)} {target} | noch etwa {left / 60:.0f} min", flush=True)
    if failed:
        print(f"Nicht gelungen, beim naechsten Start versucht er sie noch einmal: {', '.join(failed)}")
    print(f"Fertig: {len(jobs) - len(failed)} Bilder. Uebersicht: {args.out / 'uebersicht.html'}")


if __name__ == "__main__":
    main()
