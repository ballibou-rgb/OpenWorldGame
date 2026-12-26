# OpenWorldGame

Servergestütztes Open-World-Survival-Spiel in Unreal Engine 5.8.4 (C++), Stil *Valheim*, mit drei Epochen
(Rom, Mittelalter, Wikinger). Stand und Phasen: `Docs/STATUS.md`. Entscheidungen zum Spiel: `Docs/ENTSCHEIDUNGEN.md`.
Linux-Pakete und RAM-Grenze: `Docs/LINUX.md`. Alles neu bauen: `Docs/AKTUALISIEREN.md`. Figuren: `Docs/FIGUR.md`. Grafiken: `Docs/GRAFIK-EINFACH.md`
(Befehl `./grafik`, für den Nutzer; `./hochladen` und `./holen` tauschen Dateien über GitHub, `./grafik-push` und `./grafik-pull` nur die importierten Grafiken, ebenfalls über GitHub) und `Docs/COMFYUI.md` (Einzelheiten). Welt und Grundlage der Geschichte: `Docs/SPIELWELT.md`.
**Verbindliche Geschichte und Texte: `Docs/Geschichte/`** (zuerst `1-masterplan.md`), im Spiel in `Texts.json`, `Masters.json`, `Quests.json`, `Effects.json`.
**Verbindliche Vorgabe für Rohstoffe, Ränge, Berufe, Werkzeug, Ketten und Tiere: `Docs/Spielsystem/`**, Umsetzung und Abweichungen in `STAND.md` dort.

## Zwei Chats, ein Repo
| Chat | Rechner | Zuständig für |
|---|---|---|
| **SERVER** | `datanet`, Debian 13, `/media/raid1/OpenWorldGame` | `OWGPersistence`, `OWGGameMode*`, `OWGServerConfig`, `Content/OWG/Data`, `Deploy`, `run-server.sh` |
| **CLIENT** | Gentoo, `/media/hdd/OpenWorldGame` | `OWGClientUI`, Aussehen und Eingabe in `OWGCharacter`, Darstellung in `OWGWorld`, Grafiken in `Content`, `build-client.bat` |

Gemeinsam: `OWGCore`, `OWGData`, `OWGSurvival`, `OWGPlayerController`, `OWGGameState`, `OWGPlayerState`, die Build-Skripte, `Docs`.
- Vor jeder Änderung `git pull`, kleine Commits, direkt nach `main` pushen (so gewünscht, keine Feature-Branches).
  Bei abgelehntem Push `git pull --rebase`, nie force-push.
- Fremde Bereiche nur ändern, wenn es nötig ist, und es dem Nutzer sagen.
- **Client und Server müssen vom selben Commit gebaut sein**, sobald sich replizierte Felder, RPCs oder Spieldaten ändern.
  Solche Änderungen dem Nutzer ausdrücklich nennen: "beide neu bauen".

## Zusammenarbeit
- Der Nutzer spricht Deutsch und führt alle Befehle selbst aus. Claude hat keinen Zugriff auf die Rechner und keine Unreal Engine.
- Immer nur ein Schritt mit exakten Befehlen und einem klaren Zeichen, woran Erfolg zu erkennen ist.
- **Vor schweren Befehlen** (Build, große Kopien) sagen, was sie belasten und was schiefgehen kann. Ein ungebremster Build hat
  `datanet` samt virtueller Maschinen lahmgelegt. Dort laufen Dienste anderer Systeme mit, 23 GB RAM, 4 Threads.
  Builds nur über `Scripts/engine.sh` und `Scripts/build.sh`, sie setzen eine RAM-Grenze. Die Sperre nie umgehen.
- Anleitungen so schreiben, dass sie jeder ohne Vorwissen versteht: ein Befehl je Schritt, deutsche Namen, was man danach sieht.
- Nichts als fertig bezeichnen, was nur geschrieben und nicht auf einem echten Rechner gelaufen ist.

## Architekturregeln
- Der Server entscheidet alles (`AOWGGameMode`). Werte vom Client sind ungeprüft.
- Inhalte sind Daten: `Content/OWG/Data/*.json`, Structs in `OWGDataRows.h`. Epochen nie als C++-Enum.
- SQL nur in `FOWGWorldDatabase`. Zeitabhängiges als Unix-Zeitstempel speichern.
- Menüs nutzen nur `OWGArt` und `OWGSlateHelpers.h` (`MakeWindow`, `MakePanel`, `MakeText`), nie nackte Slate-Knöpfe oder Farbflächen.
- `OWGClientUI` ist nie Teil des Servers. Der Server lädt keine Grafik.

- **Keine Spielzahlen im Code.** Allgemeine Werte stehen in `Settings.json` (Zugriff `OWGSettings::Get(TEXT("Name"))`), Werte je Eintrag in
  seiner Tabelle. Übersicht: `Docs/EINSTELLUNGEN.md`. Offene Themen: `Docs/OFFEN.md`.
- Feste Werte, die der Nutzer vor dem Bauen anpasst, stehen gesammelt in `Source/OWGCore/Public/OWGBuildSettings.h`.
  Neue Werte dieser Art dort ergänzen, mit deutschem Kommentar. Regeln je Server gehören in `OWGServerConfig`.

## Prüfen ohne Engine
```bash
python3 Scripts/validate-data.py
```
```bash
python3 Tools/stubcheck/check.py
```
```bash
python3 -B Control/test.py
```
```bash
python3 Tools/landtest/run.py 30
```
Die beiden letzten prüfen Zentrale und Systemserver sowie Weltgenerator, Gelände und Wasser. `check.py` prüft gegen nachgebaute Header und ersetzt keinen echten Build. Fehler eines echten Builds zeigt `Scripts/build-errors.sh`.
