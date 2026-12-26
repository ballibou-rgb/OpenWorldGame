# Bilder und 3D-Modelle machen: ganz einfach

Du brauchst nur **einen Befehl**: `./grafik`. Alles andere erledigt er selbst.

**Er löscht kein Bild,** außer du sagst `--gut`: Dann ersetzt die gute Fassung die schnelle.

---

## Vor jedem Start
Auf dem ComfyUI-Rechner (`dataNet-AI`) als Benutzer `ai`:

```bash
cd ~/OpenWorldGame
```

Vergessen, wie etwas geht? Das zeigt alle Befehle:

```bash
./grafik
```

---

## Der schnelle Weg: alles einmal grob, später richtig
**Zuerst alles schnell** (nur 4 Durchläufe je Bild und 3D-Modell statt 12 bis 30):

```bash
./grafik neu alles --fast
```

Damit siehst du früh alles einmal im Spiel. Die 3D-Modelle können dabei grob oder schief sein.

**Später alles richtig.** Ersetzt nur, was schnell gemacht wurde, und macht Modelle neu, deren Bild sich geändert hat:

```bash
./grafik neu alles --gut
```

`--fast` und `--gut` gehen hinter jedem `neu`, zum Beispiel `./grafik neu 3d tiere --fast`. `--fast` geht auch bei `versuch` und `3d`.
**Noch schneller:** `--blitz` rechnet die 3D-Modelle zusätzlich mit halber Auflösung. Die Farben können dabei leiden, deshalb erst eines probieren: `./grafik 3d Wolf --blitz`.
Wie viel noch „nur schnell“ ist, zeigt `./grafik stand`. Das gute Bild wird ähnlich wie das schnelle, aber nicht genau gleich.

**Fehlt ComfyUI eine Modelldatei, lädt `./grafik` sie selbst.** Beim ersten 3D-Lauf sind das etwa 8 GB.

---

## Der normale Ablauf: 5 Schritte

**1. Malen lassen** (dauert Stunden, der Rechner macht das allein)

```bash
./grafik neu icons
```

**2. Ansehen.** Der Befehl zeigt eine Adresse. Die im Browser öffnen, auch am Laptop.

```bash
./grafik zeigen
```

Fertig geschaut? **Strg+C** drücken. Gefällt dir etwas nicht: weiter unten bei „Ein Bild gefällt mir nicht“.

**2b. Tiere, Menschen und Pflanzen malen.** Das sind keine Symbole, sondern Vorlagen für 3D-Modelle. Zusammen 160 Bilder, rund 1 Stunde:

```bash
./grafik neu tiere
```

```bash
./grafik neu menschen
```

```bash
./grafik neu natur
```

**Spielarten der Tiere** (Jungtier, Alt, zwei andere Felle, Narben, Alpha), 236 Bilder, rund anderthalb Stunden:

```bash
./grafik neu vielfalt
```

Einzeln heißen sie `Wolf Jungtier`, `Wolf Alt`, `Wolf Fell A`, `Wolf Fell B`, `Wolf Narben`, `Wolf Alpha`, also zum Beispiel `./grafik versuch Wolf Alpha`.

Wieder **ansehen**. Wichtig: Das Tier muss **ganz** zu sehen sein, mit allen Beinen. Fehlt etwas: `./grafik versuch Wolf`, dann `./grafik nimm Wolf 3`.

**3. 3D-Modelle machen** (erst wenn die Bilder gut sind, denn daraus entstehen sie)

Zuerst **eines zur Probe**, das zeigt auch, wie lange deine Karte braucht:

```bash
./grafik 3d Wolf
```

Gut geworden? Dann alle. Das sind 473 Modelle und dauert **mehrere Tage**. Du darfst jederzeit abbrechen und später weitermachen:

```bash
./grafik neu 3d
```

**4. Spieldateien daraus machen**

```bash
./grafik fertig
```

**5. Zum Bau-Rechner bringen.** Zwei Wege, nimm immer nur einen.

**Über GitHub:** hier `./hochladen`, auf dem Bau-Rechner im Projektordner `./holen`. Beim ersten Mal richtet `./hochladen` den Zugang mit dir ein.

```bash
./hochladen
```

**Oder direkt,** besser für viele 3D-Modelle, denn GitHub behält jede alte Fassung für immer. Beim **ersten Mal** mit Ziel, danach merkt er es sich:

```bash
./grafik schicken dmant@10.10.1.1:/media/raid1/OpenWorldGame
```

```bash
./grafik schicken
```

Dann auf `datanet` das Spiel neu bauen, vorher `tmux new -As bauen`:

```bash
cd /media/raid1/OpenWorldGame && Scripts/alles-bauen.sh grafik
```

---

## Etwas NEU machen
Malt nur, was noch fehlt. **Abgebrochen? Einfach denselben Befehl noch einmal.** Er macht dort weiter.

