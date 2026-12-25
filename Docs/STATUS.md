# Projekt-Status

**Aktuell:** Der Code für den Vertical Slice (Phase 1 bis 5) ist geschrieben, aber noch nie mit der
Unreal Engine kompiliert oder gestartet. Nächster Schritt ist der erste Build.

## Phasen
| Phase | Inhalt | Code | Im Spiel getestet |
|---|---|---|---|
| 1. Fundament | Projekt, Targets, Server-Konfiguration | ja | nein |
| 2. Verbindung | Figur, Kamera, synchrone Bewegung, Testwelt | ja | nein |
| 3. Charakterwahl | Schlüssel, mehrere Charaktere, Epoche, Geschlecht | ja | nein |
| 4. Interaktion | Rohstoffe abbauen, Werkzeuge, Inventar | ja | nein |
| 5. Persistenz | SQLite, Autosave, Nachwachsen, mehrere Instanzen | ja | nein |

## Module
`OWGCore` ← `OWGData` ← `OWGSurvival`, `OWGWorld`, dazu `OWGPersistence` ← `OpenWorldGame` ← `OWGClientUI` (nicht im Server)

- Alle Spielregeln entscheidet `AOWGGameMode`, der nur auf dem Server existiert.
- SQL steht nur in `FOWGWorldDatabase`.
- Spieldaten stehen in `Content/OWG/Data/*.json` und werden als `UDataTable` geladen.
  Nach Änderungen `Scripts/validate-data.py` ausführen.

## Abnahme des ersten Builds
1. `Scripts/build.sh server`, dann `Scripts/run-server.sh`: Im Log steht `Welt bereit`.
2. `Scripts/build.sh client`, zwei Clients starten. Auf demselben Rechner den zweiten mit `-OWGKey=testspieler2`.
3. Beide erstellen einen Charakter, sehen sich und bewegen sich synchron.
4. Einer fällt einen Baum (E oder linke Maustaste): Beide sehen ihn fallen, das Holz landet im Inventar.
5. Server mit Strg+C beenden und neu starten: Position, Inventar und der gefällte Baum sind unverändert.

## Entscheidungen
- Engine: UE 5.8.4, eingefroren bis zum Ende des Vertical Slice
- Modul- und Klassenpräfix: `OWG`
- Epochen sind Tabellenzeilen, keine C++-Enums. Neue Epochen brauchen nur einen Eintrag in `Epochs.json`.
- Daten als JSON statt `.uasset`: lesbar im Diff, ohne Editor änderbar

## Bekannte Lücken
- **Key-System:** Jeder wohlgeformte Schlüssel gilt als Account, und er geht unverschlüsselt über die Leitung.
  Vor einem öffentlichen Server braucht es den zentralen Key-Dienst und Verschlüsselung.
- Figuren, Bäume und Felsen sind Grundformen als Platzhalter.
- Biome, Tiere und Stufen existieren nur als Daten, noch ohne Spielmechanik.
- Noch nicht begonnen: Hunger/Durst/Temperatur, Kampf, Bauen, Ackerbau, Tag/Nacht, Diplomatie, Quests, große Karte
- Es gibt keinen passenden PC: Gebaut wird mit `Scripts/cloud-build.sh` auf einem Mietserver. Zum Spielen und für
  Grafiken fehlt noch ein Rechner mit Grafikkarte. Der WebServer (3,8 GB RAM) reicht nur zum Betrieb des Prototyps.
