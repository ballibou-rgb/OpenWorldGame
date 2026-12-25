# Grafiken mit ComfyUI erzeugen

Ein eigener Rechner mit RTX 2060 erzeugt Symbole, Texturen und Bilder. Die Prompts stehen fertig in `Tools/comfyui/prompts.json`,
das Skript `Tools/comfyui/generate.py` arbeitet sie nacheinander ab.

| Bereich | Anzahl | Ergebnis |
|---|---|---|
| `Items` | 225 | Symbole fürs Inventar, 1024 x 1024 |
| `Buildables` | 57 | Symbole fürs Baumenü, 1024 x 1024 |
| `Textures` | 48 | nahtlose Böden, Wände, Dächer, Rinden und Stoffe mit Normal-Map, 1024 x 1024 |
| `Scenes` | 22 | Titelbild, Epochen und Biome, 1344 x 768 |
| `UI_Materials` | 6 | Holz, Bronze, Eisen, Leder, Pergament und Schiefer für die Menüs |
| `UI_Parts` | 27 | Rahmen, Knöpfe, Felder, Leisten und Regler, durchsichtig freigestellt |
| `UI_Icons` | 60 | Zeichen für Menü, Einstellungen, Zustand, Jahreszeit und Karte, 256 x 256, freigestellt |
| `UI_Backgrounds` | 7 | Hintergründe für Hauptmenü, Einstellungen, Laden und mehr |

**Stand:** Prompts, Skript und Zusatzmodul sind gegen ein echtes ComfyUI ohne Grafikkarte geprüft. Ein Bild wurde damit noch nicht erzeugt.
Unreal zeigt die Bilder auch noch nicht an, dafür fehlt der Einbau im Client.

## 1. System
- Empfohlen: **Ubuntu 24.04 LTS**, 16 GB RAM, 60 GB freier Platz. Eigener Rechner, damit Builds und Server ungestört bleiben.
- Der Treiber muss Version **580 oder neuer** sein. Debian 13 liefert nur 550, das ist für das aktuelle PyTorch zu alt.

```bash
sudo apt update && sudo apt install -y git curl python3-venv tmux ubuntu-drivers-common
sudo ubuntu-drivers install
sudo reboot
```

Erfolg: `nvidia-smi` zeigt die RTX 2060 und oben eine `Driver Version` ab 580.

## 2. ComfyUI installieren
Lädt mehrere GB. Als normaler Benutzer, nicht als root.

```bash
cd ~
git clone https://github.com/Comfy-Org/ComfyUI.git
cd ComfyUI
python3 -m venv venv
venv/bin/pip install torch torchvision torchaudio --extra-index-url https://download.pytorch.org/whl/cu130
venv/bin/pip install -r requirements.txt
venv/bin/python -c "import torch; print(torch.cuda.get_device_name(0))"
```

Erfolg: Die letzte Zeile zeigt `NVIDIA GeForce RTX 2060`.

### Ältere Karten (GTX 9xx und 10xx) oder Treiber 550
Die Pakete `cu128` und `cu130` laufen auf diesen Karten nicht mehr, auch nicht mit neuem Treiber. Meldung ohne diesen Schritt:
`The NVIDIA driver on your system is too old`. Hier gehört `cu126` hinein, Treiber 550 darf bleiben:

```bash
venv/bin/pip uninstall -y torch torchvision torchaudio
venv/bin/pip install torch torchvision torchaudio --index-url https://download.pytorch.org/whl/cu126
```

## 3. Modell laden
SDXL Base 1.0, etwa 7 GB, Lizenz CreativeML Open RAIL++-M (kommerzielle Nutzung erlaubt, mit Nutzungsregeln).

```bash
curl -L --fail -C - -o ~/ComfyUI/models/checkpoints/sd_xl_base_1.0.safetensors https://huggingface.co/stabilityai/stable-diffusion-xl-base-1.0/resolve/main/sd_xl_base_1.0.safetensors
sha256sum ~/ComfyUI/models/checkpoints/sd_xl_base_1.0.safetensors
```

