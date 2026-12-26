# Grafiken mit ComfyUI erzeugen und ins Spiel bringen

**Für den Alltag reicht `GRAFIK-EINFACH.md`** mit dem Befehl `./grafik`. Hier stehen Einrichtung und Einzelheiten.

Der Weg ist immer gleich: **Bild erzeugen → ansehen und auswählen → übernehmen → an datanet schicken → Client neu bauen.**

| Teil | Ergebnis im Spiel | Grafikspeicher | Menge |
|---|---|---|---|
| **A** | ComfyUI einrichten, einmalig | | |
| **B** | Symbole in Inventar, Handwerk, Truhe, Handel und Baumenü | 8 GB | 517 Gegenstände, 93 Bauteile |
| **C** | Texturen, Menürahmen, Hintergründe | 8 GB | nach Bedarf |
| **D** | 3D-Modelle für Bauteile, Tiere, Menschen, Pflanzen | **12 GB** | siehe `modelle.py --list` |
| **E** | an datanet schicken und bauen | | |

**Kommt nicht aus ComfyUI:** Bäume, Felsen und Gras (Scans, `Tools/models/LIESMICH.md`), Böden, Wände und Dächer (Fotos von ambientCG). Beides ist
schon fertig und sieht besser aus. Landschaft, Himmel und Wetter berechnet das Spiel selbst.

**Welcher Rechner?** Die RTX 2060 mit 12 GB kann alles. Die GTX 1070 mit 8 GB im Laptop reicht für B und C, für D wahrscheinlich nicht.

**Stand 26.12.:** Alle Skripte sind gegen ein echtes ComfyUI ohne Grafikkarte geprüft, die Kette vom Rohmodell zum Spielmodell mit einem Testkörper.
**Noch nie gelaufen:** das Erzeugen eines 3D-Modells aus einem Bild und die Anzeige von Symbolen und Modellen in Unreal.

---

# Teil A: Einrichten (einmalig)
ComfyUI läuft bei dir schon? Dann nur **A0**, **A4** und **A5**.

### A0. Wo liegt ComfyUI?
In jedem neuen Terminal zuerst diese Zeile, passend zu deinem Rechner. Alle Befehle unten benutzen sie.

```bash
export COMFY=/media/games/ComfyUI
```

Auf einem neuen Rechner nach dieser Anleitung ist es `export COMFY=~/ComfyUI`.

### A1. System
- Empfohlen: **Ubuntu 24.04 LTS**, 16 GB RAM, 60 GB freier Platz. Eigener Rechner, damit Builds und Server ungestört bleiben.
- Der Treiber muss Version **580 oder neuer** sein. Debian 13 liefert nur 550, das ist für das aktuelle PyTorch zu alt.

```bash
sudo apt update && sudo apt install -y git curl python3-venv tmux ubuntu-drivers-common
sudo ubuntu-drivers install
sudo reboot
```

Erfolg: `nvidia-smi` zeigt die RTX 2060 und oben eine `Driver Version` ab 580.

### A2. ComfyUI installieren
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

#### PyTorch zu alt
ComfyUI verlangt mindestens PyTorch 2.7 und für RTX 20xx eigentlich `cu130` (Treiber ab 580). Mit Treiber 570 stattdessen `cu128` nehmen, dann bleibt
der Treiber, wie er ist. Eine GTX 10xx im selben Rechner läuft damit nicht mehr, die RTX schon. Noch nicht erprobt.

#### Ältere Karten (GTX 9xx und 10xx) oder Treiber 550
Die Pakete `cu128` und `cu130` laufen auf diesen Karten nicht mehr, auch nicht mit neuem Treiber. Meldung ohne diesen Schritt:
`The NVIDIA driver on your system is too old`. Hier gehört `cu126` hinein, Treiber 550 darf bleiben:

```bash
venv/bin/pip uninstall -y torch torchvision torchaudio
venv/bin/pip install torch torchvision torchaudio --index-url https://download.pytorch.org/whl/cu126
```

### A3. Bildmodell laden
SDXL Base 1.0, etwa 7 GB, Lizenz CreativeML Open RAIL++-M (kommerzielle Nutzung erlaubt, mit Nutzungsregeln).

