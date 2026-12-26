# Entscheidungen zum Spiel

**Seit 26.12. gilt `Spielsystem/` des Nutzers.** Wo unten zu Rezepten, Werkzeug, Tieren oder Aufstieg etwas anderes steht, zählt das dort. Umsetzung: `Spielsystem/STAND.md`.

Mit dem Nutzer besprochen. "Code da" heißt geschrieben, aber noch nicht im Spiel getestet.

## Angriff und Schutz (Code da)
- Partei in Diplomatie und Krieg ist die Gruppe oder, wer allein spielt, der Charakter selbst. Wer einer Gruppe beitreten will, muss
  seinen Krieg erst beenden, wer sie verlässt, nimmt ihre Kriege mit. So entkommt niemand einem Krieg durch Gruppenwechsel.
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

## Tod, Karte, Gewicht, Ausrüstung (Code da)
- **Tod wie in Valheim:** Man verliert alles, auch die Ausrüstung. Es liegt in einem Grab an der Todesstelle, 24 Stunden lang.
  Jeder kann es ausräumen (Claude-Vorschlag, passt zu "ausrauben gehört dazu", vom Nutzer noch nicht ausdrücklich bestätigt).
- **Aufwachen:** am ersten Startplatz oder am selbst gesetzten Schlafplatz oder Bett. Wird das Bett zerstört, gilt wieder der Startplatz.
- Mit leeren Händen lassen sich in jedem Startbiom Steinbeil und Steinhacke bauen. Das prüft `validate-data.py`.
- **Karte (M):** Aufgedeckt wird, wo man war. Markiert sind eigene Position, Aufwachort und Grab.
- **Gewicht:** Jeder Gegenstand hat ein Gewicht. Grenze = `CarryBase` + `CarryPerStage` je Stufe + Tragkraft des Reittiers.
  Bis 70 % normales Tempo, dann gleichmäßig langsamer bis 60 % Tempo an der Grenze, darüber nur noch 20 %.
- **Feste Plätze:** Kopf, Körper, Beine, Füße, Umhang, Haupthand, Nebenhand. Nur Angelegtes schützt und wärmt.
  Das passende Werkzeug und im Kampf die beste Waffe nimmt die Figur von selbst in die Hand.

## Aussehen der Menüs (Wunsch des Nutzers, Code da)
- Stil wie *Valheim* und *World of Warcraft*: bewegte, gemalte Hintergründe je Epoche, Holztafeln mit Bronzerahmen, Zierschrift.
  Keine nackten Felder und Standardknöpfe.
- Bilder und Schriften liegen in `Content/OWG/UI` und werden direkt geladen, ohne Import im Editor. `Tools/ui/paint.py` malt sie.
- Ein eigenes Bild ersetzt das gemalte, wenn es dort unter diesem Namen liegt: `Epoch_Roman.png`, `Epoch_Medieval.png`, `Epoch_Norse.png`
  (ganzer Hintergrund), `Button_Normal.png` und die übrigen Rahmen, `Figure_Roman_Male.png` (Figur in der Charakterwahl, 480 x 720, freigestellt).
- Offen: echte 3D-Figur in der Charakterwahl, Musik, Geräusche, Symbole im Inventar, Charakter löschen.

## Kampf (Code da, noch nicht mit echter Engine gebaut)
Vom Nutzer: genau wie in Valheim. Daraus folgt, von Claude ausgearbeitet:
- Blocken mit Schild oder Waffe, im richtigen Moment abgewehrt gerät der Gegner ins Taumeln. Ausweichrolle. Beides kostet Ausdauer.
- Leichter und schwerer Angriff, Rückstoß, mehr Schaden auf ahnungslose Gegner.
- Schadensarten Hieb, Stich und Stumpf, Gegner sind gegen sie verschieden empfindlich.
- Fernkampf: Bogen für alle, dazu Pilum (Rom), Armbrust (Mittelalter), Wurfaxt (Wikinger). Pfeile sind Munition mit Gewicht.
- Waffen, Werkzeug, Schilde und Rüstung nutzen sich ab und werden an der Werkbank repariert.
- Der Server prüft Reichweite, Zeitpunkt und Ausdauer. Fertigkeiten, die durch Benutzen steigen, sind noch zu besprechen.
- Tasten: links schlagen oder spannen, Mitte schwerer Schlag, rechts blocken, rechts + Leertaste ausweichen, E benutzen und füttern.
- Offen: Animationen, Kombos, Geräusche, Brandpfeile, Bogen gezielt zoomen.