Erfolg: Die Prüfsumme lautet `31e35c80fc4829d14f90153f4c74cd59c90b779f6afe05a74cd6120b893f7e5b`.

## 4. Prompts und Zusatzmodul holen
Das Zusatzmodul macht Texturen nahtlos und berechnet die Normal-Map. Das Repo ist öffentlich, ein GitHub-Schlüssel ist nicht nötig.

```bash
cd ~
git clone https://github.com/ballibou-rgb/OpenWorldGame.git OpenWorldGame
ln -s ~/OpenWorldGame/Tools/comfyui/owg_nodes ~/ComfyUI/custom_nodes/owg_nodes
```

## 5. ComfyUI starten

```bash
tmux new -s comfy
```

Darin:

```bash
cd ~/ComfyUI && venv/bin/python main.py
```

Erfolg: `To see the GUI go to: http://127.0.0.1:8188`. Verlassen mit Strg+B, dann D.

ComfyUI hat keinen Passwortschutz und ist deshalb nur auf dem Rechner selbst erreichbar. Von einem anderen Rechner aus öffnet
`ssh -L 8188:127.0.0.1:8188 BENUTZER@RECHNER` einen sicheren Weg, danach dort `http://127.0.0.1:8188` im Browser aufrufen.

## 6. Probelauf, dann alles

```bash
cd ~/OpenWorldGame
Tools/comfyui/generate.py Items --limit 5
Tools/comfyui/generate.py Textures --only Ground_Grass Wall_Planks Wall_CastleStone
Tools/comfyui/generate.py UI_Materials
Tools/comfyui/generate.py UI_Parts
Tools/comfyui/generate.py UI_Icons --limit 5
```

Erst `~/owg-bilder/uebersicht.html` ansehen. Texturen erscheinen dort viermal nebeneinander, damit eine Naht auffällt. Passt der Stil:

```bash
tmux new -s bilder
```

Darin:

```bash
cd ~/OpenWorldGame && Tools/comfyui/generate.py
```

Das Skript zeigt die Restzeit an. Nach einem Abbruch einfach noch einmal starten, fertige Bilder bleiben erhalten.

## Schnell zu vielen Bildern
Mit `--fast` rechnet SDXL-Lightning nur 4 statt 30 Schritte. Das spart den größten Teil der Zeit, Einzelheiten sind etwas ungenauer.
Dafür einmalig 394 MB laden (Lizenz OpenRAIL++ wie SDXL):

```bash
curl -L --fail -o ~/ComfyUI/models/loras/sdxl_lightning_4step_lora.safetensors https://huggingface.co/ByteDance/SDXL-Lightning/resolve/main/sdxl_lightning_4step_lora.safetensors
```

```bash
Tools/comfyui/generate.py --fast
```

Das Skript merkt sich in `~/owg-bilder/schnell.json`, welche Bilder so entstanden sind. Später ersetzt `Tools/comfyui/generate.py --improve`
genau diese durch die gute Fassung, auch nur für einzelne: `generate.py Items --only Gladius --improve`. Gute Bilder bleiben unberührt.

## Einheitlicher Stil der Menüs
- Der Stil steht nur an einer Stelle: `look` ganz oben in `prompts.json`. Er gilt für alle vier `UI_`-Bereiche.
- Rahmen und Knöpfe malt nicht die KI. Das Zusatzmodul baut sie aus den `UI_Materials`, dadurch passen Ecken, Dicke und Licht immer
  zusammen, und Unreal kann sie auf jede Größe dehnen. Maße und Farben stehen unter `UI_Parts` in `prompts.json`.
- Reihenfolge: Erst die Materialien erzeugen und aussuchen, dann den Rest.

```bash
Tools/comfyui/generate.py UI_Materials
Tools/comfyui/generate.py UI_Parts
Tools/comfyui/generate.py UI_Icons --limit 5
```

Nach einem Wechsel von Material oder Stil den Ordner `UI_Parts` umbenennen und `generate.py UI_Parts` neu starten, das dauert nur Sekunden.

