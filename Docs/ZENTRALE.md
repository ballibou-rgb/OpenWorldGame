# Zentrale und automatische Server

Vom Nutzer gewünscht (26.12.), noch **nicht** gebaut. Gehört zu `KEYS.md`: Die Zentrale ist der dort beschriebene Kontodienst und
verwaltet zusätzlich alle Server.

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

**Von Hand** geht dasselbe auf dem Rechner mit `owgctl`, z. B. `owgctl erstellen --name Midgard --plaetze 16` und `owgctl liste`.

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
- **Zentrale weg:** Alle Server laufen weiter, wer spielt, spielt weiter. Neu herein darf nur, wer dort vor kurzem geprüft wurde.
- **Agent weg:** Die Spielserver laufen weiter, weil sie eigene systemd-Dienste sind. systemd startet den Agent neu.
- **Spielserver abgestürzt:** automatischer Neustart. Nach mehreren Abstürzen kurz hintereinander bleibt er aus und wird gemeldet.

## Sicherheit
- Jeder Rechner hat ein eigenes Zugangskennzeichen, das die Zentrale einzeln sperren kann. Alles läuft über HTTPS.
- Der Agent kennt nur die Befehle oben, es gibt keinen Weg, beliebige Programme zu starten. Namen und Werte prüft er selbst noch einmal.
- Er läuft als eigener Benutzer und darf nur Dienste namens `owg-server@...` steuern.
- Verwaltung der Zentrale nur mit zweitem Faktor, jede Aktion steht im Protokoll.

## Reihenfolge
1. **Agent und `owgctl`** auf einem Rechner: erstellen, starten, stoppen, sperren, löschen, Port-Suche. Läuft auch ohne Zentrale.
2. **Zentrale**, erster Teil: Rechner anmelden, Befehle, Meldungen, `servers.json`.
3. **Spielserver meldet** Bereitschaft, Spieler und Moderation an den Agent.
4. **Zentrale**, zweiter Teil: Konten, Keys, Sitzungen, globale Sperren. Client bekommt ein Anmeldefenster.
5. **Webseite:** Verwaltung für uns, danach für Mieter, zuletzt Shop und Vermietung.

## Offene Fragen
1. Wo läuft die Zentrale? Sie braucht einen Rechner mit dauerhaft laufendem Dienst und HTTPS, einfacher Webspace reicht nicht.
2. Zweite Anmeldung mit demselben Konto: alte trennen (Vorschlag) oder neue ablehnen?
3. Dürfen Mieter mehrere Welten auf einem Server haben, zwischen denen sie wechseln?
