#!/usr/bin/env python3
"""Einfache Bedienung fuer alle Bilder und Modelle. Ruft generate.py, modelle.py, uebernehmen.py, bauteile.py und senden.sh auf."""
import difflib, functools, http.server, json, os, re, shutil, socket, subprocess, sys, urllib.parse, urllib.request
from pathlib import Path

from generate import DATA, EPOCHS, FIGURES, add_own_texts, base_name, load_fast, load_origins, variants, VARIETY

HERE = Path(__file__).resolve().parent
ROOT = DATA.parent.parent.parent
OUT = Path(os.environ.get("OWG_BILDER", Path.home() / "owg-bilder"))
URL = os.environ.get("COMFY_URL", "http://127.0.0.1:8188")
TARGET_FILE = OUT / "ziel.txt"
SPOKEN = {"Roman": ("rom", "roemisch", "roman"), "Medieval": ("mittelalter", "medieval"), "Norse": ("wikinger", "norse")}
GERMAN = {"Roman": "Rom", "Medieval": "Mittelalter", "Norse": "Wikinger"}
WEB_PORT = 8190
# Woraus 3D-Modelle entstehen: Wort des Nutzers -> Bereich
MODELS = {"bauteile": "Buildables", "tiere": "Animals", "menschen": "People", "pflanzenmodelle": "Nature", "natur": "Nature", "vielfalt": "Variety"}
# Was man nach "neu" noch schreiben darf -> Art in Items.json oder Reiter in Buildables.json
GROUPS = {"waffen": ("Weapon",), "kleidung": ("Clothing",), "werkzeug": ("Tool",), "essen": ("Food",), "pflanzen": ("Crop", "Fiber", "Wood"), "medizin": ("Alchemy",),
          "tierisches": ("AnimalProduct",), "steine": ("Stone", "Ore"), "material": ("Material", "Liquid"), "werkstaetten": ("Handwerk",)}

# Aus --fast, --blitz oder --gut hinter dem Befehl, setzt main()
SPEED = ""

HELP = """
SO GEHT'S  (immer im Ordner OpenWorldGame)

  NEU MACHEN - malt nur, was noch fehlt. Abbrechen und neu starten ist erlaubt.
    ./grafik neu alles          alle Symbole und danach alle 3D-Modelle
    ./grafik neu icons          nur die Symbole (Gegenstaende und Bauteile, alle Epochen)
    ./grafik neu gegenstaende   nur Gegenstaende
    ./grafik neu bauteile       nur Bauteile
    ./grafik neu epochen        nur die Fassungen fuer Rom, Mittelalter und Wikinger
    ./grafik neu waffen         nur eine Art, auch: kleidung werkzeug essen pflanzen medizin
                                tierisches steine material werkstaetten
    ./grafik neu tiere          Vorlagen aller Tiere malen (daraus werden 3D-Modelle)
    ./grafik neu vielfalt       Tiere jung, alt, gescheckt, vernarbt und als Alphatier
    ./grafik neu menschen       die 12 Meister und die Zurueckgelassenen
    ./grafik neu natur          Pflanzen, Inschriften, Karren
    ./grafik neu 3d             alle 3D-Modelle, braucht vorher die Bilder
    ./grafik neu 3d tiere       nur die Modelle der Tiere, auch: vielfalt menschen natur bauteile
    ./grafik neu texturen       Boeden und Waende (meist unnoetig, wir haben Fotos)
    ./grafik neu menue          Rahmen und Knoepfe der Menues
    ./grafik neu hintergruende  die drei Bilder im Hauptmenue

  SCHNELL ODER GUT - hinten anhaengen, geht bei neu, versuch und 3d
    ./grafik neu alles --fast   alles einmal schnell, nur 4 Durchlaeufe je Bild und Modell
    ./grafik neu 3d --fast      nur die 3D-Modelle schnell
    ./grafik neu 3d --blitz     noch schneller: halbe Aufloesung, nur bei 3D anders als --fast
    ./grafik neu alles --gut    danach alles Schnelle durch gute Fassungen ersetzen
    Fehlende Modelldateien fuer ComfyUI laedt der Befehl selbst.

  ANSEHEN
    ./grafik stand              was ist fertig, was fehlt
    ./grafik zeigen             alle Bilder im Browser
    ./grafik suche brot         wie heisst das Ding?

  EINES BEARBEITEN - Beispiel Brot der Roemer
    ./grafik versuch Wolf               geht genauso fuer Tiere, Menschen, Pflanzen
    ./grafik versuch Brot Rom           malt 4 neue Versuche
    ./grafik nimm Brot Rom 3            Versuch 3 ist ab jetzt der richtige
    ./grafik text Brot Rom              zeigt die Beschreibung
    ./grafik text Brot Rom "one ..."    aendert die Beschreibung (auf Englisch) und malt 4 Versuche
    ./grafik eigen Brot Rom DATEI.png   nimmt dein eigenes Bild
    ./grafik 3d Truhe Wikinger          macht dieses 3D-Modell neu
    ./grafik drehen Truhe Wikinger 180  dreht das 3D-Modell

  INS SPIEL BRINGEN
    ./grafik fertig             macht aus allem Neuen Spieldateien
    ./grafik schicken           schickt sie an den Bau-Rechner

  TEXTUR AUSTAUSCHEN
    ./grafik textur Wall_Planks an      gemalte Textur statt des Fotos
    ./grafik textur Wall_Planks aus     zurueck zum Foto
"""


