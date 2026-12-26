# Projekt-Status

**Aktuell:** Der Linux-Server ist auf `datanet` erfolgreich mit UE 5.8.4 gebaut und gepackt. Er startet dort in unter einer
Sekunde, lädt alle Spieldaten, legt den Spielstand an und lauscht auf UDP 7777 (`Welt bereit`). Noch offen: sauberes Beenden,
Neustart mit vorhandenem Spielstand und die erste Verbindung eines Clients.
25.12.: Ein Linux-Client (Debian, GTX 1070) hat sich verbunden, den Boden und die Rohstoffe geladen und die Welt betreten.
Am selben Abend liefen auch Wetter, Feuer, Kampf, Begleiter, Graben und die neuen Menüs durch den echten Build. Server und Client starten,
die Menüs sind auf dem Rechner bestätigt, das Spielen selbst noch nicht.
26.12.: Server und Client aus einem Build laufen, die vorhandene Welt wurde weiter geladen. Vom Nutzer im Spiel bestätigt: Vollbild, Fototexturen am
Boden, Zoom, Splitter beim Fällen, Chat, Spielerliste, FPS-Anzeige und Infofenster.

**Noch nicht gebaut:** Esc oder dieselbe Taste schließt jedes Fenster (`OWGMenuKeys`), Key-Abfrage beim ersten Start (die Adresse kam erst nach dem Build dazu).
Gebaut, aber noch nicht ausprobiert: Moderation, Anmeldung mit Eintrittskarte. Verarbeitung in Geräten mit Arbeitszeit (`ENTSCHEIDUNGEN.md`, Abschnitt "Rohstoffe verarbeiten"), Spielstand Version 11.
Ladeanzeigen für Verbinden, Anmelden und Landschaft (`SOWGLoadingMenu`), runde Welt.
Weltkugel als Karte.
Echte Bäume, Felsen, Büsche und Gras (`Tools/models/LIESMICH.md`), hier gezeichnet und angesehen, in Unreal noch nie importiert.
Fototexturen auf allen Bauteilen (`Surface`, Material `M_Wall`), Symbole und 3D-Modelle aus ComfyUI (`COMFYUI.md`), eigene Texturen statt Fotos.
**Spielsystem des Nutzers** (Härte, Werkzeug, Hitze, 12 Berufe, Erfahrung, 111 Tiere, Alchemie), Spielstand Version 15: `Spielsystem/STAND.md`.
**Geschichte des Nutzers** (`Geschichte/`) und Feinschliff: 12 Meister, Zurückgelassene, Inschriften, 65 Aufgaben, 20 Zustände, Zucht, Ratten, Schlösser, neue Ära, eigene Eigenschaften je Tier, Spielstand Version 17.
Was genau und was fehlt: `Spielsystem/STAND.md`. Eigene Modelle für Tiere, Menschen und Pflanzen: Kette fertig, noch kein Modell in Unreal gesehen.
**Anleitung für alle Rechner: `AKTUALISIEREN.md`.**
Landschaft mit Bergen und Wasser (`OWGLand`, geprüft mit `Tools/landtest/run.py`), Größe nach Spielerzahl, Spielstand Version 14.
Welten für mehr als 20 Spieler sind noch nie auf einem Rechner gelaufen, RAM und Rechenzeit dort messen.
**Vor dem Client `Scripts/import-textures.sh` noch einmal ausführen** (Strände, Wasser, Licht an Hängen) und einmal `Scripts/import-nature.sh`, dann **beide neu bauen**. Alte Welten passen nicht mehr.

## Phasen
| Phase | Inhalt | Code | Im Spiel getestet |
|---|---|---|---|
| 1. Fundament | Projekt, Targets, Server-Konfiguration | ja | nein |
| 2. Verbindung | Figur, Kamera, synchrone Bewegung, Testwelt | ja | mit einem Spieler |
| 3. Charakterwahl | Schlüssel, mehrere Charaktere, Epoche, Geschlecht | ja | Betreten der Welt klappt |
| 4. Interaktion | Rohstoffe abbauen, Werkzeuge, Inventar | ja | Baum fällen, Holz im Inventar |
| 5. Persistenz | SQLite, Autosave, Nachwachsen, mehrere Instanzen | ja | nein |
| 6. Spielsysteme | siehe unten | ja | nein |