## Nachbessern
| Problem | Lösung |
|---|---|
| Ein Bild ist misslungen | `Tools/comfyui/generate.py Items --only Gladius --variants 4`, das beste in `Gladius.png` umbenennen |
| Alle Bilder haben den falschen Stil | `style` und `negative` des Bereichs in `prompts.json` ändern, alte Bilder verschieben, neu starten |
| Falscher Gegenstand | Beschreibung unter seinem Namen in `prompts.json` genauer fassen (Englisch) |
| Oberfläche wirkt zu flach oder zu tief | `--normal-strength 8` oder `2` (Standard 4) |
| `out of memory` | ComfyUI mit `--novram` starten, das ist langsamer |
| Schwarze Bilder | ComfyUI mit `--force-upcast-attention` oder `--fp32-vae` starten |

Seltene Dinge wie Dolabra, Scutum oder Skorpion trifft SDXL oft nicht genau, dort mit mehreren Versuchen rechnen.

## Texturen besser aus Fotos
Die Texturen aus SDXL waren dem Nutzer für Böden nicht gut genug (Stand 26.12.). Für Böden, Wände, Dächer und Rinden nehmen wir deshalb
Fotoscans von ambientCG (CC0, frei auch im Verkauf). `Tools/textures/fototexturen.py` lädt 45 Stück mit Farbe, Normal und Rauheit nach
`~/owg-bilder/Fototexturen`, zusammen etwa 370 MB Download. ComfyUI bleibt für Symbole, Menüs, Hintergründe und die drei übrigen Texturen
(`Bark_Birch`, `Material_Wool`, `Material_Fur`).

Ins Spiel kommen die Böden so: Welche Textur ein Biom bekommt, steht unter `Ground` in `Biomes.json`. `Scripts/import-textures.sh` lädt
die Vorlagen auf dem Build-Rechner und wandelt sie in Unreal-Dateien um (`Content/OWG/World`, nicht im Repo). Einmal vor dem Client-Build
ausführen und nach jeder Änderung daran. Fehlen sie, zeigt das Spiel einfarbige Böden.

## Andere Modelle für Texturen
| Modell | Ergebnis | Für uns |
|---|---|---|
| SDXL mit unserem Zusatzmodul | Farbe und geschätzte Normal-Map, nahtlos | **bleibt**, Nutzung im Verkauf erlaubt |
| CHORD (Ubisoft) | Farbe, Normal, Höhe, Rauheit, Metall | **nein**, Lizenz nur für Forschung |
| Comfy Tatami (Dezember 2026) | macht aus einer fertigen Textur Farbe, Normal, Höhe, Rauheit und AO, nahtlos | **zweiter Schritt nach SDXL**, laut Hersteller Apache 2.0 und im Verkauf erlaubt. Nur "Image to Material" nehmen (rund 30 GB). "Text to Material" (rund 79 GB) enthält ein Modell mit anderer Lizenz. Auf 8 und 12 GB noch nicht erprobt |

## Für Unreal
- **Menüs:** Die Bilder aus `Scenes` (`Epoch_Roman`, `Epoch_Medieval`, `Epoch_Norse`) und `UI_Parts` nach `Content/OWG/UI` kopieren und den
  Client neu packen. Ein Import ist dafür nicht nötig.
- ComfyUI liefert PNG. Die Unreal-Dateien (`.uasset`) entstehen erst beim Import im Editor.
- Die Dateinamen entsprechen den Namen in den Spieldaten, nicht umbenennen. `Name.png` ist die Farbe, `Name_N.png` die Normal-Map
  im DirectX-Format, das Unreal erwartet. Sie ist aus der Helligkeit geschätzt, also eine Näherung.
- Eine Grastextur ist nur der Boden. Einzelne Halme und Laub brauchen eigene Modelle.
- Die Originale nicht ins Repo legen, zusammen sind das mehrere hundert MB. Ins Spiel kommen später verkleinerte Fassungen.

Neue Gegenstände oder Bauteile brauchen einen Prompt. Ob alle da sind, zeigt `Tools/comfyui/generate.py --check`.