def stop(text):
    sys.exit(f"\n[HALT] {text}\n")


def run(*command, may_fail=False):
    """Fuehrt einen unserer Befehle aus. Deren Fehlermeldungen sind schon verstaendlich."""
    code = subprocess.run([str(part) for part in command]).returncode
    if code and not may_fail:
        sys.exit(code)
    return code == 0


def tool(name, *arguments, **options):
    return run(sys.executable, "-B", HERE / name, *arguments, "--out", OUT, "--url", URL, **options)


def speed_flags(name):
    """generate.py kennt kein --blitz, dort ist es dasselbe wie --fast."""
    return {"fast": ["--fast"], "blitz": ["--blitz" if name == "modelle.py" else "--fast"]}.get(SPEED, [])


def paint(name, *arguments):
    """generate.py oder modelle.py, je nach --fast oder --gut. Gut heisst: Fehlendes malen, dann Schnelles ersetzen."""
    tool(name, *arguments, *speed_flags(name))
    if SPEED == "gut":
        tool(name, *arguments, "--improve")


def need_files(*tags):
    """Laedt fehlende Modelldateien in den Ordner von ComfyUI. Es bemerkt neue Dateien ohne Neustart."""
    folder = comfy_folder()
    if folder and urllib.parse.urlparse(URL).hostname in ("127.0.0.1", "localhost"):
        run(sys.executable, "-B", HERE / "dateien.py", "--fehlt", *tags, "--comfy", folder)


def need_painting():
    need_comfy()
    need_files("malen", *(["schnell"] if SPEED in ("fast", "blitz") else []))


def need_models():
    need_comfy()
    need_files("3d")


def need_comfy():
    try:
        urllib.request.urlopen(f"{URL}/api/system_stats", timeout=10).read()
    except OSError:
        stop("ComfyUI laeuft nicht. Als root starten:  systemctl restart comfyui   Dann 1 Minute warten und noch einmal versuchen.")


def comfy_folder():
    for folder in (os.environ.get("COMFY"), Path.home() / "ComfyUI", "/media/games/ComfyUI"):
        if folder and (Path(folder) / "venv/bin/python").exists():
            return Path(folder)
    return None


def comfy_python():
    if comfy_folder():
        return comfy_folder() / "venv/bin/python"
    stop("Ich finde ComfyUI nicht. So sagst du mir den Ordner:  export COMFY=/PFAD/ZU/ComfyUI")


# ---------------------------------------------------------------- Namen

def plain(text):
    for old, new in (("ä", "ae"), ("ö", "oe"), ("ü", "ue"), ("ß", "ss")):
        text = text.lower().replace(old, new)
    return re.sub(r"[^a-z0-9]", "", text)


