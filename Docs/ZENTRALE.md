# Verwaltung, Systemserver, Spielserver

| | Was es ist | Wo |
|---|---|---|
| **Verwaltung** (im Code: Zentrale) | entscheidet alles: Keys, Konten, Sperren, wer wo läuft, `servers.json` | `https://konto.uiengine.eu` |
| **Systemserver** | ein Rechner mit unserem Dienst. Erstellt, startet, stoppt, sichert und löscht Spielserver, aber nur auf Weisung der Verwaltung | z. B. `datanet` |
| **Spielserver** | eine Welt, von uns angelegt oder gemietet | auf einem Systemserver |

**Systemserver starten** (vom Nutzer so festgelegt, 26.12.):
1. In der Verwaltung anlegen: Name, IP oder Adresse, Ports, Höchstzahl der Spielserver. Heraus kommt ein Key, der nur einmal zu sehen ist.
2. Auf dem Rechner `Control/systemserver-einrichten.sh ORDNER`. Er fragt nach dem Key und damit die Verwaltung um Erlaubnis.
3. Bei Ja übernimmt er seine Spielserver, bei Nein rührt er nichts an. **Der Key wird nirgends gespeichert**, nach jedem Neustart des Dienstes oder
   Rechners ist er wieder nötig: `Control/owgctl key`. Schon laufende Spielserver laufen in der Zwischenzeit weiter.
4. Derselbe Key läuft nie auf zwei Rechnern zugleich. Beim Umzug auf einen anderen Rechner den Ordner mit `welten/` mitnehmen, sonst startet der
   Systemserver die betroffenen Spielserver nicht, statt unbemerkt leere Welten anzulegen.

**Spielserver anlegen** geht nur in der Verwaltung. Sie nimmt den laufenden Systemserver mit Platz und dem meisten freien RAM, von Hand lässt sich
auch einer vorgeben. Den genauen Port meldet der Systemserver.

**Entwickler-Code:** `zentrale.py devcode an` lässt 123123 immer als zweiten Faktor gelten, das Passwort bleibt nötig. Ausschalten in der
Verwaltung oder mit `devcode aus`. **Vor dem Verkauf ausschalten**, der Code steht im öffentlichen Repo.

Weiter unten heißt der Systemserver noch "Agent".

**Stand 26.12.:** Zentrale und Agent sind geschrieben und bestehen `Control/test.py` mit einem nachgemachten Spielserver. Anbindung von Spielserver
und Client ist geschrieben, aber noch nie mit der Engine gebaut. Die Zentrale läuft seit dem 26.12. auf dem
Webserver unter `https://konto.uiengine.eu` hinter Apache, die Anmeldung an der Verwaltung klappt. Der Agent lief noch auf keinem echten Rechner.
Es fehlen: Verschlüsselung der Spielverbindung, die Zahlung auf der Webseite, mehrere Welten je Server.

| Datei in `Control/` | Zweck |
|---|---|
| `zentrale.py`, `zentrale_kern.py`, `zentrale_web.py` | die Zentrale, reines Python ohne Zusatzpakete |
| `zentrale_seite.py`, `web/` | öffentliche Webseite, gemeinsamer Stil, Bilder und Schriften |
| `systemserver.py`, `owgctl` | Systemserver und seine Bedienung vor Ort |
| `systemserver-einrichten.sh`, `zentrale-einrichten.sh` | Einrichtung |
| `test.py` | prüft alles zusammen, etwa eine Minute, vor jeder Änderung ausführen |

## Webseite
Vom Nutzer so festgelegt (26.12.): Verwaltung aufgeräumt, aber im Spielstil. Webseite mit Startseite, Epochen, Bildern, Serverliste mit
Spielerzahl, Neuigkeiten, Kaufen und Konto. Die Domain muss sich später leicht wechseln lassen.

- Sie läuft im selben Dienst: `/` ist die Webseite, `/konto` das Konto, `/verwaltung` die Verwaltung. Kein JavaScript, keine fremden Dienste, keine
  Cookies für Besucher.
- **Anfangs versteckt.** Freigeben geht in der Verwaltung unter **Webseite**, aber erst wenn Impressum und Datenschutz eingetragen sind.
  Verwalter sehen vorher eine Vorschau.
- Name des Spiels, Texte, Preis, Shop-Adresse und Neuigkeiten stehen ebenfalls dort. Bilder kommen in den Ordner `bilder/` neben der Datenbank.
- **Andere Domain:** Alle Verweise sind ohne Domain geschrieben. Nötig sind nur der Eintrag im Webserver mit Zertifikat und im Spiel
  `ServerListUrl` und `AccountServiceUrl` in `OWGBuildSettings.h`, danach den Client neu bauen. Die alten Adressen noch lange weiterlaufen lassen,
  sonst findet ein alter Client nichts mehr.

## Entwicklermodus
Ohne Zentrale lässt sich alles testen. Es wird dann **kein Key geprüft, jeder kommt herein**.

