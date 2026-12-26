# Wo stelle ich was ein?

| Was | Datei | Danach |
|---|---|---|
| Hunger, Durst, Tempo, Wetter, Feuer, Kampf, Zähmen, Graben, Ackerbau, alle Zeiten auf einmal | `Content/OWG/Data/Settings.json` | beide neu bauen* |
| Haltbarkeit, Nährwert, Wachstumszeit, Schaden, Rüstung je Gegenstand | `Content/OWG/Data/Items.json` | beide neu bauen* |
| Tiere: Leben, Größe, Beute, Wiederkehr, Heranwachsen, Anzahl | `Content/OWG/Data/Animals.json` | beide neu bauen* |
| Tiere: Rang, Körperbau, Fell, Narben, Häufigkeit und Werte | `Content/OWG/Data/AnimalTraits.json` | beide neu bauen* |
| Bäume, Felsen, Pflanzen: Nachwachsen, Ertrag, Dichte, Aussehen | `Content/OWG/Data/ResourceNodes.json` | beide neu bauen* |
| Fertigkeiten: Lerntempo und Wirkung | `Content/OWG/Data/Skills.json` | beide neu bauen* |
| Rezepte | `Content/OWG/Data/Recipes.json` | beide neu bauen* |
| Bauteile, Türen, Fallen, Belagerung, Boote | `Content/OWG/Data/Buildables.json` | beide neu bauen* |
| Aufgaben und Aufstieg | `Content/OWG/Data/Quests.json` | beide neu bauen* |
| Texte der Geschichte, Inschriften | `Content/OWG/Data/Texts.json` | beide neu bauen* |
| Meister, Zustände der Figur | `Content/OWG/Data/Masters.json`, `Effects.json` | beide neu bauen* |
| Biome: Temperatur, Farbe, Lage | `Content/OWG/Data/Biomes.json` | beide neu bauen*, **ändert bestehende Welten** |
| Epochen und Startausrüstung | `Content/OWG/Data/Epochs.json` | beide neu bauen* |
| Adresse der Serverliste, Charaktere je Schlüssel | `Source/OWGCore/Public/OWGBuildSettings.h` | beide neu bauen |
| PvP, Spielerzahl, Epochen-Modus, Tageslänge, Weltcode | je Server beim Start, siehe `Deploy/example.env` | Server neu starten |

\* Hier wird nichts kompiliert, nur neu gepackt. Das geht deutlich schneller als nach einer Änderung am Code.

## Bequem ansehen und ändern
```bash
Scripts/data.py Settings
```
```bash
Scripts/data.py Items --felder SpoilMinutes
```
```bash
Scripts/data.py setze Settings FoodMinutes 60
```
```bash
Scripts/data.py setze Animals Mammoth RespawnMinutes 120
```
Das Werkzeug prüft jede Änderung und macht sie rückgängig, wenn etwas nicht passt. `Scripts/data.py` ohne Zusatz zeigt die Hilfe.
Danach committen und pushen, damit Client und Server dieselben Werte haben.