def load_names():
    """{Bereich: {Name im Spiel: Name auf Deutsch}}"""
    prompts = json.loads((HERE / "prompts.json").read_text("utf-8"))["sections"]
    add_own_texts(prompts, OUT)
    names = {}
    for section in ("Items", "Buildables"):
        shown = {row["Name"]: row["DisplayName"] for row in json.loads((DATA / f"{section}.json").read_text("utf-8"))}
        names[section] = {name: shown[name] if name in shown else f"{shown[base_name(name)]} {GERMAN[name.rsplit('_', 1)[1]]}" for name in prompts[section]["prompts"]}
    shown = {f"Animal_{row['Name']}": row["DisplayName"] for row in json.loads((DATA / "Animals.json").read_text("utf-8"))}
    shown.update({f"Master{row['Name']}": row["DisplayName"] for row in json.loads((DATA / "Masters.json").read_text("utf-8"))})
    shown.update({name: f"{shown[name.rpartition('_')[0]]} {VARIETY[name.rpartition('_')[2]]}" for name in prompts["Variety"]["prompts"]})
    # Weizen gibt es als Ware und als Pflanze, deshalb der Zusatz.
    shown.update({row["Name"]: row["DisplayName"] + " Modell" for row in json.loads((DATA / "ResourceNodes.json").read_text("utf-8"))}, CartModel="Karren Modell")
    for section in FIGURES:
        names[section] = {name: shown[name] for name in prompts[section]["prompts"]}
    names["Textures"] = {name: name for name in prompts["Textures"]["prompts"]}
    names["Scenes"] = {name: f"Hintergrund {GERMAN[name[6:]]}" for name in prompts["Scenes"]["prompts"] if name.startswith("Epoch_")}
    return names, prompts


def find(words, names, sections=("Items", "Buildables", *FIGURES, "Textures", "Scenes")):
    """Versteht "Brot Rom", "brot-rom" und "Bread_Roman". Liefert Bereich und Name."""
    if not words:
        stop("Welches Ding? Zum Beispiel:  ./grafik versuch Brot Rom")
    wanted, epoch = [plain(word) for word in words], None
    for key, spoken in SPOKEN.items():
        if len(wanted) > 1 and wanted[-1] in spoken:
            epoch, wanted = key, wanted[:-1]
    text = "".join(wanted)
    known = {}
    for section in sections:
        for name, shown in names[section].items():
            for key in (plain(name), plain(shown)):
                known.setdefault(key, (section, name))
    hit = known.get(text)
    if hit and epoch:
        section, name = hit
        if f"{name}_{epoch}" not in names[section]:
            stop(f"{names[section][name]} sieht in allen Epochen gleich aus. Also ohne Epoche schreiben:  {names[section][name]}")
        return section, f"{name}_{epoch}"
    if hit:
        return hit
    near = [names[known[key][0]][known[key][1]] for key in known if text in key] or [names[known[key][0]][known[key][1]] for key in difflib.get_close_matches(text, known, 6, 0.6)]
    stop(f'"{" ".join(words)}" kenne ich nicht.' + (f" Meinst du: {', '.join(list(dict.fromkeys(near))[:8])}?" if near else "") + "  Suchen:  ./grafik suche WORT")


# ---------------------------------------------------------------- Bilder

def file_of(folder, name, number, ending=".png"):
    return folder / (f"{name}{ending}" if number == 1 else f"{name}_{number}{ending}")


def swap(folder, name, number, ending=".png"):
    """Nummer 1 ist immer die gueltige Fassung. Die bisherige bleibt unter der alten Nummer liegen."""
    chosen, valid = file_of(folder, name, number, ending), file_of(folder, name, 1, ending)
    if valid.exists():
        spare = valid.with_suffix(".tausch")
        valid.rename(spare)
        chosen.rename(valid)
        spare.rename(chosen)
    else:
        chosen.rename(valid)
    os.utime(valid)