```bash
curl -L --fail -C - -o ~/ComfyUI/models/checkpoints/sd_xl_base_1.0.safetensors https://huggingface.co/stabilityai/stable-diffusion-xl-base-1.0/resolve/main/sd_xl_base_1.0.safetensors
sha256sum ~/ComfyUI/models/checkpoints/sd_xl_base_1.0.safetensors
```

Erfolg: Die Prüfsumme lautet `31e35c80fc4829d14f90153f4c74cd59c90b779f6afe05a74cd6120b893f7e5b`.


### A4. Projekt holen und Zusatzmodul verbinden
Das Zusatzmodul macht Texturen nahtlos, berechnet Normal-Maps und stellt Symbole frei. Das Repo ist öffentlich, ein GitHub-Schlüssel ist nicht nötig.

```bash
[ -d ~/OpenWorldGame ] && git -C ~/OpenWorldGame pull || git clone https://github.com/ballibou-rgb/OpenWorldGame.git ~/OpenWorldGame
ln -sfn ~/OpenWorldGame/Tools/comfyui/owg_nodes $COMFY/custom_nodes/owg_nodes
```

### A4b. Modelldateien prüfen und laden
Ersetzt die einzelnen Downloads in A3, B1 und D1. Vergleicht jede Datei mit dem Original, zeigt, was sonst Platz belegt, und löscht nie etwas.

```bash
~/OpenWorldGame/Tools/comfyui/dateien.py
```

```bash
~/OpenWorldGame/Tools/comfyui/dateien.py --laden
```

Erfolg: `Fertig: alles geladen und geprueft.` `./grafik` prüft bei jedem Lauf selbst und lädt nur, was für diesen Schritt fehlt (`dateien.py --fehlt`).

### A5. ComfyUI aktualisieren und starten
Die 3D-Modelle brauchen eine Fassung ab September 2026. **Nach jedem `git pull` im Projekt ComfyUI neu starten**, sonst läuft das alte Zusatzmodul.

```bash
cd $COMFY && git checkout master && git pull && venv/bin/pip install -r requirements.txt
```

```bash
tmux new -As comfy
```

Darin (`COMFY` gilt dort noch nicht, deshalb der volle Pfad):

```bash
cd /media/games/ComfyUI && venv/bin/python main.py
```

Erfolg: `To see the GUI go to: http://127.0.0.1:8188`. Verlassen mit Strg+B, dann D. ComfyUI hat keinen Passwortschutz und ist nur auf dem Rechner
selbst erreichbar. Von einem anderen aus: `ssh -L 8188:127.0.0.1:8188 BENUTZER@RECHNER`, dann dort `http://127.0.0.1:8188`.

---

# Teil B: Symbole
### B1. Freisteller laden
424 MB, schneidet den Hintergrund weg. Danach ComfyUI neu starten.

```bash
mkdir -p $COMFY/models/background_removal
curl -L --fail -C - -o $COMFY/models/background_removal/birefnet.safetensors https://huggingface.co/Comfy-Org/BiRefNet/resolve/main/background_removal/birefnet.safetensors
```

### B2. Probelauf

```bash
cd ~/OpenWorldGame
Tools/comfyui/generate.py Items --limit 5
Tools/comfyui/generate.py Buildables --only Workbench Furnace Chest
```

Ansehen: `~/owg-bilder/uebersicht.html` im Browser öffnen.

### B3. Alle erzeugen
Lastet die Grafikkarte stundenlang aus, nebenbei spielen geht nicht. Das Skript zeigt die Restzeit an und macht nach einem Abbruch dort weiter.

```bash
tmux new -As bilder
```

```bash
cd ~/OpenWorldGame && Tools/comfyui/generate.py Items Buildables
```

### Schnell zu vielen Bildern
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

### B3b. Fassungen je Epoche
16 Gegenstände und 13 Bauteile sehen in Rom, im Mittelalter und bei den Wikingern verschieden aus, zusammen 87 Bilder. `generate.py Items Buildables` malt sie mit.
Nur diese:

```bash
Tools/comfyui/generate.py Items Buildables --epochen
```

