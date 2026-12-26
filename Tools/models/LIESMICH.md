# Bäume, Felsen und Pflanzen

`natur/` enthält 32 Modelle in je drei Stufen für nah, mittel und fern (`.glb`), dazu die Bilder: `_C` Farbe, `_N` Normal, `_R` Rauheit, `_A` Durchsicht.

- **Quelle:** Scans von [Poly Haven](https://polyhaven.com/models), Lizenz CC0: frei, auch im Verkauf, ohne Namensnennung. Welcher Scan zu welchem Modell gehört, steht in
  `aufbereiten.py`.
- **Verkleinert** mit `aufbereiten.py`: Jeder Zweig wird ein flaches Bild. Aus 685.000 Dreiecken einer Tanne werden 50.000, 14.000 und 4.700.
- **Nach Unreal** bringt sie `Scripts/import-nature.sh`.
- **Welcher Rohstoff wie aussieht:** `Look` und `LookHeight` in `ResourceNodes.json`. **Gras und Farn je Biom:** `Cover` in `Biomes.json`.
- Es fehlen Palme, Birke, Zypresse, Getreide, Gemüse und Pilze. Sie benutzen vorerst ähnliche Modelle.