def take(section, name, number):
    folder = OUT / section
    have = variants(folder, name)
    if number not in have:
        stop(f"Versuch {number} gibt es nicht. Vorhanden: {', '.join(map(str, sorted(have))) or 'keiner'}")
    if number == 1:
        print("Nummer 1 ist schon die gueltige Fassung.")
        return
    swap(folder, name, number)
    if file_of(folder, name, number, "_N.png").exists():
        swap(folder, name, number, "_N.png")
    swap_marks(section, name, number)


def swap_marks(section, name, number, ending=".png"):
    """Merkt sich beim Tauschen, welche Fassung schnell war und aus welchem Versuch sie stammt. Sonst malt --gut spaeter die verworfene."""
    fast, first, second = load_fast(OUT), f"{section}/{name}{ending}", f"{section}/{name}_{number}{ending}"
    if (first in fast) != (second in fast):
        (OUT / "schnell.json").write_text(json.dumps(sorted(fast ^ {first, second}), indent=1), "utf-8")
    origins = load_origins(OUT)
    origins[first], origins[second] = origins.get(second, number), origins.get(first, 1)
    (OUT / "herkunft.json").write_text(json.dumps(origins, indent=1), "utf-8")


def tell_next(section, name, shown):
    if section in ("Buildables", *FIGURES) and (OUT / "Modelle" / f"{name}.glb").exists():
        print(f"Das 3D-Modell ist noch vom alten Bild. Neu machen:  ./grafik 3d {shown}")
    if section == "Textures":
        print(f"Ins Spiel damit:  ./grafik textur {name} an")
    else:
        print("Wenn alles passt:  ./grafik fertig")


def try_again(section, name, shown):
    need_painting()
    before = set(variants(OUT / section, name))
    tool("generate.py", section, "--only", name, "--variants", 4, *speed_flags("generate.py"))
    new = sorted(set(variants(OUT / section, name)) - before)
    print(f"\nNeue Versuche: {', '.join(map(str, new))}\nAnsehen:    ./grafik zeigen\nAuswaehlen: ./grafik nimm {shown} {new[0] if new else 1}")


# ---------------------------------------------------------------- Befehle

def make(words, names):
    what = plain(words[0]) if words else ""
    if what in ("tiere", "menschen", "natur", "pflanzenmodelle", "vielfalt"):
        need_painting()
        paint("generate.py", MODELS[what])
        print(f"\nFERTIG GEMALT.  Ansehen: ./grafik zeigen     Danach die Modelle: ./grafik neu 3d {what}")
        return
    if what in ("3d", "modelle") and len(words) > 1:
        part = plain(words[1])
        if part not in MODELS:
            stop(f"Welche Modelle? Zum Beispiel:  ./grafik neu 3d tiere     Es gibt: {', '.join(MODELS)}")
        need_models()
        paint("modelle.py", "--section", MODELS[part])
        print("\nFERTIG.  Danach ins Spiel: ./grafik fertig")
        return
    steps = {"alles": ["icons", "figures", "3d"], "figuren": ["figures"], "icons": ["icons"], "symbole": ["icons"], "bilder": ["icons"], "gegenstaende": ["items"], "bauteile": ["buildables"], "epochen": ["epochs"],
             "3d": ["3d"], "modelle": ["3d"], "texturen": ["textures"], "menue": ["menu"], "menu": ["menu"], "hintergruende": ["scenes"]}.get(what)
    if what in GROUPS:
        need_painting()
        for section, field in (("Items", "Category"), ("Buildables", "Category")):
            kinds = {row["Name"]: row[field] for row in json.loads((DATA / f"{section}.json").read_text("utf-8"))}
            wanted = [name for name in names[section] if kinds[name if name in kinds else base_name(name)] in GROUPS[what]]
            if wanted:
                paint("generate.py", section, "--only", *wanted)
        print("\nFERTIG GEMALT.  Ansehen: ./grafik zeigen     Danach ins Spiel: ./grafik fertig")
        return
    if not steps:
        stop("Was denn neu? Zum Beispiel:  ./grafik neu icons     Alles Moegliche zeigt:  ./grafik")
    if steps != ["3d"]:
        need_painting()
    if "3d" in steps:
        need_models()
    for step in steps:
        if step == "icons":
            paint("generate.py", "Items", "Buildables")
        elif step == "items":
            paint("generate.py", "Items")
        elif step == "buildables":
            paint("generate.py", "Buildables")
        elif step == "epochs":
            paint("generate.py", "Items", "Buildables", "--epochen")
        elif step == "textures":
            paint("generate.py", "Textures")
        elif step == "scenes":
            paint("generate.py", "Scenes", "--only", *names["Scenes"])
        elif step == "menu":
            paint("generate.py", "UI_Materials")
            paint("generate.py", "UI_Parts")
        elif step == "figures":
            paint("generate.py", *FIGURES)
        elif step == "3d":
            paint("modelle.py")
    print("\nFERTIG GEMALT.  Ansehen: ./grafik zeigen     Danach ins Spiel: ./grafik fertig")