Sie heißen zum Beispiel `Bread_Roman`. Fehlt eine Fassung, zeigt das Spiel `Bread`. Eine neue anlegen: in `prompts.json` einen Eintrag mit dieser Endung ergänzen, mehr nicht.

### B4. Schlechte Bilder ersetzen
Vier neue Versuche für einen Gegenstand:

```bash
Tools/comfyui/generate.py Items --only Gladius --variants 4
```

Das beste, hier Nummer 3, wird das gültige:

```bash
mv ~/owg-bilder/Items/Gladius_3.png ~/owg-bilder/Items/Gladius.png && touch ~/owg-bilder/Items/Gladius.png
```

### B5. Ins Spiel übernehmen

```bash
Tools/comfyui/uebernehmen.py Items Buildables
```

Erfolg: `Items: ... uebernommen`. Freigestellt und auf 128 x 128 verkleinert liegen sie in `Content/OWG/UI/Items` und `Content/OWG/UI/Buildables`.
Fehlt ein Symbol, zeigt das Spiel dort weiter den Namen. Man kann also jederzeit mit einem Teil anfangen. Weiter mit **Teil E**.

---

# Teil C: Texturen, Menüs, Hintergründe
### C1. Eigene Textur statt Foto
Lohnt sich für Besonderes. Beispiel Bretterwand:

```bash
Tools/comfyui/generate.py Textures --only Wall_Planks --variants 4
```

In der Übersicht erscheint jede Textur viermal nebeneinander, damit eine Naht auffällt. Das beste umbenennen, **beide Dateien**:

```bash
cd ~/owg-bilder/Textures && mv Wall_Planks_2.png Wall_Planks.png && mv Wall_Planks_2_N.png Wall_Planks_N.png && cd ~/OpenWorldGame
Tools/comfyui/uebernehmen.py Textures --only Wall_Planks
```

Sie liegt dann in `Tools/textures/eigene` und geht dem Foto vor. Zurück zum Foto: die beiden Dateien dort löschen, auch auf `datanet`.

**Welche Textur wohin gehört:** Bauteile unter `Surface` in `Buildables.json`, Böden unter `Ground` und `Shore` in `Biomes.json`. Zur Auswahl stehen die
Namen aus `Tools/textures/fototexturen.py`. Texturen, die dort niemand benutzt, sieht man auch nicht im Spiel.

### C2. Rahmen und Knöpfe der Menüs

```bash
Tools/comfyui/generate.py UI_Materials
Tools/comfyui/generate.py UI_Parts
Tools/comfyui/uebernehmen.py UI_Parts
```

- Der Stil steht nur an einer Stelle: `look` ganz oben in `prompts.json`. Er gilt für alle vier `UI_`-Bereiche.
- Rahmen und Knöpfe malt nicht die KI. Das Zusatzmodul baut sie aus den `UI_Materials`, dadurch passen Ecken, Dicke und Licht immer
  zusammen, und Unreal kann sie auf jede Größe dehnen. Maße und Farben stehen unter `UI_Parts` in `prompts.json`.
- Nach einem Wechsel von Material oder Stil den Ordner `~/owg-bilder/UI_Parts` umbenennen und beide letzten Befehle wiederholen, das dauert nur Sekunden.

### C3. Hintergründe im Hauptmenü

```bash
Tools/comfyui/generate.py Scenes --only Epoch_Roman Epoch_Medieval Epoch_Norse
Tools/comfyui/uebernehmen.py Scenes
```

Sie ersetzen die Hintergründe aus drei beweglichen Ebenen. Wieder zurück: `Epoch_*.png` in `Content/OWG/UI` löschen.

`UI_Icons`, `UI_Backgrounds` und die Biom-Bilder in `Scenes` lassen sich schon erzeugen, das Spiel zeigt sie aber noch nirgends an.

---

