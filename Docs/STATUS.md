# Projekt-Status

**Aktuell:** Phase 1 (Fundament), Baustein 1: Engine auf dem Linux-Buildserver bauen

## Phasen
1. **Fundament:** Engine, Projekt, Server-Target; Server startet headless
2. **Verbindung:** zwei Clients sehen sich und bewegen sich synchron
3. **Charakterwahl:** Epoche, Geschlecht, verstreute Spawns
4. **Interaktion:** Baum fällen, repliziertes Inventar
5. **Persistenz:** SQLite, Neustart ohne Datenverlust, mehrere Instanzen

## Bausteine in Phase 1
- [ ] 1. Engine-Source-Build (`Scripts/engine.sh`): Skript da, Build auf dem Server steht aus
- [ ] 2. UE5-Projekt mit Game-, Client-, Server- und Editor-Target
- [ ] 3. Testkarte cooken, Linux-Server packen und headless starten

## Entscheidungen
- Engine: UE 5.8, Tag `5.8.4-release`, eingefroren bis zum Ende des Vertical Slice
- Modul- und Klassenpräfix: `OWG`

## Offen
- Daten des Buildservers (Distribution, RAM, Speicher)
- Windows-Rechner für den Windows-Client (ab Phase 2)
