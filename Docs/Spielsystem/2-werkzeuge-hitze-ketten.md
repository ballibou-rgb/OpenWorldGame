# Spielsystem – Teil 2: Werkzeuge, Haltbarkeit, Hitze & Verarbeitungsketten

Dieses Dokument beschreibt den technischen „Maschinenraum“ des Spiels: Womit Rohstoffe abgebaut werden, wie Werkzeug-Härte und Haltbarkeit funktionieren, welche Hitze-Stufen und Brennstoffe nötig sind und wie jedes Material Schritt für Schritt verarbeitet wird.

---

## 1. Das Werkzeug-, Härte- & Haltbarkeits-System

Jeder abbaubare Rohstoff in der Welt hat eine **Härte-Stufe (Tier 0 bis 6)**. Jedes Werkzeug hat ein **Material-Tier**, eine feste **Haltbarkeit** (Anzahl Nutzungen/Schläge) und eine **Effizienz** (Abbaugeschwindigkeit & Ertrag).

**Grundregel:** Ist das Werkzeug-Tier niedriger als die Härte des Rohstoffs, gibt es **keinen Abbau** (*„Werkzeug zu schwach“* – es prallt ab und verliert trotzdem massiv Haltbarkeit).

### Die Material-Stufen für Werkzeuge & Waffen
| Tier | Material | Typische Haltbarkeit | Abbau-Tempo | Baut ab bis Härte | Reparatur-Station & Material |
|---|---|---|---|---|---|
| **0** | **Bloße Hände / Stock** | unbegrenzt / 15 | 0,5× | Tier 0 (Äste, Beeren, lose Erde) | keine (Stock bricht endgültig) |
| **1** | **Holz / Knochen** | ~35–50 Schläge | 0,75× | Tier 1 (Lehm, Sand, Torf, Weichholz-Äste) | Werkbank + Holz/Knochen |
| **2** | **Stein / Flint** | ~75–100 Schläge | 1,0× | Tier 2 (Feldstein, Kalkstein, Weichholz-Stämme, Raseneisen, Kupfer-Oberfläche) | Werkbank + Stein/Flint + Seil |
| **3** | **Kupfer** | ~160–200 Schläge | 1,25× | Tier 3 (Sandstein, Schiefer, Kupfererz, Zinnerz, Kohle-Oberfläche, Eiche/Esche) | Schleifstein/Amboss + Kupferbarren |
| **4** | **Bronze** | ~300–380 Schläge | 1,5× | Tier 4 (Granit, **Eisenerz**, Steinkohle, Bleierz, Zypresse, Akazie) | Amboss + Bronzebarren |
| **5** | **Eisen** | ~600–750 Schläge | 1,85× | Tier 5 (Marmor, Silbererz, Golderz, Schwefel, Urwaldriesen, tiefe Adern) | Amboss + Eisenbarren + Kohle |
| **6** | **Stahl** *(Mittelalter-Tech)* | ~1.400–1.800 Schläge | 2,3× | Tier 6 (**Obsidian**, Edelstein-Adern, tiefster Tiefbau, maximale Ausbeute) | Meister-Amboss + Stahlbarren + Steinkohle |
| **S** | **Obsidian-Verstärkt** *(Spezial)* | ~250 (spröde!) | 2,8× (extrem scharf) | Spezial für Messer/Klingen/Pfeile (maximaler Zerlege- & Schnitt-Ertrag) | Werkbank + Obsidiansplitter |

*(Hinweis: Das Berufs-Skill-Level des Herstellers bestimmt zusätzlich die Qualität – ein Meister-Schmied schmiedet z. B. +30 % mehr Haltbarkeit als ein Lehrling.)*

### Verschleiß- & Reparatur-Regeln
* **Abnutzung:** Jeder Schlag/Arbeitsgang zieht Haltbarkeit ab (harte Materialien ziehen mehr ab als weiche).
* **Stumpf / Kaputt:** Ab **20 % Haltbarkeit** wird das Werkzeug stumpf (langsameres Arbeiten). Bei **0 %** ist es **unbrauchbar** (bleibt als „zerbrochenes Werkzeug“ im Inventar – nur Tier 0/1 zerbricht komplett zu Schrott).
* **Reparieren:** Kostet weniger Material als ein Neubau (z. B. 1 Barren statt 3), erfordert aber die passende Station (Werkbank / Schleifstein / Amboss) und den passenden Rang/Skill.
* **Einschmelzen (Recycling):** Alte, überholte Kupfer- oder Eisenwerkzeuge können im Schmelzofen wieder zu einem Teil ihrer Barren eingeschmolzen werden.

