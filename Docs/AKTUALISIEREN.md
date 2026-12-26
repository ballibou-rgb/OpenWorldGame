# Alles aktualisieren und neu bauen

Reihenfolge: erst **datanet** (baut Server und Client), dann der **Spielrechner**, zuletzt der **Webserver**. Bilder und Modelle mit
ComfyUI sind davon unabhängig und kommen später dazu, siehe `COMFYUI.md`.

| Rechner | Was dort passiert | Ordner |
|---|---|---|
| `datanet` | bauen, Spielserver | `/media/raid1/OpenWorldGame` |
| `Area53` | spielen, ComfyUI | `~/LinuxClient-neu`, `~/OpenWorldGame`, `/media/games/ComfyUI` |
| Webserver | Verwaltung `konto.uiengine.eu` | der Ordner, in den du das Repo geholt hast |

**Client und Server müssen immer aus demselben Stand gebaut sein.**

**Dateien zwischen den Rechnern:** `./hochladen` veröffentlicht alles Neue eines Rechners auf GitHub, `./holen` holt es auf einem anderen und sagt, was zu bauen ist.
Nicht dabei: das fertige Spiel (`Dist`, zu groß, siehe Schritt 3), Spielstände, `Config/DefaultEngine.ini` und die großen Originale in `~/owg-bilder`.

**Nur die Grafiken:** Fertig importierte Böden, Bäume und Bauteile kommen mit `./holen` nicht mit. Fehlen sie auf einem Rechner, der selbst baut (einfarbiger Boden,
Kegel statt Bäume): Auf dem Rechner, der sie hat, `./grafik-push`, auf dem anderen `./grafik-pull`, danach dort `Scripts/build.sh client`. Beides läuft über GitHub,
ändert keinen Code, fragt vorher nach und löscht nichts. GitHub behält nur den neuesten Stand und den davor. Die Figuren sind nicht dabei, sie gehören Epic:
Jeder Rechner holt sie mit `Scripts/figur-holen.sh` aus seiner eigenen Engine.

## 1. datanet: bauen
**Belastung:** mehrere Stunden 3 von 4 Threads und bis etwa 14 GB RAM, dazu rund 400 MB Download beim ersten Mal. Die RAM-Grenze schützt die anderen Dienste.
Ein laufender Spielserver braucht selbst RAM, deshalb vorher mit Strg+C beenden.

```bash
cd /media/raid1/OpenWorldGame
git pull
```

Erfolg: `Fast-forward` oder `Already up to date`. Steht dort `error: Your local changes ...`, nicht weitermachen, sondern die Meldung schicken.

```bash
tmux new -As bauen
```

Darin:

```bash
Scripts/alles-bauen.sh 2>&1 | tee Dist/letzter-lauf.log
```

Verlassen mit Strg+B, dann D. Wieder ansehen mit `tmux attach -t bauen`. Das Skript macht nacheinander:

| Schritt | Erfolg |
|---|---|
| Spielstände sichern | neuer Ordner `ServerData-DATUM` |
| Texturen | `Fertig: ... Dateien in Content/OWG/World` |
| Bäume, Felsen, Modelle | `Fertig: 32 von 32 Modellen in Content/OWG` |
| Server | `Fertig: /media/raid1/OpenWorldGame/Dist` |
| Client | noch einmal dieselbe Zeile |
| Ende | `=== ALLES FERTIG, Stand ...` |

**Bei einem Fehler** bleibt es stehen. Alles ab der letzten Zeile mit `===` schicken. Danach denselben Befehl noch einmal starten, fertig Übersetztes
bleibt erhalten. Zeilen mit `Hinweis:` halten nichts auf, bitte trotzdem schicken.

## 2. datanet: Server starten

```bash
tmux new -As spiel
```

Darin:

```bash
cd /media/raid1/OpenWorldGame && BIND_IP=10.10.1.1 Scripts/run-server.sh
```

**Allein testen?** Dann braucht man alle 12 Berufe selbst und kann sie in `J` ohne Meister wählen: `MAX_PROFESSIONS=12 BIND_IP=10.10.1.1 Scripts/run-server.sh`. Sonst gilt höchstens 2 je Charakter.

Erfolg: `Welt bereit`. Das ist der Entwicklermodus ohne Key-Prüfung. Alte Welten passen nicht mehr zum neuen Gelände, der Server legt eine neue an.

## 3. Spielrechner: Client holen
Auf `Area53`. `--delete` räumt alte Dateien in diesem einen Ordner weg, deshalb dort nichts Eigenes aufheben.

```bash
rsync -a --delete --info=progress2 dmant@10.10.1.1:/media/raid1/OpenWorldGame/Dist/LinuxClient/ ~/LinuxClient-neu/
cd ~/LinuxClient-neu && ./spielstart.sh -OWGDev
```

Erfolg: Hauptmenü ohne Frage nach einem Key. Dann verbinden mit `10.10.1.1:7777`.

**Worauf es ankommt** (bisher noch nie auf einem Rechner gesehen, bitte melden, was nicht stimmt):
1. Landschaft mit Bergen und Wasser, Bäume und Felsen statt Zylindern, Gras um dich herum
2. Holzwand, Ziegelwand und Dach haben Fotos als Oberfläche, die beim Drehen mitgehen
3. Esc oder dieselbe Taste schließt jedes Fenster
4. Ofen, Meiler und Webstuhl brauchen Zeit und liefern dann Ware
5. Karte ist eine drehbare Kugel
6. Neue Figur: Ein Text zum Aufwachen erscheint, `J` zeigt Aufgaben mit Geschichte
7. Wasser schöpfen geht nur mit Eimer, Schlauch oder Krug
8. Ein Meister: Seine Plätze stehen im Protokoll des Servers (`Meister Smith: x=... m, y=... m`). Rauchfahne, E zum Ansprechen
9. Ein alter Stein lässt sich mit E lesen, in der Nähe steht manchmal ein Zurückgelassener
10. Bildrate mit **F10**. Zu niedrig? In `Settings.json` `GroundCoverDensity`, `GroundCoverMeters` und `TreeSightMeters` senken

## 4. Webserver: Verwaltung aktualisieren
Als root in dem Ordner, in den du das Repo geholt hast. Konten, Keys und Einstellungen bleiben erhalten.

```bash
git pull
sudo Control/zentrale-einrichten.sh konto.uiengine.eu /var/www/gameserver/servers.json
systemctl status owg-zentrale --no-pager | head -5
```

Erfolg: `active (running)`. Deine alte Serverliste wird dabei eingelesen, das Original bleibt als `servers.json.alt` liegen. Ab dann änderst du sie nur
noch in der Verwaltung. 

Zum Testen 123123 als zweiten Faktor zulassen, vor dem Verkauf wieder mit `aus`:

```bash
sudo -u owg-zentrale python3 -B /opt/owg-zentrale/zentrale.py devcode an
```

## 5. Später: datanet als Systemserver mit Key
Erst wenn das Spiel im Entwicklermodus läuft. In der Verwaltung den Systemserver anlegen, dann auf `datanet`:

```bash
cd /media/raid1/OpenWorldGame
Control/systemserver-einrichten.sh /media/raid1/owg/server https://konto.uiengine.eu
```

Einzelheiten: `ZENTRALE.md`.

## Nur neue Bilder oder Modelle
Nach neuen Grafiken aus ComfyUI reicht auf `datanet`:

```bash
Scripts/alles-bauen.sh grafik
```

Danach Schritt 3. Der Server muss dafür nicht neu gebaut werden, solange sonst nichts geändert wurde.