def model_again(section, name, shown):
    if not (OUT / section / f"{name}.png").exists():
        stop(f"Es gibt noch kein Bild davon. Zuerst:  ./grafik versuch {shown}")
    need_models()
    folder = OUT / "Modelle"
    before = variants_glb(folder, name)
    tool("modelle.py", "--only", name, *(["--variants", 1] if before else []), *speed_flags("modelle.py"))
    new = [number for number in variants_glb(folder, name) if number not in before]
    if before and new:
        swap(folder, name, new[0], ".glb")
        swap_marks("Modelle", name, new[0], ".glb")
        print("Das neue Modell gilt ab jetzt, das alte liegt noch daneben.")
    print("Weiter mit:  ./grafik fertig")


def variants_glb(folder, name):
    return [number for number in range(1, 200) if file_of(folder, name, number, ".glb").exists()]


def finish_models(names, only=(), turn=None):
    out = ROOT / "Tools/models/bauteile"
    raw = OUT / "Modelle"
    due = list(only) or [n for section in ("Buildables", *FIGURES) for n in names[section] if (raw / f"{n}.glb").exists()
                         and not ((out / f"{n}_LOD0.glb").exists() and (out / f"{n}_LOD0.glb").stat().st_mtime >= (raw / f"{n}.glb").stat().st_mtime)]
    if not due:
        print("3D-Modelle: nichts Neues")
        return
    python = comfy_python()
    if not run(python, "-c", "import meshoptimizer", may_fail=True):
        print("Ein kleines Zusatzpaket fehlt noch, ich installiere es einmalig.", flush=True)
        run(python, "-m", "pip", "install", "--quiet", "meshoptimizer")
    run(python, "-B", ROOT / "Tools/models/bauteile.py", "--roh", raw, *(["--turn", f"{due[0]}={turn}"] if turn is not None else ["--only", *due]))


def finish(names):
    if any((OUT / section).is_dir() for section in ("Items", "Buildables")):
        need_comfy()
        need_files("frei")
        tool("uebernehmen.py", "Items", "Buildables")
    for section in ("UI_Parts", "Scenes"):
        if (OUT / section).is_dir():
            tool("uebernehmen.py", section)
    finish_models(names)
    print("\nFERTIG.  Jetzt an den Bau-Rechner:  ./hochladen  (dort dann ./holen)  oder direkt:  ./grafik schicken")