## Schnellleiste und Baumodus (Wunsch des Nutzers, Code da)
- Vom Nutzer: Felder wie bei WoW, rechts von oben nach unten, Tasten 1 bis 9, frei belegbar, damit wechselt man Waffe und Werkzeug. Der Baumodus muss sich klar verlassen lassen.
- Ein Feld merkt sich den Gegenstand, kein Fach im Inventar. Der Server speichert die Leiste beim Charakter (`FOWGHotbar`), belegt wird sie durch Ziehen. Neue Waffen, Werkzeuge und Schilde
  legen sich einmalig auf ein freies Feld.
- Taste: Waffe oder Schild in die Hand, noch einmal legt weg. Essen und Heilung werden verbraucht, anderes wird für E gewählt. 0 leert die Hand.
- Was man selbst in die Hand genommen hat, bleibt auch im Kampf dort. Beim Abbauen greift die Figur weiter von allein zum passenden Werkzeug.
- Bauen endet mit Esc, Rechtsklick oder 1 bis 9. B öffnet das Baumenü, schließt man es ohne Auswahl, ist man fertig.
- In den Händen sind einfache Platzhalter zu sehen. Offen: echte Modelle.

## Fertigkeiten (vom Nutzer entschieden, Code da)
- Man wird durch Benutzen besser, wie in Valheim, Stufe 0 bis 100. Jede Stufe braucht mehr Übung. Liste und Werte: `Skills.json`.
- Laufen, Schwimmen, Ausdauer, Schleichen, Waffenarten, Blocken, Holzfällen, Bergbau, Graben, Tierzähmen.
- Beim Tod gehen wie in Valheim 5 % jeder Fertigkeit verloren (`SkillLossPercent`, 0 schaltet das ab).
- Rennen mit Umschalt, kostet Ausdauer. **Tauchen** kommt zusammen mit dem echten Wasser, vorher gibt es nichts zum Tauchen.

## Handel (vom Nutzer entschieden, Code da)
- Nur direkt von Spieler zu Spieler, mit Münzen oder Waren. Händler als NPC vielleicht später.
- Beide müssen sich anfragen und nah beieinander stehen. Jeder sieht Menge und Zustand der Ware. Getauscht wird erst, wenn beide
  zusagen, und jede Änderung hebt die Zusagen auf.
- Münzen sind normale Gegenstände (Denar, Pfennig, Hacksilber), geprägt aus Silbererz. Was sie wert sind, machen die Spieler aus.

## Rohstoffe verarbeiten (Wunsch des Nutzers, Code da)
- Viele Rohstoffe taugen erst verarbeitet etwas. Jedes Gerät hat seine Aufgabe, Rezepte und Zeiten stehen in `Recipes.json` (`Station`, `Seconds`).

| Gerät | Macht aus |
|---|---|
| Sägebock | Holz: Bretter, doppelt so viele wie von Hand |
| Kohlenmeiler | Holz: Holzkohle, doppelt so viel wie am Lagerfeuer |
| Brennofen | Ton: Ziegel. Kalkstein: Branntkalk für Mörtel |
| Schmelzofen | Erz und Kohle: Barren aus Kupfer, Zinn, Eisen, Silber, Gold, Blei. Kupfer und Zinn: Bronze |
| Schmiede | Barren: Nägel, Beschläge, Eisenringe, Münzen, Rohre, Waffen, Werkzeug, Rüstung |
| Hochofen (Mittelalter) | Eisen und Kohle: Stahl |
| Steinmetzplatz | Kalkstein, Granit, Sandstein: Steinquader für Straße, Burgmauer, Windmühle |
| Gerbgestell, Webstuhl | Häute: Leder. Flachs, Wolle: Stoff |
| Handmühle, Presse, Gärfass | Getreide: Mehl. Trauben, Oliven, Flachs: Most, Öl. Danach Wein, Bier, Met |

