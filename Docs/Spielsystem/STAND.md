# Umsetzung der drei Spielsystem-Dokumente

Vorgabe des Nutzers vom 26.12.: `1-rohstoffe-raenge-berufe.md`, `2-werkzeuge-hitze-ketten.md`, `3-tiere.md`. Bei Widersprüchen zu älteren Texten gelten sie.
**Alles unter "Umgesetzt" ist geschrieben und ohne Engine geprüft, aber noch nie in Unreal gebaut oder gespielt.**

## Umgesetzt
| Bereich | Wie |
|---|---|
| **Härte 0 bis 6** | Zu schwaches Werkzeug prallt ab und nutzt sich fünfmal so stark ab. Gilt für Felsen, Bäume und beim Graben |
| **Werkzeug** | Axt, Spitzhacke, Schaufel, Messer, Sichel, Feldhacke je in Stein, Kupfer, Bronze, Eisen, Stahl, dazu Säge, Bauhammer, Schmiedehammer, Meißel, Angel, Netz, Harpune, Obsidianmesser |
| **Stumpf und kaputt** | Unter 20 % nur noch 60 % Leistung. Holz und Knochen zerbrechen ganz. Reparieren kostet ein Stück Material, Metall braucht einen Amboss. Einschmelzen gibt einen Barren zurück |
| **Hitze-Stufen 1 bis 4** | Rezepte verlangen Brennstoff ab einer Stufe, jeder bessere geht auch, der schwächste passende wird zuerst verbraucht. Asche und Schlacke fallen nebenbei an |
| **Verarbeitungsketten** | Kupfer, Bronze, Eisen (über Eisenluppe), Stahl, Silber, Gold, Blei, Ziegel, Löschkalk, Mörtel, Beton, Glas, Teer, Klinker, Teig und Brot, Malz und Bier, Wein, Met, Maische, Alkohol, Äther, Brandpfeil, Brandbombe, Leder, Hartleder, Boss-Rüstungen |
| **Berufe** | alle 12, höchstens 2 je Charakter, erster ab Stufe 2, zweiter ab Stufe 3, endgültig, Stufe 1 bis 100, bis 30 % mehr Haltbarkeit. Wahl im Menü (J) |
| **Doppeltes Rang-Tor** | Erfahrung und Prüfung. 600, 5000 und 20000 Punkte |
| **Zerlegen** | Messer-Stufe je Tier. Zu schlechtes Messer zerstört Felle, Häute und Schuppen |
| **Rohstoffe** | 472 Gegenstände (vorher 238), 259 Rezepte, 81 Bauteile, 106 Fundstellen |
| **Tiere** | 111 Arten. Nachttiere, Winterschlaf, fliegende Vögel, Gift, Fischfang mit Köder |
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

## Fehlt noch
**Tiere:** Raubtiere jagen Wild, Raben über Gräbern, Ratten an Vorräten, Brieftaube, Falke als Späher, Zucht und Futter, Wanderungen, Brunft, Rudel, Hunger im Winter, Wagen und Pflug ziehen.
**Handwerk:** Bauteile reparieren, Schlösser, Mühle und Aquädukt mit Wirkung, Fässer als Behälter, Buch und Rezeptrolle zum Weitergeben, Wasser nur mit Eimer.
**Fertigkeiten:** Klettern, Bauen, Seefahrt, Handeln.
**Gegenstände ohne Zweck:** Boss-Trophäen, Edelsteine, Perlen, Elfenbein, Reißzähne, Hauer, Fensterglas, Linsen, Papier, Tinte, Seife, Fässer, Schiefer, Salpeter,
Chitin, Fischbein, Ambra, Bibergeil, Schildkrötenpanzer, Froschschleim, Glühwürmchen, Igelstacheln. Sammeln kann man alles schon, dafür fehlen Rezepte oder Regeln.
**Aussehen:** eigene Modelle für alle Tiere und Pflanzen.