### Alle Werkzeug-Arten
* **Spitzhacke:** Steine, Felsen, Erze, Kohle, Salz, Schwefel, Eis, Obsidian, Tunnelbau (Graben im Fels).
* **Axt** *(Dolabra / Fällaxt / Bartaxt)*: Bäume fällen, Stämme zerlegen, Rinde schälen, Holzwände einreißen.
* **Schaufel / Spaten:** Erde, Lehm, Sand, Torf, Schnee, Kompost, Gräben & Keller ausheben.
* **Feldhacke & Pflug:** Boden für Äcker umbrechen, Furchen ziehen, Unkraut jäten.
* **Sichel / Sense:** Getreide, Flachs, Hanf, Kräuter sauber ernten (ohne Werkzeug geht Saatgut/Ertrag verloren).
* **Messer / Häutemesser:** Tiere ausnehmen, Häuten (Leder/Pelz), Sehnen/Knochen/Boss-Schuppen gewinnen, Schnitzen, Kochen.
* **Säge:** Baumstämme am Sägebock in Bretter und Balken schneiden.
* **Bauhammer:** Gebäude errichten, Wände aufwerten, Strukturen reparieren.
* **Schmiedehammer & Zange:** Zwingend nötig am Amboss, um glühende Barren zu formen.
* **Steinmetz-Meißel:** Blöcke glatt behauen (Marmor, Granit, Runensteine, Säulen).
* **Angel / Netz / Harpune:** Fische, Hochseefisch, Robben, Wale (Harpune ab Eisen/Stahl).
* **Eimer / Wasserschlauch / Glasphiole:** Flüssigkeiten (Wasser, Milch, Öl, Teer, Äther) transportieren.

---

## 2. Abbau- & Sammel-Matrix (Werkzeug-Pflicht je Rohstoff)

| Rohstoff-Gruppe | Benötigtes Werkzeug | Mindest-Tier | Ergebnis beim Abbau |
|---|---|---|---|
| Äste, Beeren, Pilze, Kiesel, Muscheln | Bloße Hand | Tier 0 | Direkt einsammelbar |
| Erde, Sand, Ton (Lehm), Torf, Schnee | Schaufel | Tier 1 (Holz) | Klumpen/Blöcke (Holzschaufel bricht schnell, Eisen gräbt 3× schneller) |
| Feldstein, Flint, Kalkstein | Spitzhacke | Tier 1–2 (Holz/Stein) | Bruchstein, Flintsplitter, Kalkbrocken |
| **Weichholz** (Kiefer, Birke, Weide) | Axt | Tier 2 (Stein/Flint) | Rohstämme, Rinde, Äste |
| **Hartholz** (Eiche, Esche, Zypresse, Akazie) | Axt | Tier 3 (Kupfer) | Hartholz-Stämme, Baumharz |
| **Urwaldriesen** (Dschungel-Edelholz) | Axt | Tier 5 (Eisen) | Edelholz-Stämme |
| **Raseneisenerz** (Sumpf), **Kupfererz** (Oberfläche) | Spitzhacke | Tier 2 (Stein/Flint) | Roherz (geringe Ausbeute mit Stein, höher mit Kupfer+) |
| **Zinnerz, Schiefer, Sandstein, Salz** | Spitzhacke | Tier 3 (Kupfer) | Roherz / Steinblöcke |
| **Eisenerz, Steinkohle, Granit, Bleierz** | Spitzhacke | Tier 4 (Bronze) | Roherz / Granitblöcke *(Stein/Kupfer prallen ab!)* |
| **Marmor, Silbererz, Golderz, Schwefel, Alaun** | Spitzhacke | Tier 5 (Eisen) | Hochwertiges Roherz / Marmorblöcke |
| **Obsidian, tiefe Edelstein-Adern** | Spitzhacke | Tier 6 (Stahl) | Roh-Obsidian / Roh-Edelsteine |
| **Wild & Nutztiere** (Fleisch, Haut, Knochen) | Messer | Tier 2 (Flint/Stein) | Je höher das Messer-Tier, desto heiler das Leder & mehr Fleisch |
| **Boss-Beute** (Drachenschuppen, Löwenfell, Fenris) | Messer | Tier 5–6 (Eisen/Stahl/Obsidian) | Billige Messer zerstören die Schuppen/Felle beim Häuten! |
| **Getreide, Kartoffeln, Flachs, Heilkräuter** | Sichel / Grabgabel | Tier 2 (Flint/Kupfer) | Ernte + Saatgut (ohne Werkzeug halber Ertrag) |