- Zutaten hineingeben (Rezept im Inventar anklicken, auch mehrmals), das Gerät arbeitet allein weiter, auch wenn niemand da ist oder der Server
  aus ist. Fertiges mit E abholen. Ein Gerät macht nur eine Sache auf einmal, mehrere Geräte teilen sich die Arbeit.
- "Kohle (beliebig)" heißt Holzkohle oder Steinkohle, nur Stahl braucht echte Kohle.
- Wird ein Gerät zerstört, fällt Fertiges heraus, Angefangenes ist verloren. Benutzen dürfen es Besitzer, Gruppe und Verbündete.
- Zeiten und Mengen sind geschätzt. Alles auf einmal ändern: `WorkTimeFactor`, Warteschlange: `StationQueue`.
- Offen: Rauch und Glut an arbeitenden Geräten, eigene Modelle, bessere Barren durch bessere Öfen.

## Tierprodukte (Wunsch des Nutzers, Code da)
- Zahme Tiere geben regelmäßig etwas: Huhn Eier und Federn, Kuh, Ziege, Schaf, Kamel und Rentier Milch, Schaf Wolle, Biene Honig und
  Wachs, Hirsch und Elch Geweih, fast alle Mist. Takt je Art: `ProductMinutes` in `Animals.json`.
- Daraus wird: Käse, Butter, Spiegeleier, Honigkuchen, Kerzen, Pfeile (brauchen Federn), Knochenmesser, Geweihhacke, Hornbogen.
- Offen: Müssen Tiere gefüttert werden, damit sie etwas geben? Zucht mit Nachwuchs?

## Begleiter (Wunsch des Nutzers, Code da)
- Ein gefangenes Tier nicht töten, sondern füttern: Mit jeder Fütterung wächst das Vertrauen, bei 100 % ist es zahm.
  Wie oft (`TameEffort`) und womit (`Diet`), steht je Art in `Animals.json`. Jungtiere fassen doppelt so schnell Vertrauen.
- Scheue Tiere erreicht man schleichend. Raubtiere bemerken einen vorher, sie muss man in einer Falle oder jung füttern.
  Nach der ersten Fütterung läuft das Tier nicht mehr weg und greift nicht an. Ein Schlag macht alles Vertrauen zunichte.
- G: Das nächste eigene Tier folgt oder wartet. Höchstens zwei gleichzeitig (`PetLimit`).
- Begleiter greifen an, was ihren Menschen angreift oder was er angreift, nie Freunde. Sie heilen außerhalb des Kampfes. Tot bleibt tot.
- Offen: Namen geben, Hunger, Zucht, Rüstung für Tiere, Lasten tragen.

## Bauen, Inventar, Menüs (Code da)
- **Wie in Valheim.** Bauteile rasten an Ecken und Kanten benachbarter Teile ein, Alt schaltet das um. Drehung in 22,5-Grad-Schritten.
  Vorschau: blau eingerastet, grün frei, rot nicht erlaubt. Der Server prüft Platz, Abstand, Halt und Hindernisse selbst.
- **Sichtbar ist nur, was man kann:** Epoche und Stufe passen, und alle Materialien hatte man schon einmal in der Hand.
  Neu Freigeschaltetes wird gemeldet. Das Wissen bleibt nach dem Tod.
- **Statik (vom Nutzer gewünscht):** Der Boden gibt 100 Halt. Nach oben geht je Teil wenig verloren, zur Seite viel, bei 0 stürzt es ein.
  Holz schafft etwa 4 Stockwerke und 3 Böden freien Überhang, Pfosten und Stein deutlich mehr. Einstürze verletzen und lassen 30 % Material
  liegen. Beim Laden eines Spielstands stürzt nie etwas ein. Werte: `SupportLossUp`, `SupportLossSide` in `Buildables.json`.
- Tab Inventar, Ausrüstung und Handwerk. B Baumenü mit Kategorien. J Aufgaben, Gruppe, Diplomatie. M Karte.
- Ziehen mit der Maus zwischen Inventar, Ausrüstung und Schnellleiste, Rechtsklick benutzt oder legt an.
- **Mehrere Etagen (vom Nutzer gewünscht):** Leiter, Holz- und Steintreppe, Steinboden, Geländer und schräge Dächer. Für die Öffnung im Boden lässt man ein
  Feld oder einen halben Boden frei. Leiter: davorstellen, W hinauf, S hinunter, seitlich steigt man ab.