| | Entwicklermodus | Mit Zentrale |
|---|---|---|
| Client | Start mit `./spielstart.sh -OWGDev`, oder `AccountServiceUrl` in `OWGBuildSettings.h` leeren | normaler Start |
| Server | `Scripts/run-server.sh` von Hand, oder Systemserver mit `ohne` eingerichtet | Systemserver mit Key |

Das Serverprogramm verweigert den Start, wenn weder das eine noch das andere festgelegt ist. Ein Client im Entwicklermodus kommt nie auf einen
Server mit Key-Prüfung.

## Key beim ersten Start
1. Das Spiel fragt nach dem Key. Die Zentrale legt damit ein Konto an, das Spiel merkt sich nur ein widerrufbares Kennzeichen, nie den Key.
2. Danach prüft es bei jedem Start still im Hintergrund. **Gültig:** weiter. **Ungültig oder gesperrt:** Hinweis, dann bleibt nur "Spiel beenden".
   **Kein Internet:** keine Prüfung, weiter zum Menü. Spielen geht trotzdem nur, wo ein Server die Prüfung bestätigt.
3. Auf der Kontoseite lässt sich eine E-Mail-Adresse hinterlegen. Ab dann zählt das Passwort, ein weitergegebener Key öffnet das Konto nicht mehr.

## Serverliste
Die Zentrale schreibt `servers.json` selbst. Server mit Agent stehen von allein darin, andere trägt man in der Verwaltung unter **Serverliste** ein,
ändert, versteckt oder entfernt sie. Eine vorhandene Datei übernimmt `sudo Control/zentrale-einrichten.sh DOMAIN PFAD/servers.json`: Danach zeigt der
alte Pfad auf `/var/lib/owg-serverliste/servers.json`, das Original liegt daneben als `servers.json.alt`. **Die Datei nicht mehr von Hand ändern**, die
Zentrale überschreibt sie. Läuft unter Adresse und Port eines Eintrags ein Server mit Agent, zeigt die Liste nur diesen.

## Schnittstelle für Webseite und Zahlung
Alle Aufrufe: `POST` mit JSON und `Authorization: Bearer <shop_kennzeichen aus /etc/owg/zentrale.json>`. **Nur vom Server der Webseite aufrufen, nie aus
dem Browser**, und erst nach der bestätigten Meldung des Zahlungsanbieters. Dieselbe `order` darf beliebig oft kommen, sie wirkt nur einmal.

| Aufruf | Felder | Antwort |
|---|---|---|
| `/v1/shop/key` | `order`, `email` (dann geht der Key auch per Mail raus) | `key` |
| `/v1/shop/refund` | `order` | Key ungültig, der Spieler fliegt sofort |
| `/v1/shop/server` | `order`, `email` oder `account`, `name`, `days`, `settings` | Zustand; Server startet von selbst, Adresse geht per Mail raus |
| `/v1/shop/server/status` | `order` | `state`, `ready`, `address`, `paidUntil` |
| `/v1/shop/server/renew` | `order`, `payment` (Nummer der neuen Zahlung), `days` | neues `paidUntil` |
| `/v1/shop/server/cancel` | `order` | Server aus und gesperrt, Spielstand bleibt |

```bash
curl https://konto.example.com/v1/shop/server -H "Authorization: Bearer $SHOP" \
  -d '{"order":"M-1001","email":"kunde@example.com","name":"Midgard","days":30,"settings":{"maxPlayers":16,"pvp":"War"}}'
```

Ist kein Platz, kommt Status 400 mit `error`. Dann muss die Webseite die Zahlung erstatten. Läuft die Miete ab, sperrt die Zentrale den Server von selbst.

## Aufbau
```text
Webseite, Shop ──┐
                 ▼
Client ──────► ZENTRALE ◄────── AGENT auf jedem Rechner ──► Spielserver 1, 2, 3 ...
(anmelden,     Konten, Keys,    (systemd-Dienst)            (je ein systemd-Dienst)
 Serverliste)  Sperren, Server
```

| Teil | Kennt | Macht |
|---|---|---|
| **Zentrale** | alle Konten, Keys, Sperren, Server, wer gerade spielt | entscheidet, verteilt, schreibt `servers.json` |
| **Agent** | nur die Server auf seinem Rechner | erstellt, startet, stoppt, sperrt, sichert, meldet |
| **Spielserver** | nur seine eigene Welt | spricht nur mit dem Agent auf demselben Rechner, hat selbst keine Zugangsdaten zur Zentrale |

Der Agent baut die Verbindung zur Zentrale auf, nie umgekehrt. So braucht kein Rechner einen offenen Steuer-Port, und es klappt auch hinter
einem Heimanschluss.

## Befehle
| Befehl | Was passiert |
|---|---|
| erstellen | freien Port suchen, Einstellungen und Welt anlegen, starten, melden |
| starten, stoppen, neu starten | mit Vorwarnung an die Spieler, vorher speichern |
| sperren, freigeben | Server geht aus und lässt sich vom Mieter nicht starten, verschwindet aus der Liste |
| Regeln ändern | neue Werte speichern, Neustart nur wenn nötig |
| sichern, zurückspielen | Kopie der Welt, regelmäßig und vor jedem Update |
| aktualisieren | neue Spielversion, alle Server nacheinander |
| löschen | erst nach einer Frist, vorher letzte Sicherung |