def state(names):
    icons = ROOT / "Content/OWG/UI"
    print(f"\n{'':24}{'gemalt':>14}{'im Spielordner':>18}")
    for title, section, test in (("Gegenstaende", "Items", lambda n: base_name(n) == n), ("Gegenstaende je Epoche", "Items", lambda n: base_name(n) != n),
                                 ("Bauteile", "Buildables", lambda n: base_name(n) == n), ("Bauteile je Epoche", "Buildables", lambda n: base_name(n) != n)):
        every = [name for name in names[section] if test(name)]
        painted = sum((OUT / section / f"{n}.png").exists() for n in every)
        print(f"{title:24}{painted:>7} von {len(every):<4}{sum((icons / section / f'{n}.png').exists() for n in every):>7} von {len(every)}")
    for title, section in (("Tiere", "Animals"), ("Tiere, Spielarten", "Variety"), ("Menschen", "People"), ("Pflanzen und Steine", "Nature")):
        print(f"{title:24}{sum((OUT / section / f'{n}.png').exists() for n in names[section]):>7} von {len(names[section]):<4}     (Vorlage fuer 3D)")
    figures = {name for section in ("Buildables", *FIGURES) for name in names[section]}
    print(f"{'3D-Modelle':24}{len([p for p in (OUT / 'Modelle').glob('*.glb') if p.stem in figures]):>7}{'':9}{len(list((ROOT / 'Tools/models/bauteile').glob('*_LOD0.glb'))):>7}")
    fast = load_fast(OUT)
    if fast:
        print(f"Davon nur schnell gemacht: {sum(not n.startswith('Modelle/') for n in fast)} Bilder, {sum(n.startswith('Modelle/') for n in fast)} Modelle. Richtig machen:  ./grafik neu alles --gut")
    own = sorted(p.stem for p in (ROOT / "Tools/textures/eigene").glob("*.png") if not p.stem.endswith("_N"))
    print(f"Eigene Texturen statt Fotos: {', '.join(own) or 'keine'}\nBilder liegen in {OUT}\n")


def show():
    if not (OUT / "uebersicht.html").exists():
        stop("Es gibt noch keine Bilder. Zuerst:  ./grafik neu icons")
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(OUT))
    handler.func.log_message = lambda *args: None
    try:
        server = http.server.ThreadingHTTPServer(("", WEB_PORT), handler)
    except OSError:
        stop(f"Port {WEB_PORT} ist belegt. Laeuft ./grafik zeigen schon in einem anderen Fenster?")
    try:
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            probe.connect(("192.0.2.1", 9))  # sendet nichts, verraet nur die eigene Adresse
            address = probe.getsockname()[0]
    except OSError:
        address = "127.0.0.1"
    print(f"\nIm Browser oeffnen:   http://{address}:{WEB_PORT}/uebersicht.html\nDas sieht jeder in deinem Netz, solange dieses Fenster laeuft. Beenden mit Strg+C.\n", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("Beendet.")


def send(words):
    if words:
        TARGET_FILE.parent.mkdir(parents=True, exist_ok=True)
        TARGET_FILE.write_text(words[0].rstrip("/") + "\n", "utf-8")
    if not TARGET_FILE.exists():
        stop("Wohin? Nur beim ersten Mal angeben, zum Beispiel:\n       ./grafik schicken dmant@10.10.1.1:/media/raid1/OpenWorldGame")
    run("bash", HERE / "senden.sh", TARGET_FILE.read_text("utf-8").strip())
    print("\nGESCHICKT.  Jetzt auf dem Bau-Rechner:  cd /media/raid1/OpenWorldGame && Scripts/alles-bauen.sh grafik")


def texture(words, names):
    if len(words) < 2 or plain(words[-1]) not in ("an", "aus"):
        stop("So geht's:  ./grafik textur Wall_Planks an    oder    ./grafik textur Wall_Planks aus     Namen: ./grafik suche wall")
    _, name = find(words[:-1], names, ("Textures",))
    if plain(words[-1]) == "an":
        if not (OUT / "Textures" / f"{name}.png").exists():
            stop(f"Die ist noch nicht gemalt. Zuerst:  ./grafik versuch {name}")
        tool("uebernehmen.py", "Textures", "--only", name)
        return
    for ending in (".png", "_N.png"):
        (ROOT / "Tools/textures/eigene" / f"{name}{ending}").unlink(missing_ok=True)
    print(f"{name}: wieder das Foto. Hast du sie schon verschickt, dann auch auf dem Bau-Rechner:  ./grafik textur {name} aus")


def own_text(section, name, shown, text, prompts):
    if not text:
        print(f"\n{shown}:\n  {prompts[section]['prompts'][name]}\n\nAendern (auf Englisch):  ./grafik text {shown} \"neue Beschreibung\"")
        return
    path = OUT / "eigene-texte.json"
    texts = json.loads(path.read_text("utf-8")) if path.exists() else {}
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps({**texts, name: text}, ensure_ascii=False, indent=1), "utf-8")
    print("Beschreibung gemerkt.")
    try_again(section, name, shown)