# Teil D: 3D-Modelle
TRELLIS.2 macht aus einem Bild ein Modell mit Farbe, Metall, Rauheit und Normal-Map. ComfyUI stellt es
[ohne Zusatzpakete bereit](https://blog.comfy.org/p/trellis2-and-pixal3d-are-now-native). Ein [Anwender](https://civitai.com/models/3050458) maß auf einer
RTX 3060 mit 12 GB etwa 10,6 GB Grafikspeicher und 5 bis 6 Minuten je Modell. Eine RTX 2060 dürfte länger brauchen. 32 GB RAM sind gut, 16 GB knapp.

### D1. Modelle laden
Einmalig etwa 8 GB. Bricht es ab, denselben Block noch einmal starten.

```bash
mkdir -p $COMFY/models/{diffusion_models,vae,clip_vision}
HF=https://huggingface.co/Comfy-Org
curl -L --fail -C - -o $COMFY/models/diffusion_models/trellis_2_int8_convrot.safetensors $HF/TRELLIS.2/resolve/main/diffusion_models/trellis_2_int8_convrot.safetensors
curl -L --fail -C - -o $COMFY/models/vae/trellis_2_shape_vae_bf16.safetensors $HF/Pixal3D/resolve/main/vae/trellis_2_shape_vae_bf16.safetensors
curl -L --fail -C - -o $COMFY/models/vae/trellis_2_texture_vae_bf16.safetensors $HF/Pixal3D/resolve/main/vae/trellis_2_texture_vae_bf16.safetensors
curl -L --fail -C - -o $COMFY/models/clip_vision/dino_v3_L_naf_fp32.safetensors $HF/Pixal3D/resolve/main/clip_vision/dino_v3_L_naf_fp32.safetensors
$COMFY/venv/bin/pip install meshoptimizer
```

Der Freisteller aus **B1** ist auch hier nötig. Danach ComfyUI neu starten.

### D2. Ein Modell zur Probe
Das Bild aus **B2** ist die Vorlage. Es soll das Teil ganz zeigen, allein, schräg von vorn. Ein schlechtes Bild gibt ein schlechtes Modell.

```bash
cd ~/OpenWorldGame
Tools/comfyui/modelle.py --only Chest
```

Erfolg: `1/1 .../owg-bilder/Modelle/Chest.glb`. **Ansehen:** ComfyUI im Browser öffnen, Knoten `Load 3D & Animation` anlegen, Datei hineinziehen.

### D3. Alle Modelle

```bash
Tools/comfyui/modelle.py --list
```

```bash
Tools/comfyui/modelle.py
```

Wände, Böden, Dächer, Türen und Boote bekommen mit Absicht keine: Sie müssen auf den Zentimeter aneinander passen, auf Booten steht man. Sie haben Fototexturen.
`modelle.py --fast` rechnet 4 Durchläufe je Schritt und backt halb so große Bilder, `modelle.py --improve` ersetzt diese Modelle später.
Zweiter Versuch: `modelle.py --only Chest --variants 2`, das beste in `Chest.glb` umbenennen.

### D3b. Tiere, Menschen, Pflanzen
Sie haben eigene Bereiche in `prompts.json`: `Animals` (94), `Variety` (236 Spielarten davon), `People` (12 Meister und 3 Zurückgelassene), `Nature` (Pflanzen, Inschriften, Karren). Erst malen, dann Modelle:

```bash
Tools/comfyui/generate.py Animals People Nature
```

```bash
Tools/comfyui/modelle.py --section Animals
```

Die Größe kommt aus den Spieldaten, Ausnahmen stehen in `LENGTHS` in `Tools/models/bauteile.py`. **Die Modelle haben kein Skelett.** Sie stehen richtig in der Welt, bewegen
aber keine Beine. Schaut ein Tier nach hinten: `./grafik drehen Wolf 180`.

### D4. Fürs Spiel aufbereiten
Stellt die Modelle gerade, bringt sie auf die Größe aus den Spieldaten und macht je drei Stufen für nah, mittel und fern.

```bash
$COMFY/venv/bin/python Tools/models/bauteile.py
```

Erfolg: je Modell eine Zeile mit Größe und Dreiecken, dann `Fertig: ... Modelle`. Die Größe soll nahe an `Platz` liegen.
Schaut ein Teil im Spiel nach hinten: `$COMFY/venv/bin/python Tools/models/bauteile.py --turn Chest=180`. Das merkt es sich.

---

# Teil E: Ins Spiel
Vom Grafikrechner aus, erst zeigen, dann senden:

```bash
cd ~/OpenWorldGame
Tools/comfyui/senden.sh dmant@10.10.1.1:/media/raid1/OpenWorldGame -n
```

```bash
Tools/comfyui/senden.sh dmant@10.10.1.1:/media/raid1/OpenWorldGame
```

Auf `datanet`, in tmux, Belastung wie bei jedem Build:

```bash
cd /media/raid1/OpenWorldGame && Scripts/alles-bauen.sh grafik
```

Dann den Client neu holen, `AKTUALISIEREN.md` Schritt 3. Der Server bleibt, wie er ist.

**Wohin gehören die Dateien auf Dauer?** Die Originale in `~/owg-bilder` nie ins Repo, das sind mehrere GB. Aufheben und sichern. Die kleinen fertigen Dateien
sollen ins Repo, sobald sie gefallen. Sag dann Bescheid, bis dahin zeigt `git status` sie als neu an, das stört nicht.
Verweigert `git pull` deswegen den Dienst, die Meldung schicken und nichts löschen.

---

## Wenn etwas nicht klappt
| Problem | Lösung |
|---|---|
| Ein Bild ist misslungen | `Tools/comfyui/generate.py Items --only Gladius --variants 4`, das beste in `Gladius.png` umbenennen |
| Alle Bilder haben den falschen Stil | `style` und `negative` des Bereichs in `prompts.json` ändern, alte Bilder verschieben, neu starten |
| Falscher Gegenstand | Beschreibung unter seinem Namen in `prompts.json` genauer fassen (Englisch) |
| Oberfläche wirkt zu flach oder zu tief | `--normal-strength 8` oder `2` (Standard 4) |
| `out of memory` | ComfyUI mit `--novram` starten, das ist langsamer |
| Schwarze Bilder | ComfyUI mit `--force-upcast-attention` oder `--fp32-vae` starten |
| `Diese Dateien fehlen` | Die genannten Dateien laden (B1, D1), dann ComfyUI neu starten |
| `ComfyUI hat noch das alte Zusatzmodul` | ComfyUI neu starten |
| 3D: `out of memory` | Andere Programme schließen, ComfyUI mit `--lowvram` starten. Hilft das nicht, reicht die Karte nicht |
| 3D: Rückseite sieht erfunden aus | Ist sie auch, das Bild zeigt nur eine Seite. Anderen Versuch nehmen |

Seltene Dinge wie Dolabra, Scutum oder Skorpion trifft SDXL oft nicht genau, dort mit mehreren Versuchen rechnen.

## Andere Modelle für Texturen
| Modell | Ergebnis | Für uns |
|---|---|---|
| SDXL mit unserem Zusatzmodul | Farbe und geschätzte Normal-Map, nahtlos | **bleibt**, Nutzung im Verkauf erlaubt |
| CHORD (Ubisoft) | Farbe, Normal, Höhe, Rauheit, Metall | **nein**, Lizenz nur für Forschung |
| Comfy Tatami (Dezember 2026) | macht aus einer fertigen Textur Farbe, Normal, Höhe, Rauheit und AO, nahtlos | **zweiter Schritt nach SDXL**, laut Hersteller Apache 2.0 und im Verkauf erlaubt. Nur "Image to Material" nehmen (rund 30 GB). "Text to Material" (rund 79 GB) enthält ein Modell mit anderer Lizenz. Auf 8 und 12 GB noch nicht erprobt |

Für 3D gibt es auch **Pixal3D** (`modelle.py --pixal`, weitere 6 GB, Dateien nennt die Fehlermeldung). Es hält sich genauer ans Bild, richtet das Modell aber nach
der Kamera aus. Bei unseren Bildern schräg von oben stünde es schief, deshalb ist TRELLIS.2 der Standard. Hunyuan3D scheidet aus, seine Lizenz gilt nicht in der EU.

## Neue Gegenstände oder Bauteile
Jeder braucht einen englischen Prompt in `Tools/comfyui/prompts.json`. Ob alle da sind, zeigt `Tools/comfyui/generate.py --check`. Dateinamen nie ändern, danach sucht das Spiel.
