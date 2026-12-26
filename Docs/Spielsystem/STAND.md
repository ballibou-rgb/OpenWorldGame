# Umsetzung von Spielsystem und Geschichte

Vorgabe des Nutzers vom 26.12.: `1-rohstoffe-raenge-berufe.md`, `2-werkzeuge-hitze-ketten.md`, `3-tiere.md`, `4-feinschliff.md`, dazu die vier Texte in `../Geschichte/`. Bei Widersprüchen zu älteren Texten gelten sie.
**Alles unter "Umgesetzt" ist geschrieben und ohne Engine geprüft, aber noch nie in Unreal gebaut oder gespielt.**

## Umgesetzt
| Bereich | Wie |
|---|---|
| **Härte 0 bis 6** | Zu schwaches Werkzeug prallt ab und nutzt sich fünfmal so stark ab. Gilt für Felsen, Bäume und beim Graben |
| **Werkzeug** | Axt, Spitzhacke, Schaufel, Messer, Sichel, Feldhacke je in Stein, Kupfer, Bronze, Eisen, Stahl, dazu Säge, Bauhammer, Schmiedehammer, Meißel, Angel, Netz, Harpune, Obsidianmesser |
| **Stumpf und kaputt** | Unter 20 % nur noch 60 % Leistung. Holz und Knochen zerbrechen ganz. Reparieren kostet ein Stück Material, Metall braucht einen Amboss. Einschmelzen gibt einen Barren zurück |
| **Hitze-Stufen 1 bis 4** | Rezepte verlangen Brennstoff ab einer Stufe, jeder bessere geht auch, der schwächste passende wird zuerst verbraucht. Asche und Schlacke fallen nebenbei an |
| **Verarbeitungsketten** | Kupfer, Bronze, Eisen (über Eisenluppe), Stahl, Silber, Gold, Blei, Ziegel, Löschkalk, Mörtel, Beton, Glas, Teer, Klinker, Teig und Brot, Malz und Bier, Wein, Met, Maische, Alkohol, Äther, Brandpfeil, Brandbombe, Leder, Hartleder, Boss-Rüstungen |
| **Berufe** | alle 12, höchstens 2 je Charakter, erster ab Stufe 2, zweiter ab Stufe 3, endgültig, Stufe 1 bis 100, bis 30 % mehr Haltbarkeit. Erlernt beim Meister |
| **Doppeltes Rang-Tor** | Erfahrung und Prüfung. 600, 5000 und 20000 Punkte |
| **Zerlegen** | Messer-Stufe je Tier. Zu schlechtes Messer zerstört Felle, Häute und Schuppen |
| **Rohstoffe** | 517 Gegenstände, 312 Rezepte, 93 Bauteile, 114 Fundstellen |
| **Tiere** | 111 Arten und 3 Zurückgelassene. Nachttiere, Winterschlaf, fliegende Vögel, Gift, Fischfang mit Köder |
| **Heilkunst** | Verband, Salben, Tränke, Gegengift, sechs Wirkungen (Wärme, Kühlung, Rauchschutz, Feuerschutz, Berserker, Ausdauer) |
| **Zufallsfunde** | verschüttete Truhen und Wrackteile. Drei Rezept-Fragmente ergeben ein Rezept einer anderen Epoche |
| **Grundfertigkeiten** | neu: Sammeln, Jagen, Fischen, Reiten, Tragen, Rüstung, Kälte, Hitze |

## Bewusst anders als im Dokument
| Im Dokument | Umgesetzt | Grund |
|---|---|---|
| Rom beginnt mit Zypresse, Härte 3 oder 4 (zwei Tabellen, zwei Werte) | Zypresse hat 3, dazu wächst in Rom die weiche **Pinie** | Sonst gäbe es am Start kein fällbares Holz |
| Startwerkzeug ohne Stufe | Stufe 2 wie Stein | Mit Eisen überspränge man drei Stufen |
| Salz ab Stufe 3 | an der Oberfläche mit der Hand | Meersalz, wird für frühes Pökeln gebraucht |
| Rohling, Härten und Schärfen einzeln | ein Schritt an der Schmiede | Sonst zehn Klicks je Schwert. Lässt sich ergänzen |
| Nägel aus Eisen | auch aus Kupfer | Eisen gibt es erst ab Stufe 2 |
| Jäger fangen Fische im Wasser | kleine Fische laufen nicht als Figuren herum, sondern kommen über Angel, Netz und Harpune | schont Server und Grafik |