### Phase 6
- **Welt:** beim ersten Start aus einem Weltcode erzeugt, 18 Biome auf 2,4 x 2,4 km, 10 Baumarten, Tag/Nacht, Jahreszeiten, Start je Epoche in einem anderen Biom
- **Wetter und Feuer:** ziehende Fronten je Biom und Jahreszeit, Blitzeinschläge, Brände, die sich ausbreiten und gelöscht werden können
- **Überleben:** Leben, Hunger, Durst, Ausdauer, Temperatur mit Kleidung und Feuer, Rauch unter Dächern ohne Kamin
- **Handwerk und Bauen:** Rezepte und Bauteile je Epoche und Stufe, Einrasten an Nachbarteilen, Statik mit Einsturz, freies Drehen, Vorschau, Abreißen,
  Baumenü mit Kategorien, Inventar mit Feldern, sichtbar ist nur, was man schon kann
- **Ackerbau:** Acker anlegen, düngen, säen (nur im passenden Biom), bewässern, ernten
- **Tiere:** 40 Arten und 4 Bosse, Flucht, Jagd, Zähmen durch Füttern, kämpfende Begleiter, regelmäßige Erträge, Heranwachsen mit eigener Beute für Jungtiere
- **Fertigkeiten:** 15 Stück, wachsen durch Benutzen, Rennen mit Umschalt
- **Handel:** direkter Tausch mit Zusage beider Seiten, Münzen je Epoche, Verwertung von Milch, Eiern, Federn, Wachs, Knochen und Geweih
- **Kampf:** leichte und schwere Schläge, Blocken, Parade, Ausweichrolle, Rückstoß, Schadensarten, Bogen, Armbrust, Wurfwaffen, Abnutzung und Reparatur
- **Menüs:** bewegte Hintergründe je Epoche, Charakterwahl mit Wappen, Leisten für Leben, Essen, Wasser und Ausdauer
- **Graben:** Löcher, Tunnel mit Stützen, Aufschütten, Erde, Gestein und Erzadern, Einsturz untergrabener Häuser (kein Wasser)
- **Krieg und Schutz:** Kriegserklärung mit Vorlaufzeit, Türen und Tore, 9 Fallen (nur schleichend zu entdecken), Belagerungsgeräte,
  Skorpion, Wachhund, plünderbare Beute, Nachrichten beim Einloggen
- **Serverliste:** Der Client lädt sie als JSON von einer fest eingebauten Adresse (`OWGBuildSettings.h`), siehe `Docs/SERVERLISTE.md`
- **Tod und Ausrüstung:** Grab mit allen Sachen, Schlafplatz als Aufwachort, aufdeckbare Karte, Gewicht, 7 feste Plätze
- **Lager und Vorräte:** Truhe, kühler Keller, Essen verdirbt zu Kompost
- **Fortbewegung:** Reiten auf eigenen Transporttieren, Floß und Schiffe je Epoche, Schwimmen kostet Ausdauer
- **Gesellschaft:** Aufgaben mit Stufenaufstieg, Gegenstände geben, Rezepte lehren, Gruppen, Diplomatie, PvP-Regeln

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
4. Einer fällt einen Baum (linke Maustaste oder E): Beide sehen ihn fallen, das Holz landet im Inventar.
5. Server mit Strg+C beenden und neu starten: Position, Inventar und der gefällte Baum sind unverändert.

## Speicherort
`echo 'OWG_BASE=/media/raid1/owg' > Scripts/local.env` legt Engine und Zwischenspeicher auf eine andere Platte.

## Entscheidungen
- Engine: UE 5.8.4, eingefroren bis zum Ende des Vertical Slice
- Modul- und Klassenpräfix: `OWG`
- Epochen sind Tabellenzeilen, keine C++-Enums. Neue Epochen brauchen nur einen Eintrag in `Epochs.json`.
- Daten als JSON statt `.uasset`: lesbar im Diff, ohne Editor änderbar

## Bekannte Lücken
- **Key-System:** Mit Zentrale prüft der Server jede Anmeldung, im Entwicklermodus gar nicht. Die Spielverbindung selbst ist noch unverschlüsselt.
  Vor einem öffentlichen Server fehlt das noch, siehe `ZENTRALE.md`.
- Figuren, Bäume und Felsen sind Grundformen als Platzhalter.
- Zahlen (Schaden, Hunger, Kosten, Wachstum) sind geschätzt und noch nie ausbalanciert worden.
- Noch nicht begonnen: Mitfahrer auf Schiffen, echte Landschaft mit World Partition, Ton
- Der WebServer (3,8 GB RAM) reicht nur zum Betrieb des Prototyps, nicht zum Bauen.