def own_picture(section, name, shown, path):
    path = Path(path).expanduser()
    if not path.exists() or path.read_bytes()[:8] != b"\x89PNG\r\n\x1a\n":
        stop(f"{path} gibt es nicht oder ist kein PNG-Bild.")
    folder = OUT / section
    number = max(variants(folder, name), default=0) + 1
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(path, file_of(folder, name, number))
    if number > 1:
        take(section, name, number)
    print(f"{shown}: dein Bild gilt ab jetzt.")
    tell_next(section, name, shown)


def main():
    global SPEED
    known = {"--fast": "fast", "--schnell": "fast", "--blitz": "blitz", "--gut": "gut"}
    flags, words = [w for w in sys.argv[1:] if w.startswith("--")], [w for w in sys.argv[1:] if not w.startswith("--")]
    if flags and (len(flags) > 1 or flags[0] not in known):
        stop(f"{' '.join(flags)} kenne ich nicht. Es gibt --fast, --blitz und --gut, immer nur eines davon.")
    SPEED = known[flags[0]] if flags else ""
    command = plain(words.pop(0)) if words else "hilfe"
    if command in ("hilfe", "help", "h"):
        print(HELP)
        return
    if SPEED and command not in ("neu", "versuch", "versuche", "nochmal", "3d"):
        stop("--fast, --blitz und --gut gehen nur bei neu, versuch und 3d.")
    names, prompts = load_names()
    if command == "neu":
        make(words, names)
    elif command in ("stand", "status"):
        state(names)
    elif command in ("zeigen", "ansehen"):
        show()
    elif command == "suche":
        text = plain(" ".join(words))
        hits = [(names[s][n], n) for s in names for n in names[s] if text in plain(n) or text in plain(names[s][n])]
        print("\n".join(f"  {shown:36} ({name})" for shown, name in hits) or "  Nichts gefunden.")
    elif command in ("fertig", "uebernehmen"):
        finish(names)
    elif command in ("schicken", "senden"):
        send(words)
    elif command == "textur":
        texture(words, names)
    elif command in ("versuch", "versuche", "nochmal"):
        section, name = find(words, names)
        try_again(section, name, names[section][name])
    elif command in ("nimm", "nehmen"):
        if not words or not words[-1].isdigit():
            stop("Welche Nummer? Zum Beispiel:  ./grafik nimm Brot Rom 3")
        section, name = find(words[:-1], names)
        take(section, name, int(words[-1]))
        print(f"{names[section][name]}: Versuch {words[-1]} gilt ab jetzt.")
        tell_next(section, name, names[section][name])
    elif command in ("text", "bearbeiten"):
        # Die neue Beschreibung steht in Anfuehrungszeichen, ist also ein einziges Wort mit Leerzeichen darin.
        text = words.pop() if words and " " in words[-1].strip() and len(words) > 1 else ""
        section, name = find(words, names)
        own_text(section, name, names[section][name], text.strip(), prompts)
    elif command == "eigen":
        if len(words) < 2:
            stop("So geht's:  ./grafik eigen Brot Rom /home/ai/meinbild.png")
        section, name = find(words[:-1], names, ("Items", "Buildables", *FIGURES, "Scenes"))
        own_picture(section, name, names[section][name], words[-1])
    elif command == "3d":
        section, name = find(words, names, ("Buildables", *FIGURES))
        model_again(section, name, names[section][name])
    elif command == "drehen":
        if len(words) < 2 or not words[-1].lstrip("-").isdigit():
            stop("Um wie viel Grad? Zum Beispiel:  ./grafik drehen Truhe Wikinger 180")
        section, name = find(words[:-1], names, ("Buildables", *FIGURES))
        if not (OUT / "Modelle" / f"{name}.glb").exists():
            stop(f"Davon gibt es noch kein 3D-Modell. Zuerst:  ./grafik 3d {names[section][name]}")
        finish_models(names, [name], int(words[-1]))
    else:
        stop(f'"{command}" kenne ich nicht. Alle Befehle zeigt:  ./grafik')


if __name__ == "__main__":
    main()