Die Zentrale merkt sich, wie es **sein soll** ("Server 12 soll laufen"), der Agent stellt das immer wieder her. War die Verbindung weg oder
startet der Rechner neu, holt er alles nach. Kein Befehl geht verloren, und keiner wird doppelt ausgeführt.

**Auf dem Rechner selbst** zeigt `owgctl liste` den Stand, dazu gibt es dort Sicherungen. Anlegen und steuern geht nur in der Verwaltung.

## Port
- Bereich je Rechner einstellbar, Vorschlag 7777 bis 7876. Der Agent nimmt den ersten, der weder vergeben noch gerade belegt ist.
- Ein Server behält seinen Port dauerhaft. Ist er beim Start von etwas anderem belegt, bekommt er einen neuen, und die Liste ändert sich mit.
- Router und Firewall brauchen den Bereich einmal freigegeben.
- Vor dem Erstellen prüft der Agent RAM und Platz und lehnt ab, wenn es nicht reicht. Jeder Server bekommt eine feste RAM-Grenze.

## Was gemeldet wird
- **Sofort:** erstellt, gestartet, bereit, gestoppt, abgestürzt (mit letzter Fehlermeldung), Spieler kommt oder geht, Sperre, Moderation.
- **Alle 30 Sekunden:** Lebenszeichen mit Spielerzahl, Rechenleistung, RAM und Version.
- Bleibt das Lebenszeichen 90 Sekunden aus, gilt der Server als nicht erreichbar.
- Ohne Verbindung sammelt der Agent alles und reicht es später nach.

## Serverliste
Die Zentrale schreibt `servers.json` bei jeder Änderung neu, höchstens alle paar Sekunden. Die Datei wird fertig geschrieben und dann ausgetauscht,
niemand lädt je eine halbe. Neu darin: `players`, `status` und `version`. Gestoppte, gesperrte und private Server stehen nicht drin.

## Eine Verbindung pro Key
1. Ein Key gehört zu genau einem Konto, jedes Konto hat höchstens **eine** Sitzung. Das stellt die Datenbank der Zentrale sicher, nicht nur der Code.
2. Beim Betreten fragt der Spielserver über den Agent. Die Zentrale trägt die Sitzung ein: Konto, Server, Zeit.
3. Kommt dasselbe Konto ein zweites Mal, **gilt die neue Anmeldung** und die alte wird getrennt, egal auf welchem Server. Würde stattdessen die
   neue abgelehnt, wäre man nach einem Absturz minutenlang ausgesperrt.
4. Sitzungen laufen nach 90 Sekunden ohne Lebenszeichen ab. So bleibt nach einem Stromausfall niemand hängen.
5. Wer ein Konto ständig hin und her wechselt, fällt auf. Das ist ein Zeichen für einen weitergegebenen Key.

## Sperren verteilen
| | Gilt | Weg |
|---|---|---|
| Auszeit oder Sperre durch den **Betreiber** | **immer überall**, sofort | Zentrale an alle Agents, der Spieler fliegt innerhalb weniger Sekunden |
| Auszeit oder Sperre durch Inhaber, Admin oder Mod | **nur auf diesem Server** | bleibt dort, wird der Zentrale nur gemeldet |

Vom Nutzer so festgelegt (26.12.). Es zählt, wer sperrt, nicht auf welchem Server. Eine Sperre des Betreibers kann kein Mieter, Admin oder Mod
aufheben. Verwarnen, stummschalten und rauswerfen gilt auch beim Betreiber nur auf dem Server, auf dem er gerade ist (Vorschlag).
**Bis es die Zentrale gibt**, wirkt auch eine Sperre des Betreibers nur auf dem einen Server.

## Wenn etwas ausfällt
- **Zentrale weg:** Alle Server laufen weiter, wer spielt, spielt weiter. Neu herein darf nur, wer in den letzten 3 Tagen auf genau diesem Server
  war. Dafür bekommt der Client bei jedem Betreten einen unterschriebenen Notpass.
- **Agent weg:** Die Spielserver laufen weiter, weil sie eigene systemd-Dienste sind. systemd startet den Agent neu.
- **Spielserver abgestürzt:** automatischer Neustart. Nach mehreren Abstürzen kurz hintereinander bleibt er aus und wird gemeldet.

## Sicherheit
- Jeder Systemserver hat einen eigenen Key, den die Verwaltung einzeln sperren oder ersetzen kann. Sein Zugang gilt nur für einen Lauf. Alles läuft über HTTPS.
- Der Agent kennt nur die Befehle oben, es gibt keinen Weg, beliebige Programme zu starten. Namen und Werte prüft er selbst noch einmal.
- Er läuft als eigener Benutzer und darf nur Dienste namens `owg-server@...` steuern.
- Verwaltung der Zentrale nur mit zweitem Faktor, jede Aktion steht im Protokoll.

## Offene Fragen
1. Dürfen Mieter mehrere Welten auf einem Server haben, zwischen denen sie wechseln?