---

## 3. Das Hitze- & Brennstoff-System

| Hitze-Stufe | Temperatur-Bereich | Benötigte Station | Erlaubte Brennstoffe | Wofür nötig? | Nebenprodukt |
|---|---|---|---|---|---|
| **Stufe 1: Niedrig** | ~200–400 °C | Lagerfeuer, Räucherkammer, Herd | Äste, Totholz, Weichholz, Torf | Fleisch braten, Wasser abkochen, Räuchern, Trocknen, Salben kochen | **Holzasche** |
| **Stufe 2: Mittel** | ~500–900 °C | Lehmofen, Backofen, Brennofen, Teerofen, Destille | Hartholz (Eiche/Esche), Torf, Holzkohle | **Brot backen**, Ton zu Ziegeln brennen, Kalk brennen, **Teer** kochen, **Kupfer & Zinn** schmelzen, **Äther** destillieren | **Holzasche** |
| **Stufe 3: Hoch** | ~1.100–1.350 °C | **Schmelzofen** (mit Blasebalg), **Schmiedeesse**, **Glasofen** | **Holzkohle** *(aus dem Meiler!)*, Steinkohle | **Eisenerz schmelzen**, Bronze gießen, Eisen schmieden, **Quarzsand zu Glas** schmelzen, Blei/Silber/Gold verhütten | Asche & **Schlacke** |
| **Stufe 4: Extrem** | ~1.500+ °C | **Hochofen** *(Mittelalter-Tech!)* | **Steinkohle / Koks** *(mit Doppel-Blasebalg/Wasserrad)* | **Stahl herstellen** (Eisen + Kohlenstoff-Steuerung), Massen-Verhüttung | Schlacke (Straßen-Schotter) |

*(Holzasche ist kein Müll, sondern ein Pflicht-Rohstoff für **Glas**, **Seife** und **Acker-Dünger**.)*

---

## 4. Alle Verarbeitungsketten (Rohstoff → Zwischenprodukt → Halbzeug → Endprodukt)

### 4.1 Metallurgie-Ketten

#### A) Kupfer & Bronze
1. **Abbau:** `Kupfererz` (Spitzhacke Tier 2+) & `Zinnerz` (Spitzhacke Tier 3+) schürfen.
2. **Aufbereiten (optional/Skill):** Roherz am Brecher/Waschtrog reinigen → **Gereinigtes Erz** (höhere Ausbeute).
3. **Schmelzen:** `Kupfererz` + Brennstoff (Stufe 2+) im **Schmelzofen** + **Tontiegel** → **Kupferbarren**. Genauso `Zinnerz` → **Zinnbarren**.
4. **Legieren:** `3× Kupferbarren + 1× Zinnbarren` im Schmelzofen → **Bronzebarren**.
5. **Schmieden (Esse + Amboss + Schmiedehammer + Zange):** Barren erhitzen → **Werkzeugkopf / Klingenrohling / Pfeilspitzen / Nägel / Kupferblech / Kupferrohr**.
6. **Endmontage (Werkbank):**
   * `Bronze-Spitzhackenkopf + Eschen-Stiel + Lederriemen` → **Bronze-Spitzhacke** *(schaltet Eisenerz frei!)*.
   * `Kupferblech + Kupferrohr + Lot (Zinn/Blei)` → **Kupfer-Destille** *(zwingend für Äther!)*.

#### B) Eisen
1. **Brennstoff:** Hartholz im **Kohlenmeiler** unter Luftabschluss verschwelen → **Holzkohle**.
2. **Abbau:** `Eisenerz` mit mindestens **Bronze-Spitzhacke** (oder `Raseneisen` aus dem Sumpf).
3. **Verhütten:** `Eisenerz + Holzkohle` im **Schmelzofen** (Hitze-Stufe 3, Blasebalg) → **Eisenluppe (Roheisen)**.
4. **Ausschmieden:** `Eisenluppe` an der Esse erhitzen + am Amboss hämmern → **Eisenbarren**.
5. **Halbzeuge:** **Eisennägel**, **Eisenplatten**, **Eisendraht** → **Kettenringe**, **Waffen-Rohling**, **Pfeilspitzen**, **Scharniere & Schlösser**.
6. **Härten & Endmontage:** `Waffen-Rohling` erhitzen → im **Öl-/Wasserbecken** abschrecken → am **Schleifstein** schärfen → mit Parierstange, Holzgriff & Lederwicklung zum **fertigen Schwert** montieren.