- **Was zusammenpasst (vom Nutzer gewünscht):** Heißes (`bHot`) darf nicht auf Brennbarem stehen, Holzboden also nur mit Steinboden darüber. Schweres und
  Eingegrabenes (`bGroundOnly`) steht nur auf dem Erdboden. Beides in `Buildables.json`. Was vorher schon stand, bleibt stehen.

## Schiffe selbst bauen (Wunsch des Nutzers, erster Teil im Code)
- Vom Nutzer: ganze Schiffe aus Einzelteilen, auch ein Hausboot mit Bett. Das Bett setzt dort **keinen** Startpunkt.
- **Erster Teil, Code da:** Kleiner und großer Kiel (`AOWGShip`), darauf baut man wie an Land, höchstens `ShipMaxParts` Teile. Das Steuerruder lenkt, alle
  anderen stehen frei auf dem Schiff und fahren mit. Gebaut wird nur, wenn es liegt. Es hält vor Land, fremden Bauten und dem Rand der Karte.
- Teile an Bord stehen in der Datenbank relativ zum Kiel. Beim Fahren ändert sich nur er.
- **Zweiter Teil, wenn der erste auf dem echten Server läuft:** Gewicht und Tragkraft, Segel und Ruder als Antrieb, Wellengang, Anker, einmal um die Welt fahren.
- Die fertigen Boote bleiben als schneller Weg.
- Offen: Wer sich an Bord abmeldet, wacht am selben Ort auf, auch wenn das Schiff inzwischen weg ist.
- Schwierig ist, dass Personen auf einem fahrenden Schiff laufen. Das muss zuerst auf einem echten Server ausprobiert werden.

## Wetter und Feuer (Code da)
- Wetter zieht als Fronten über die Karte und folgt allein aus Weltcode, Weltzeit und Ort (`OWGWeather`). Je Biom und Jahreszeit
  verschieden: Regen, Schnee, Gewitter, Nebel, Sandsturm. Ein Wetter dauert rund 15 echte Minuten.
- Regen und Wind kühlen im Freien, gießen Äcker und löschen Feuer ohne Dach. Schnee färbt den Boden, wo es friert.
- **Blitze** schlagen in der Nähe von Spielern ein und treffen bevorzugt Hohes: Bäume, Türme, Personen im Freien. Rüstung hilft nicht.
- **Feuer** greift auf berührende brennbare Teile über, verletzt Nahestehende und zerstört Teile, danach entscheidet die Statik.
  Löschen kann jeder mit Wasser. Offenes Feuer direkt an Holz kann selten einen Brand auslösen. Stein brennt nie.
- Offen: sichtbarer Regen, Schneefall, Blitz, Donner und Flammen (Client), Brandpfeile, zugefrorenes Wasser, kahle Bäume.

## Landschaft und Wasser (Code da, noch nicht mit der Engine gebaut)
- Berge bis etwa 100 m, Hügel, Täler, Buchten und Strände folgen aus dem Weltcode (`OWGLand`). Je Biom: `Height` und `Relief` in `Biomes.json`,
  dazu `Shore` für den Strand. Vorschau ohne Engine: `Tools/landtest/run.py --karte MIDGARD karte.png`.
- **Alle Gewässer liegen auf einer Höhe**, der des Meeres. Fluss und See sind Süßwasser. Bis 16 m neben offenem Wasser steht das Grundwasser gleich
  hoch: Löcher und Keller unter dem Wasserspiegel laufen dort voll. Ein Kanal vom Ufer ins Land füllt sich weiter, ein Damm legt ihn trocken.
- **Die Welt ist rund (vom Nutzer entschieden):** Im Osten hinaus geht es im Westen weiter. Wer über einen Pol fährt, kommt auf der anderen Seite der
  Welt vom selben Pol wieder herunter, wie auf der Erde. Die Karte (M) zeigt sie als drehbare Kugel mit Zoom (`OWGGlobe`), auf Wunsch auch flach.
  Vorschau: `Tools/landtest/run.py --kugel MIDGARD kugel.png`. Der Übergang liegt immer im offenen Meer, die andere Küste ist von dort schon zu sehen. Einmal herum sind es je nach Weltgröße 2,4 bis 6,4 km, dafür braucht man ein Boot. Der Boden selbst
  bleibt eben, eine echte Kugel würde Bauen, Graben und Statik unmöglich machen. Mitspieler und Tiere jenseits der Linie sieht man erst nach dem Übertritt.