| Ich will ... | Befehl |
|---|---|
| alles auf einmal | `./grafik neu alles` |
| alle Symbole | `./grafik neu icons` |
| nur Gegenstände | `./grafik neu gegenstaende` |
| nur Bauteile | `./grafik neu bauteile` |
| nur Rom, Mittelalter, Wikinger | `./grafik neu epochen` |
| nur eine Art | `./grafik neu waffen`, ebenso `kleidung`, `werkzeug`, `essen`, `pflanzen`, `medizin`, `tierisches`, `steine`, `material`, `werkstaetten` |
| nur 3D-Modelle | `./grafik neu 3d` |
| Bilder der Tiere, Menschen, Pflanzen | `./grafik neu tiere`, `./grafik neu menschen`, `./grafik neu natur` |
| nur die 3D-Modelle davon | `./grafik neu 3d tiere`, ebenso `vielfalt`, `menschen`, `natur`, `bauteile` |
| Rahmen und Knöpfe | `./grafik neu menue` |
| die Bilder im Hauptmenü | `./grafik neu hintergruende` |
| Böden und Wände | `./grafik neu texturen` (meist unnötig, wir haben echte Fotos) |

**Dauert es lange?** Vorher `tmux new -As bilder` eingeben. Dann darfst du das Fenster schließen. Zurück kommst du mit demselben Befehl.

---

## Ein Bild gefällt mir nicht
Beispiel: das **Brot der Römer**. Du schreibst einfach den deutschen Namen, die Epoche dahinter.

**1. Vier neue Versuche malen** (etwa anderthalb Minuten)

```bash
./grafik versuch Brot Rom
```

**2. Ansehen** und die Nummer merken

```bash
./grafik zeigen
```

Unter den Bildern steht `Bread_Roman_2`, `Bread_Roman_3` und so weiter. Die Zahl am Ende ist die Nummer. **Das Bild ohne Zahl ist das, was gerade gilt.**

**3. Das beste nehmen**, hier Nummer 3

```bash
./grafik nimm Brot Rom 3
```

Doch lieber das alte? Es liegt jetzt unter Nummer 3. Also noch einmal derselbe Befehl.

**4. Wenn alles passt**

```bash
./grafik fertig
```

---

## Es soll etwas ANDERES auf dem Bild sein
**Ansehen, was dem Rechner gesagt wurde:**

```bash
./grafik text Brot Rom
```

**Ändern.** Auf Englisch, in Anführungszeichen. Er malt gleich vier Versuche damit:

```bash
./grafik text Brot Rom "one round ancient roman bread loaf, very dark crust, dusted with flour"
```

Kein Englisch? Sag Claude auf Deutsch, was du willst, und kopiere die Antwort hinein.

## Ich habe ein EIGENES Bild
Zum Beispiel in GIMP bearbeitet. Es muss ein PNG sein, am besten 1024 x 1024:

```bash
./grafik eigen Brot Rom ~/meinbrot.png
```

---

## 3D-Modelle

| Ich will ... | Befehl |
|---|---|
| ein Modell neu machen | `./grafik 3d Truhe Wikinger` |
| es schaut nach hinten | `./grafik drehen Truhe Wikinger 180` |
| ein Tier läuft rückwärts | `./grafik drehen Wolf 180` |
| eine Pflanze (heißt wie die Ware, mit „Modell“ dahinter) | `./grafik 3d Weizen Modell` |

Danach immer `./grafik fertig`. **Merke:** Hast du das **Bild** eines Bauteils geändert, muss auch das **Modell** neu gemacht werden. Der Befehl erinnert dich daran.

## Eine Textur austauschen
Nur wenn dir das Foto im Spiel nicht gefällt. Texturen haben englische Namen, `./grafik suche wall` zeigt sie.

```bash
./grafik versuch Wall_Planks
./grafik nimm Wall_Planks 2
./grafik textur Wall_Planks an
```

Zurück zum Foto: `./grafik textur Wall_Planks aus`

---

## Wo stehe ich gerade?

| Frage | Befehl |
|---|---|
| Was ist fertig, was fehlt? | `./grafik stand` |
| Wie heißt das Ding? | `./grafik suche brot` |

## Es klappt nicht

| Meldung | Das hilft |
|---|---|
| `ComfyUI laeuft nicht` | Als root `systemctl restart comfyui`, 1 Minute warten, noch einmal |
| `kenne ich nicht` | Schreibfehler. Der Befehl schlägt ähnliche Namen vor |
| `sieht in allen Epochen gleich aus` | Die Epoche weglassen, also nur `Käse` |
| `Permission denied` beim Schicken | Falsches Passwort oder falscher Name vor dem `@` |
| `out of memory` | Als root `systemctl restart comfyui` und noch einmal. Kommt es wieder, Claude die Meldung schicken |
| `missing 1 required positional argument: 'sign_mode'` | Alter Stand des Projekts. `git pull` und noch einmal |
| etwas ganz anderes | Die ganze Ausgabe kopieren und Claude schicken |

**Neue Befehle oder Verbesserungen holen:** `git pull`, danach als root `systemctl restart comfyui`.

**Sichern:** Alle Originale liegen in `~/owg-bilder`. Diesen Ordner ab und zu woanders hin kopieren.