#### C) Stahl *(Exklusive Mittelalter-Kette)*
1. **Voraussetzung:** Mittelalter-Rang 3 + Beruf Hüttenmeister + gebauter **Hochofen** + **Steinkohle**.
2. **Prozess:** `Eisenbarren + Steinkohle + Kalkstein` im **Hochofen** (Hitze-Stufe 4) → **Stahlbarren**.
3. **Weiterverarbeitung:** **Stahl-Spitzhacke** (baut Obsidian & tiefste Adern ab!), **Stahl-Platten** (Plattenrüstung), **Stahl-Klingen**, **Stahl-Bolzen**, **Stahl-Träger** (Pflicht für den **Prunkbau**).

#### D) Blei, Silber & Gold
* **Blei:** `Bleierz` (Bronze-Hacke+) → Schmelzofen → **Bleibarren** → **Bleirohre** (Rom: Aquädukte & Thermen) oder Schleuderkugeln.
* **Silber & Gold:** `Goldsand` mit **Waschrinne** ODER `Silber-/Golderz` mit **Eisen-Spitzhacke** → Schmelztiegel → **Silber-/Goldbarren** → Münzen (**Denar / Pfennig / Hacksilber**), Schmuck oder **Prunkbau**.

---

### 4.2 Stein-, Ton-, Kalk-, Beton- & Glas-Ketten

#### A) Ziegel & Keramik
1. `Ton` (Schaufel) + Wasser + Sand kneten → **Formbarer Ton**.
2. Auf Töpferscheibe / in Holzform → **Roh-Ziegel / Roh-Krug / Roh-Tiegel** *(trocknen lassen)*.
3. Im **Brennofen** (Hitze-Stufe 2) → **Gebrannte Ziegel**, **Tonkrüge**, **Schmelztiegel**.

#### B) Mörtel & Römischer Beton *(Exklusive Rom-Kette)*
1. `Kalkstein` im **Kalkbrennofen** (Hitze-Stufe 2) → **Branntkalk** + Wasser → **Löschkalk**.
2. `Löschkalk + Sand` → **Kalkmörtel**.
3. **Römischer Beton:** `Löschkalk + Sand + Vulkanasche + Wasser + Schotter` → **Römischer Beton** *(härtet unter Wasser aus, Pflicht für Häfen, Aquädukte & Prunkbau!)*.

#### C) Glas & Phiolen *(Pflicht für Äther & Fenster)*
1. `Quarzsand` + `Holzasche` + `Kalk` + `Alaun/Borax` → **Glasgemenge**.
2. Im **Glasofen** (Hitze-Stufe 3, Holzkohle) → **Flüssiges Rohglas**.
3. Mit **Glasmacherpfeife / Form** → **Glasphiolen** (+ Korken für Äther/Tränke), **Glaskolben**, **Fensterscheiben**, **Glaslinsen** (Fernrohr/Kompass).

---

### 4.3 Holz-, Teer- & Schiffbau-Ketten

#### A) Vom Baum zum Bauteil
1. **Fällen** (passendes Axt-Tier) → **Roher Baumstamm** *(+ Äste, Rinde, Harz)*.
2. **Entrinden** → **Entrindeter Stamm** *(+ Eichenrinde für Gerber / Birkenrinde für Teer)*.
3. **Sägebock (Säge benötigt!):** → **Holzbalken**, **Holzbretter**, **Schindeln**.
4. **Hobelbank (Zimmerer):** **Klinkerplanken** (Wikinger), **Holzfässer** (Bretter + Eisenreifen), Werkzeugstiele, Pfeil-/Speerschäfte, Bogenrohlinge.

#### B) Holzteer *(Exklusive Wikinger-Kette)*
1. `Baumharz` + `Birkenrinde` + `Kiefernholz-Späne` im **Teerofen** (Hitze-Stufe 2, luftdicht) → **Flüssiger Holzteer** *(in Tonkrug/Fass auffangen)*.
2. **Verwendung:** **Langschiff**, **Hafenanlage**, **Pechnasen**, **Prunkbau**, Holzschutz.

---

### 4.4 Ackerbau-, Küchen-, Brau- & Äther-Ketten

#### A) Vom Feld zum Brot *(Harte Rang-Sperre!)*
1. Boden mit `Feldhacke/Pflug` bearbeiten (+ `Kompost/Mist`) → `Saatgut` säen → bewässern → mit `Sichel` ernten → **Getreidegarben**.
2. **Dreschen:** `Garben` → **Korn** + **Stroh**.
3. **Mahlen (Hand-/Windmühle):** `Korn` → **Mehl**.
4. **Teig ansetzen *(erst ab Rang 2!)*:** `Mehl + Wasser + Hefe + Salz` → **Brotteig**.
5. **Backofen (Hitze-Stufe 2):** → **Fertiges Brot** *(jetzt für alle essbar, auch Rang-1-Neulinge!)*.