- Im Tiefen schwimmt man auf der Stelle an der Oberfläche, Boote brauchen 1,3 m Wasser, Beute treibt. E am Ufer trinkt und schöpft Wasser.
- Gebäude dürfen am Hang teilweise im Boden stecken. Am Steilhang ab etwa 40 Grad wächst nichts.
- **Welten von vorher passen nicht mehr**, der Server lehnt sie mit einer Erklärung ab. Neue Welten heißen ohne Vorgabe `Land-<Port>`.
- Noch nicht drin: Tauchen, Strömung, Bergseen, Wasserfälle, Regen in Löchern, Rinnen und Wasserräder, Fallschaden.

## Graben (erster Stand im Code), Wasser umleiten (nur Kanäle)
- **Code da:** Löcher, Tunnel und Aufschüttungen überall an Land bis 40 m tief. Oben 3 m Erde (Schaufel), darunter Gestein und Erzadern
  (Spitzhacke). Aufschütten kostet genau so viel Erde, wie das Loch gebracht hat. Untergrabene Gebäude verlieren ihren Halt.
  Unter der Erde ist man vor Regen und Blitz geschützt.
- **Eigenes System, kein Plugin** (`OWGTerrain`, `AOWGTerrainChunk`): Der Boden bleibt flach, bis jemand gräbt. Dann ersetzt ein
  Würfel von 8 m die Stelle. Gespeichert und übertragen werden nur die Spatenstiche. Reicht auch für schwache Rechner.
- **Tunnel (vom Nutzer entschieden):** hält 6 m ab dem Eingang oder der letzten Stütze, danach bröckelt die Decke. 30 Sekunden später
  stürzt sie ein und der Tunnel ist zu. Als Stütze zählt jedes tragende Bauteil ab 1,5 m Höhe, etwa Pfosten. Verschüttete werden verletzt und
  kommen oben heraus. Werte: `TunnelMeters`, `TunnelWarnSeconds`, `TunnelDamage`.
- Noch nicht drin: Licht und Luft unter der Erde, Graben unter Wasser, Hügel als Ausgangsgelände.
- **Graben wie in echt, ausdrücklich mehr als in Valheim:** Löcher, Gräben, Tunnel, Räume unter der Erde, darin bauen.
- **Wasser umleiten:** Fluss- und Meerwasser läuft in gegrabene Kanäle.
- Technische Folge: Die normale Unreal-Landschaft kann keine Höhlen und Tunnel. Nötig ist ein Gelände aus Volumen (Voxel). Das muss
  feststehen, **bevor** die echte Landschaft gebaut wird. Erst ein kleiner Versuch: ein Hügel, ein Tunnel, zwei Spieler, Speichern.
- **Entschieden: Graben geht überall in der Welt**, "wie im echten Leben". Tiefe zunächst rund 40 m, darunter fester Fels.
- **Wasser transportieren:** Holzrinnen, Aquädukte und Wasserräder. Gegrabene Becken lassen sich füllen, Überschwemmungen gibt es auch.
- Vorschlag von Claude zum Wasser: zwei Teile. (1) Offenes Wasser in groben Zellen mit Wasserstand, fließt bergab, füllt Gräben und
  Becken. (2) Leitungen (Rinne, Aquädukt, Rohr) als Netz mit Durchfluss und Gefälle. Bergauf nur mit Schöpfrad. Wasserräder treiben
  Mühle, Säge und Hammerwerk an. Hochwasser durch Starkregen und Schneeschmelze, Dämme und Deiche schützen.
- **Regen sammelt sich** in Löchern und füllt sie je nach Stärke über Tage oder Wochen. Häuser können durch Fehlbau volllaufen, etwa
  Keller ohne Abfluss oder unter dem Wasserspiegel. Dann gehen Feuer aus, Vorräte und Betten leiden.
- Vorschlag von Claude, offen: Tunnel brauchen Stützen, Erze liegen unterirdisch, Untergraben von Mauern.

