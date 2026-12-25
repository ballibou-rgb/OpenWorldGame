# Entscheidungen zum Spiel

Mit dem Nutzer besprochen. "Code da" heißt geschrieben, aber noch nicht im Spiel getestet.

## Angriff und Schutz (Code da)
- Partei in Diplomatie und Krieg ist die Gruppe oder, wer allein spielt, der Charakter selbst. Wer einer Gruppe beitreten will, muss
  seinen Krieg erst beenden, wer sie verlässt, nimmt ihre Kriege mit. So entkommt niemand einem Krieg durch Gruppenwechsel.
- Von Claude ergänzt, vom Nutzer noch nicht bestätigt: Wer im Kampf mit Spielern stirbt, verliert alle Waren als Beute, behält aber
  Werkzeug, Waffen und Kleidung. Beute liegt 30 Minuten.
- Handwaffen: Holz lässt 4 % des Schadens durch, Stein 1 %. Belagerungsgerät wirkt voll. Zahlen stehen in `Buildables.json`.
- Offen: Bauteile reparieren, Schlösser knacken, einzelne Rechte in der Gruppe.
- Angreifen, ausrauben und zerstören gehört zum Spiel, auch wenn der Besitzer offline ist. Kein Offline-Schutz.
- Modus pro Server (`OWGPvp`, gibt es schon): `Always` jeder gegen jeden außer Gruppe und Verbündeten, `War` nur nach
  Kriegserklärung, `Off` friedlich.
- Kriegserklärung mit Vorlaufzeit, einstellbar, Standard 30 Minuten, 0 = sofort. Beide Seiten sehen den Countdown, er läuft auch
  offline weiter. Abkommen enden sofort mit der Erklärung. Krieg muss auch gegen Einzelspieler möglich sein (bisher nur Gruppen).
- Fallen je Epoche. Alle: Fallgrube, Stolperdraht mit Glocke, Wachhund. Rom: Fußangeln, Spießgruben, Skorpion. Mittelalter:
  Bärenfalle, Fallgatter, Pechnase. Wikinger: Speerfalle, Palisade mit Spitzen, Eisgrube. Getarnt, entdeckbar, entschärfbar, nach
  dem Auslösen neu zu spannen. Eigene und Verbündete lösen sie nicht aus.
- Türen, Tore und Schlösser. Truhen sind plünderbar, der Inhalt fällt heraus, statt verloren zu gehen.
- Stein hält normale Waffen fast ganz ab, dafür braucht es Belagerungsgerät. Heute sind Mauern viel zu schwach.
- Angriffsprotokoll beim Einloggen.

## Welt (Code da)
- Jeder Server erzeugt seine Welt beim ersten Start einmalig und behält sie für immer. Ohne Vorgabe ist sie zufällig.
- **Weltcode:** steht im Server-Log und im Spielstand, z. B. `K7QM-4XWT`. Mit demselben Code (`WORLD_CODE` beim allerersten Start)
  entsteht dieselbe Welt noch einmal. Eigene Wörter wie `MIDGARD` gehen auch.
- Gleicher Code heißt gleiche Welt nur bei gleicher Spielversion. Neue Biome ändern die Karte, neue Rohstoffe oder Tiere kommen
  dazu, ohne vorhandene zu verschieben. **Änderungen an `OWGWorldGenerator` oder `Biomes.json` verändern bestehende Welten.**
- 12 x 12 Kacheln zu 200 m, ringsum Meer, Norden kalt, Süden heiß, ein Fluss vom Gebirge zum Meer. Der Boden ist noch flach.
- Jedes Biom hat eigene Bäume, Rohstoffe und Tiere, jedes Tier eigene Beute. Rezepte dürfen eine Gattung verlangen
  (`Group` in `Items.json`), z. B. `Wood` für jedes Holz oder `RawMeat` für jedes Fleisch.

## Grafik
- Der Stil ist offen. Vorschlag: realistische Landschaft, Figuren, Tiere und Gebäude leicht vereinfacht.
- Gesucht werden kostenlose Quellen (Fab, Megascans, Quaternius, KayKit, Kenney, Poly Haven). Lizenz je Paket notieren.
- Fab-Inhalte mit "Allows usage with AI: No" nicht an Claude geben, Dateinamen und Maße reichen.
- Reihenfolge: Spielfigur, ein Startgebiet komplett, Grundbauteile, weitere Epochen, Rest.
- `datanet` hat eine RTX 2060 (12 GB) und eine GTX 1060 (6 GB), aber keinen Bildschirm. Idee: Pixel Streaming.