## Feinschliff und Geschichte (umgesetzt)
| Bereich | Wie |
|---|---|
| **12 Meister** | je einer pro Welt, Platz folgt aus dem Weltcode. Rauchfahne, Feuerschein, Werkstatt. Mit E ansprechen, dort den Beruf erlernen. Gerüchte stehen in J. Der Server schreibt die Plätze ins Protokoll |
| **Aufgaben** | alle 65 mit Titel und Text, zusammen 100 Ziele. E1 bis E5 gelten für alle Völker und sind freiwillig |
| **Texte** | Aufwachen, Aufstiege, Tod, Bosse, Prunkbau, 30 Runensteine, 30 Tafeln, 30 Gedenksteine, 35 Schriften der Vorgänger, 45 Zeilen der Zurückgelassenen (50 Texte davon ergänzt), Beschreibungen für 129 Gegenstände |
| **Die Zurückgelassenen** | Nil, Hoplit, Babylon. Hausen neben den Schriften der Vorgänger, murmeln, rufen, haben am Ende manchmal einen lichten Moment |
| **Neue Ära** | Der erste Prunkbau (jetzt mit 2 Trophäen) meldet sich bei allen, im Ödland wachsen Moos, Gras, Schafgarbe und Birken, Krone und Harnisch der Herrscher werden möglich |
| **Zustände** | 20 Stück mit Meldung und Anzeige neben den Leisten |
| **Tiere** | Raubtiere jagen Wild, Rudel, Furcht vor Feuer, Brunft, Winterhunger, Wanderung, Raben über Gräbern, Ratten, Futter und Trog, Nachwuchs, Brieftaube, Falke, Karren und Pflug |
| **Handwerk** | Reparieren mit Bauhammer, drei Schlösser mit Schlüssel und Dietrich, Windmühle (zehnmal schneller, 25 % mehr), Aquädukt bewässert im Umkreis von 40 m, Fass rattensicher, Rezeptrolle und Buch, Wasser nur mit Gefäß |
| **Fertigkeiten** | Klettern, Bauen, Seefahrt, Handeln |
| **22 Gegenstände ohne Zweck** | alle haben Rezepte oder Regeln |
| **Modelle** | Tiere, Meister, Zurückgelassene, 51 Pflanzen, Steine und der Karren haben Bildvorlagen und eine Kette bis ins Spiel. Ohne Modell bleiben die alten Platzhalter |

## Vielfalt der Tiere (Wunsch des Nutzers)
Jedes Tier würfelt beim Entstehen eigene Eigenschaften, Werte und Häufigkeit in `Content/OWG/Data/AnimalTraits.json`. Zahme behalten sie, auch über Neustarts.

| Art | Was es gibt |
|---|---|
| **Rang** | Schwächling, gewöhnlich, kräftig, Veteran, **Alphatier** (doppeltes Leben, 60 % mehr Schaden, größer, mehr Beute und Erfahrung, ruft das Rudel von doppelt so weit, stirbt es, fliehen alle) |
| **Körperbau** | mager, wohlgenährt, flink, träge, muskulös |
| **Fell** | zwei weitere Fassungen je Art mit eigener Augenfarbe, dazu selten Schwärzling und Albino |
| **Narben und Gebrechen** | vernarbt, einäugig, lahmt, verwachsen. Zahme Tiere, die fast sterben, können eine Narbe behalten |
| **Alter** | Jungtier, erwachsen, alt. Alte sind etwas schwächer, sterben aber nicht am Alter |

Körperbau und Fell vererben sich, starke Eltern haben öfter starken Nachwuchs. Reitpferd und Ochse: Tempo und Tragkraft hängen von den Werten ab.
Eigene Modelle hat eine Auswahl von 46 Arten (Bereich `Variety` in `prompts.json`), sonst färbt und streckt das Spiel das gewöhnliche Modell. Mensch und Ur-Bestien sind ausgenommen.
Augenfarben gibt es nur in den gemalten Fassungen, einzeln umfärben geht nicht.

## Anders als im Feinschliff
| Im Dokument | Umgesetzt | Grund |
|---|---|---|
| Türen und Truhen ohne Schloss sind offen | ja, außer auf Servern ohne PvP | Dort könnte man sich gegen Diebe nicht wehren |
| R14 baut die „Galea“ | neues kleines Schiff für Rang 2, der Helm Galea gehört jetzt zu R15 | Beides hieß gleich |
| R20 und M20 sind Prüfung für Rang 4 | zwei Ur-Bestien sind die Prüfung, der Prunkbau ist die Aufgabe in Rang 4 | Den Prunkbau darf erst Rang 4 bauen |
| Beruf nur beim Meister | mit `MAX_PROFESSIONS` über 2 auch überall in J | zum Testen allein |
| Taube und Falke | Nachricht und Bericht kommen als Text, beide fliegen nicht sichtbar | erst mit Animationen sinnvoll |

## Fehlt noch
**Braucht Animation oder Ton:** laufende Beine, Flügelschlag, Amboss, Röhren, Heulen, Hornruf. Die Modelle aus ComfyUI haben kein Skelett und gleiten.
**Kleinigkeiten:** Seekarte und Schreibtafel zum Weitergeben, geschätzter Warenwert im Handel, Pflanzen verwelken, Jungtiere frieren ohne Stall, Wasser im Trog,
Mühle nach Wind, Aquädukt füllt Brunnen und Thermen, verbrannte Teile müssen neu gebaut werden, verschwommene Sicht bei Hitze und Rausch.
**Später:** Weg in eine neue Welt (Charakter wechselt den Server).