#### B) Die komplette Äther- & Brandpfeil-Kette
1. **Bauer:** Baut `Kartoffeln` & `Flachs` an.
2. **Weber:** `Flachs` rösten → spinnen → weben → **Leinenstoff**.
3. **Glasmacher & Feinschmied:** Liefern **Glasphiolen** (+ Korken) und **Kupfer-Destille**.
4. **Alchemist (Maische):** `Kartoffeln + Wasser + Hefe` im **Gärfass** → **Kartoffel-Maische**.
5. **Alchemist (1. Destillation):** `Maische` in der **Kupfer-Destille** (Hitze-Stufe 2) → **Hochprozentiger Roh-Alkohol**.
6. **Alchemist (Äther-Veredelung):** `Roh-Alkohol + Schwefel/Kräuter` erneut destillieren & abfüllen → **Reiner Äther** *(sehr selten auch als Zufallsfund in der Welt!)*.
7. **Schmied & Zimmerer:** `Eisenbarren` → **Pfeilspitze** + `Holz` → **Pfeilschaft** + `Feder` → **Einfacher Pfeil**.
8. **End-Kombination:**
   * `Einfacher Pfeil + Leinenstoff + Reiner Äther` → **Brandpfeil**
   * `Tonkrug + Reiner Äther + Schwefel + Baumharz + Leinen-Lunte` → **Äther-Brandbombe**
   * `Metallgehäuse + Fensterglas + Reiner Äther` → **Äther-Laterne**

#### C) Wein, Bier & Met
* **Wein (Rom):** `Weintrauben` → Weinpresse → `Most` → Gärfass (+ Hefe) → **Wein**.
* **Bier (Mittelalter):** `Gerste` → `Malz` → Braukessel (+ Wasser + Hopfen) → `Würze` → Gärfass (+ Hefe) → **Bier**.
* **Met (Wikinger):** `Honig + Wasser` (+ Beeren/Kräuter) → Gärfass (+ Hefe) → **Met**.

---

### 4.5 Jagd-, Leder-, Pelz- & Boss-Ketten
1. **Zerlegen (passendes Messer-Tier!):** `Tier` → Rohes Fleisch, Rohhaut, Knochen, Sehnen, Fett/Walspeck, Horn/Elfenbein.
2. **Haltbarmachung:** Braten (schnell verderblich) | **Räucherkammer** (Räucherfisch/-fleisch) | **Pökeln** mit Steinsalz im Fass (im **Keller** 3× haltbarer).
3. **Gerben:** `Rohhaut` → **Kalk-Bottich** → `Blöße` → **Gerbbottich** (Eichenrinde/Alaun) → **Gegerbtes Leder** → in heißem Wachs/Öl/Tran → **Gehärtetes Leder**.
4. **Boss-Rüstung (Beispiel Drachenschuppen-Panzer):** `Lindwurm-Schuppen` (Stahl-/Obsidian-Messer!) + `Gehärtetes Leder` + `Stahl-Nieten` + `Polsterwams` → **Drachenschuppen-Panzer**.

---

## 5. Werkstätten & Stationen (Ausbau-Leiter)

* **Stufe 0 (Mobil / Inventar):** Lagerfeuer, primitive Stein-/Holzwerkzeuge, Fackel, Seil flechten.
* **Stufe 1 (Frühes Lager):** Einfache Werkbank, Sägebock, Hackklotz, Trockengestell, Handmühle, Lehm-Backofen, Schlachtbank.
* **Stufe 2 (Handwerker-Dorf):** Stein-Schmelzofen (mit Blasebalg), Schmiedeesse + Amboss + Schleifstein, Kohlenmeiler, Brennofen (Ziegel/Ton), Kalkbrennofen, Gerbbottich, Spinnrad & Webstuhl, Weinpresse / Braukessel / Gärfass, Teerofen, Räucherkammer.
* **Stufe 3 (Stadt & Meister-Werkstatt):** **Hochofen** (Stahl), **Glasofen**, **Kupfer-Destille & Alchemietisch**, Feinmechanik-Bank, Steinmetz-Tisch & Kran, **Windmühle**, **Werft/Helling**, Gewölbekeller.
* **Stufe 4 (Imperium / Endgame):** Belagerungs-Werkstatt, Münzpresse, Aquädukt & Therme, Hafenanlage, **Prunkbau-Baustelle**.