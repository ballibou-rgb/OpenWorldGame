# Eigene Figur einbinden

## Womit das Spiel anfängt
`Scripts/figur-holen.sh` kopiert Manny und Quinn, die Beispielfiguren von Unreal, aus der Engine nach `Content/Characters`. `Scripts/alles-bauen.sh`
macht das von selbst. Sie laufen, springen und fallen schon richtig. Findet das Skript sie nicht, bleiben die Zylinder.

Die Dateien gehören Epic. Im fertigen Spiel darf man sie verwenden, im öffentlichen Repo nicht. Deshalb steht `Content/Characters` in `.gitignore`.

## Wo eine andere Figur eingetragen wird
In `Content/OWG/Data/Epochs.json`, für jede Epoche getrennt:

| Feld | Bedeutung |
|---|---|
| `MaleModel` | Mann, zum Beispiel `/Game/OWG/Figuren/SK_Roman_Male.SK_Roman_Male` |
| `FemaleModel` | Frau |
| `Animation` | Animations-Blueprint für beide, der Name endet auf `_C` |

`/Game/` ist der Ordner `Content`. Danach den Client neu bauen. Eigene Ordner müssen in `Config/DefaultGame.ini` unter `DirectoriesToAlwaysCook` stehen.

## Was die Figur mitbringen muss
1. Ein **Skelett**, am besten dasselbe wie Manny und Quinn. Dann passen alle Animationen sofort. Bei einem anderen Skelett überträgt der Editor sie (Retargeting).
2. Etwa **1,80 m** groß, Füße auf dem Nullpunkt, Blick nach +Y.
3. Knochen `hand_r` und `hand_l`. Daran hängen Waffe und Schild.
4. Eine Lizenz für ein **verkauftes** Spiel.

Ein Bild oder ein Modell aus ComfyUI allein reicht nicht: Ihm fehlt das Skelett. Man kann es in Blender an das Skelett binden.

Steht die Waffe schief in der Hand, helfen `HeldPitch`, `HeldYaw` und `HeldRoll` in `Settings.json`.

## Rüstung
Vorgesehen: je Rüstung ein eigenes Modell am selben Skelett, das über der Figur liegt. Das ist noch nicht eingebaut.