## Fortschritt
- Weiter kommt man, wenn bestimmte Dinge erfüllt sind, nicht nach Zeit. Eine Stufe darf Tage oder Wochen dauern.
  Die Bedingungen stehen in `Quests.json` (Mengen sind ein erster Entwurf, beim Testen anpassen):
  Stufe 1 auf 2 Grundversorgung, 2 auf 3 Metall, Tierzucht, erste große Bauten, 3 auf 4 Großbauten, zwei Bosse und Austausch.
- **Für die höchste Stufe ist eine andere Epoche zwingend nötig** (vom Nutzer entschieden): 40 Punkte aus gelernten Rezepten (je 5) oder
  verbauten und verarbeiteten fremden Waren (je 1), egal ob durch Handel, Bündnis oder Raub. Auf Servern mit nur einer Epoche entfällt das.

## Welt (Code da)
- Jeder Server erzeugt seine Welt beim ersten Start einmalig und behält sie für immer. Ohne Vorgabe ist sie zufällig.
- **Weltcode:** steht im Server-Log und im Spielstand, z. B. `K7QM-4XWT`. Mit demselben Code (`WORLD_CODE` beim allerersten Start)
  entsteht dieselbe Welt noch einmal. Eigene Wörter wie `MIDGARD` gehen auch.
- Gleicher Code heißt gleiche Welt nur bei gleicher Spielversion. Neue Biome ändern die Karte, neue Rohstoffe oder Tiere kommen
  dazu, ohne vorhandene zu verschieben. **Änderungen an `OWGWorldGenerator` oder `Biomes.json` verändern bestehende Welten.**
- **Größe nach Spielerzahl (vom Nutzer entschieden):** Beim Erzeugen berechnet der Server aus den Spielerplätzen die Seitenlänge und schreibt sie in den
  Spielstand. Wurzel aus (Plätze x `WorldTilesPerPlayer`) plus Meer, mindestens 2,4 km (bis 20 Plätze), höchstens 6,4 km (ab etwa 180).
  50 Plätze ergeben 3,6 km, 100 Plätze 5,2 km. Wer die Plätze später ändert, behält seine Welt. Gleicher Code mit anderer Größe ist eine andere Welt.
  In großen Welten kommt jedes Biom mehrmals vor, Flüsse und Tiere entsprechend mehr.
- Kacheln zu 200 m, ringsum Meer, kalt an beiden Polen, heiß am Äquator in der Mitte, ein Fluss vom Gebirge zum Meer.
- Jedes Biom hat eigene Bäume, Rohstoffe und Tiere, jedes Tier eigene Beute. Rezepte dürfen eine Gattung verlangen
  (`Group` in `Items.json`), z. B. `Wood` für jedes Holz oder `RawMeat` für jedes Fleisch.

## Grafik
- **Aussehen je Epoche (vom Nutzer gewünscht, 26.12.):** Dinge, die es überall gibt (Tunika, Brot, Truhe, Bett ...), sehen je Epoche anders aus, Werte und Rezepte
  bleiben gleich. Rohstoffe wie Holz oder Erz sehen überall gleich aus, Einzelstücke wie Gladius oder Langschwert gab es schon.
  - **Gegenstände:** Es zählt die Epoche des Betrachters. Eine eingetauschte Tunika sieht beim neuen Besitzer also aus wie seine eigenen (Vorschlag, damit gleiche
    Gegenstände stapelbar bleiben).
  - **Bauteile:** Es zählt die Epoche des Erbauers, alle sehen dasselbe. Gespeichert in `building.style`, Spielstand Version 14.
  - Bilder und Modelle heißen `Name_Roman`, `Name_Medieval`, `Name_Norse`. Fehlt eines, gilt `Name`. Fototexturen je Epoche: `EpochSurface` in `Buildables.json`.
- **Ziel vom Nutzer bestätigt (26.12.): wirklich realistisch, "eine echte Welt".** Alles, was jetzt Klotz oder Zylinder ist, ist Platzhalter.
- Geprüfte Quelle für Natur: Poly Haven, fotogescannt, CC0, abrufbar über eine offene Schnittstelle. Vorhanden sind unter anderem Tanne, Kiefer, Laubbäume,
  Schösslinge, Totholz, Baumstümpfe, Felsen, Klippen, Küstengestein, Farn, Moos, Gras, Sträucher, Blumen. Es fehlen Tiere, Menschen und viele Baumarten.
