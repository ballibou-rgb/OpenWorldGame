# Offene Themen

## Besprochen, fehlt noch
- Geräusche für Schlag und fallenden Baum (Client)
- Skelett und Laufanimation für Tiere und Menschen, Modelle für die eigene Figur, für Waffen in der Hand (bisher einfache Platzhalter) und Boote, Fototexturen in gegrabenen Löchern (Client)
- Fehlende Baummodelle: Palme, Birke, Zypresse (Client)
- Animationen und Geräusche für Kampf, Begleiter und Graben (Client)
- Händler als NPC, vielleicht später
- Einstellungen: Tasten umbelegen, Sprache, getrennte Lautstärken an echten Ton anschließen (Client)
- Windows-Client: `Scripts/build-client.bat` ist noch nie gelaufen, braucht einen Windows-Rechner mit Engine (Client)
- Steam: Entwicklerkonto und App anlegen, Linux- und Windows-Client per SteamPipe hochladen, Anmeldung über Steam prüfen
- Tauchen, Bergseen, Strömung (Landschaft und Meer sind da, siehe `ENTSCHEIDUNGEN.md`)
- Zugang mit Key und Konto, Sperren, Verschlüsselung und Verkauf, vor jedem öffentlichen Server: Entwurf in `KEYS.md`
- Serverliste mit Online-Status und Spielerzahl
- Rechte innerhalb einer Gruppe
- Selbst gebaute Schiffe, zweiter Teil: Gewicht, Segel, Anker, um die Welt fahren, siehe `ENTSCHEIDUNGEN.md`
- Rüstung sichtbar an der Figur, siehe `FIGUR.md`
- Bauteile: Bodenluke, Giebel, Dachfirst
- Stufenweises Licht: Talg-/Wachskerzen, Laternen, Feuerschalen (bisher Fackel, Tranlampe, Feuer)
- Wasserbau: Holzrinne, Wasserrad, Schöpfrad, Damm
- Fließendes Wasser, Regen in Löchern, überflutete Keller, sichtbarer Regen, Schnee und Flammen, siehe `ENTSCHEIDUNGEN.md`
- Ton und Musik
- Reste aus dem Feinschliff: `Spielsystem/STAND.md`, Abschnitt "Fehlt noch"
- Chat: Spieler stummschalten und melden, vor jedem öffentlichen Server
- Admin-Befehle im Spiel und Admin-Rechte (eine Nachricht an alle geht schon mit `Scripts/nachricht.sh`), automatische Sicherungen

## Muss besprochen werden
**Zuerst, weil vieles davon abhängt**
1. Wasser: Wie schnell füllt Regen ein Loch, wie wird man es wieder los (Eimer, Abfluss, Pumpe)?

**Danach**
3. Tiere: Altern und Sterben? Mammut zähmbar?
4. Pflanzen: Liste durchgehen, Saatgut getrennt von der Frucht, Schädlinge, Wetterschäden?
5. Verderb: Wert je Gegenstand durchgehen
7. Wissen: Wie lernt man Rezepte fremder Epochen? Bisher lehrt ein Spieler sie sofort und kostenlos.
8. Gruppen: Größe, Ränge, wer darf Krieg erklären?
9. Fallen und Belagerung: Werte und Kosten je Stück

**Vor der Veröffentlichung**
11. Name des Spiels, Preis, Verkauf der Keys, Impressum und Datenschutz
12. Weltgröße und Spielerzahl je Server endgültig festlegen, danach die Weltcodes einfrieren
