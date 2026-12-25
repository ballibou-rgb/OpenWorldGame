# Projekt-Status

**Aktuell:** Code für Phase 1 und 2 ist geschrieben, aber noch nie kompiliert oder gestartet.

## Phasen
1. **Fundament:** Engine, Projekt, Server-Target; Server startet headless
2. **Verbindung:** zwei Clients sehen sich und bewegen sich synchron
3. **Charakterwahl:** Epoche, Geschlecht, verstreute Spawns
4. **Interaktion:** Baum fällen, repliziertes Inventar
5. **Persistenz:** SQLite, Neustart ohne Datenverlust, mehrere Instanzen

## Bausteine
- [x] Projekt mit Game-, Client-, Server- und Editor-Target (Code)
- [x] Server-Konfiguration: Epochen-Modus, Spielerzahl, Port (Code)
- [x] Figur, Kamera, synchrone Bewegung, Testboden (Code)
- [ ] Erster Build und Test mit Server und zwei Clients
- [ ] Phase 3: Epochen- und Geschlechtswahl

## Entscheidungen
- Engine: UE 5.8, Tag `5.8.4-release`, eingefroren bis zum Ende des Vertical Slice
- Modul- und Klassenpräfix: `OWG`

## Offen
- Rechner zum Bauen: Der WebServer (3,8 GB RAM) reicht dafür nicht, nur zum Betrieb des Prototyps
- PvP-Regeln, Ressourcen-Multiplikator, Tag/Nacht und Jahreszeiten kommen in die Server-Konfiguration, sobald es die Systeme gibt
