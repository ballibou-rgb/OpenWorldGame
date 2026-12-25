# Zugang: Keys, Konten, Sperren, Verkauf

Entwurf vom 26.12., mit dem Nutzer noch **nicht** abgestimmt und noch nicht gebaut. Offene Fragen stehen unten.

## Heute
Der Client denkt sich einen Schlüssel selbst aus und schickt ihn unverschlüsselt an den Spielserver. Der nimmt jeden, der richtig aussieht.
Das ist nur zum Testen im eigenen Netz geeignet.

## Grundsätze
1. **Der Game-Key geht nie an einen Spielserver.** Sonst könnte jeder Betreiber oder Mithörer Keys sammeln.
2. **Gekauft wird ein Key, gespielt wird mit einem Konto.** Der Key wird einmal eingelöst. Geht der Rechner kaputt, ist das Spiel nicht weg.
3. **Der Client entscheidet nichts.** Er lässt sich verändern, jede Prüfung passiert auf einem Server.
4. **Keys stehen nirgends im Klartext.** Gespeichert wird nur ein Prüfwert mit geheimem Zusatz, dazu die letzten vier Zeichen zur Anzeige.
5. **So wenig persönliche Daten wie möglich.** Spielserver bekommen nur eine Kontonummer, nie E-Mail oder Key.

## Bausteine
| Baustein | Aufgabe |
|---|---|
| **Shop** (eigene Webseite) | Verkauf, Zahlung, Rechnung. Meldet bezahlte und erstattete Käufe an den Kontodienst |
| **Kontodienst** (neu) | Keys erzeugen, einlösen, Konten, globale Sperren, Eintrittskarten. Einziger Ort mit Key-Daten |
| **Client** | Anmelden, Key einlösen, Eintrittskarte holen |
| **Spielserver** | Eintrittskarte prüfen lassen, eigene Sperrliste, Admins |

## Ablauf beim Betreten eines Servers
1. Der Spieler meldet sich einmal an. Der Client merkt sich nur ein Gerätekennzeichen, das man auf der Webseite widerrufen kann.
2. Beim Klick auf einen Server holt der Client über HTTPS eine **Eintrittskarte** beim Kontodienst: 60 Sekunden gültig, nur einmal
   benutzbar, nur für diesen Server.
3. Der Spielserver legt die Karte dem Kontodienst vor und bekommt Kontonummer, Status und einen zufälligen Sitzungsschlüssel.
4. Client und Server verschlüsseln damit die Verbindung (in Unreal eingebaut, AES-GCM). Der Sitzungsschlüssel läuft nie über die Spielverbindung.
5. Der Server prüft seine eigene Sperrliste und lässt den Spieler zur Charakterwahl.
6. Alle paar Minuten fragt der Server nach, ob jemand inzwischen gesperrt wurde, und trennt ihn dann mit Begründung.

Ein Konto kann nur einmal gleichzeitig spielen. Meldet es sich woanders an, wird die alte Verbindung getrennt.

## Zustände
| Key | Bedeutung |
|---|---|
| frei | erzeugt, noch nicht eingelöst |
| eingelöst | gehört zu genau einem Konto |
| zurückgezogen | Geld erstattet oder zurückgebucht, das Konto verliert den Zugang |
| gesperrt | gestohlen oder missbraucht |

| Konto | Bedeutung |
|---|---|
| ohne Spiel | angemeldet, aber kein Key eingelöst |
| aktiv | darf spielen |
| gesperrt bis ... | befristet, mit Grund |
| dauerhaft gesperrt | mit Grund und Einspruch per E-Mail |

**Zwei Arten von Sperren:** Global sperren nur wir (Betrug, Cheats). Auf seinem eigenen Server sperrt jeder Betreiber selbst, das gilt nur dort.
Jede Sperre hat Grund, Zeitpunkt, Ende und wer sie verhängt hat.

## Meldungen an den Spieler
Kein Konto, Key falsch, Key schon benutzt, Spiel nicht gekauft, gesperrt bis (mit Grund), auf diesem Server gesperrt, Server voll,
Spielversion veraltet, Anmeldung gerade nicht erreichbar.

## Wenn der Kontodienst ausfällt
Wer schon spielt, spielt weiter. Neu herein darf, wer in den letzten Tagen auf diesem Server geprüft wurde. Unbekannte müssen warten.

## Schutz gegen Missbrauch
- Key mit 100 Bit Zufall und Prüfzeichen, z. B. `OWG-7K3QM-...`, ohne verwechselbare Zeichen. Raten ist damit aussichtslos.
- Begrenzte Versuche je Konto und Adresse, Protokoll aller Änderungen an Keys und Sperren.
- Verwaltung nur mit zweitem Faktor, tägliche Sicherung der Datenbank an einen anderen Ort.
- Grenze: Wer den Client verändert und einen eigenen Server baut, kann ohne Key spielen. Das lässt sich nie ganz verhindern. Offizielle Server
  und alle, die in der Serverliste stehen, bleiben geschützt.

## Reihenfolge
1. **Admins und Sperren auf dem Spielserver:** rauswerfen, sperren, entsperren, Protokoll. Braucht noch keinen Kontodienst.
2. **Kontodienst:** Datenbank, Keys erzeugen und einlösen, Konten, globale Sperren, Verwaltung.
3. **Client und Spielserver anbinden:** Anmeldefenster, Eintrittskarten, Verschlüsselung.
4. **Geschlossener Test** mit verschenkten Keys.
5. **Shop:** Zahlung, automatische Key-Mail, Erstattung zieht den Key zurück.
6. **Steam** als zweiter Weg: Dort ersetzt der Kauf auf Steam den Key, danach gilt dasselbe Konto.

## Vor dem Verkauf rechtlich klären
Impressum, Datenschutz, AGB, Umsatzsteuer für digitale Ware im Ausland, Widerrufsrecht samt Zustimmung im Bestellablauf und Widerrufsfunktion.
Ein Verkaufsdienst, der selbst als Verkäufer auftritt (Merchant of Record), kann Zahlung und Umsatzsteuer übernehmen. Das prüft am Ende ein Anwalt
oder Steuerberater, nicht Claude.

## Offene Fragen
1. Dürfen Spieler eigene Server betreiben oder gibt es nur unsere?
2. Konto mit E-Mail oder nur der nackte Key?
3. Wo soll der Kontodienst laufen?
4. Verkauf selbst abwickeln oder über einen Verkaufsdienst?
5. Bleibt der Quellcode öffentlich? Das Repo ist es zurzeit.