- **3D-Modelle aus ComfyUI (Vorschlag des Nutzers, geprüft 26.12., noch nichts ausprobiert):**

  | Werkzeug | Für uns | Grund |
  |---|---|---|
  | **Pixal3D und TRELLIS.2**, seit August 2026 fest in ComfyUI | **erste Wahl für Einzelstücke** | aus einem Bild ein Modell mit Farbe, Normal, Rauheit, Metall und Schatten. Laut ComfyUI frei, auch für den Verkauf. Fertiger Ablauf mit TRELLIS.2: `COMFYUI.md`, Teil D. Ein Anwender maß 10,6 GB Grafikspeicher |
  | TRELLIS über ältere Zusatzpakete | nein | nutzt nvdiffrast, dessen Lizenz den Verkauf ausschließt |
  | Hunyuan3D 2 und 2.1 | **nein** | Lizenz gilt ausdrücklich nicht in der EU |
  | TripoSR | Notlösung | MIT, 6 GB, aber grobe Formen |

  Gut geeignet für Geräte, Truhen, Waffen, Statuen und Beute. Für Bäume, Gras und Felsen sind Scans besser. Figuren und Tiere brauchen ein Skelett für Animationen,
  das liefert keines dieser Werkzeuge mit.
- Höhenkarten aus ComfyUI passen nicht: Unser Gelände entsteht aus dem Weltcode, ist grabbar und für jede Welt anders. Himmelsbilder (HDRI) auch nicht, weil Tageszeit
  und Wetter wechseln. PBR-Texturen haben wir als Fotos, aus ComfyUI nur für Besonderes wie Runen oder Stoffmuster.
- Reihenfolge: 1. Bäume, Felsen und Gras, 2. Himmel, Licht, Wasser, 3. Figur mit Animationen, 4. Tiere, 5. Bauteile und Geräte, 6. Gegenstände in der Hand.
- **Stil: realistisch.** Mindestanforderung für Spieler damit etwa RTX 2060, die GTX 1060 ist eher zu schwach. Quellen: Megascans auf Fab,
  MetaHuman, Poly Haven. Jedes Modell braucht Nanite oder LODs.
- Gesucht werden kostenlose Quellen (Fab, Megascans, Quaternius, KayKit, Kenney, Poly Haven). Lizenz je Paket notieren.
- Fab-Inhalte mit "Allows usage with AI: No" nicht an Claude geben, Dateinamen und Maße reichen.
- Reihenfolge: Spielfigur, ein Startgebiet komplett, Grundbauteile, weitere Epochen, Rest.
- `datanet` hat eine RTX 2060 (12 GB) und eine GTX 1060 (6 GB), aber keinen Bildschirm. Idee: Pixel Streaming.

## Plattformen
- Der Client erscheint für Linux und Windows, beide auch über Steam. Der Server läuft unter Linux.
- Steam ist kein eigener Build, sondern ein Verteilweg für die Linux- und Windows-Fassung.
- Jede Plattform wird vom selben Commit gebaut. Windows lässt sich mit Unreal nur auf einem Windows-Rechner bauen.

## Menüs
- Einheitlicher Stil: dunkle Eiche, abgenutztes Leder, gehämmerte Bronze (Vorschlag von Claude, noch nicht bestätigt). Bilder siehe `COMFYUI.md`.
- Einstellungen im Hauptmenü und im Pausenmenü (Esc): Grafik, Ton, Steuerung und Sicht (Code da).
- Vor dem Start erscheint kein Fenster zum Grafiktreiber mehr. Hinweise zum Rechner und Nachrichten des Betreibers stehen im Spiel unter
  "Infos" (Code da). Neue Nachrichten sieht jeder Spieler 20 Sekunden lang oben in der Mitte.

## Chat und Spielerliste (Code da)
- Zwei Kanäle: Welt (Enter) erreicht alle, die online sind. Verbündete (V) erreicht die eigene Gruppe und alle Verbündeten.
- Der Server kürzt auf 200 Zeichen und bremst Dauerschreiber. Nachrichten werden nicht gespeichert.
- Die Spielerliste (P) zeigt alle Charaktere der Welt mit Epoche, Stufe, Gruppe und ob sie online sind. Den Ort verrät sie nicht.
