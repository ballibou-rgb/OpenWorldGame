# Serverliste

Der Client lädt beim Start eine JSON-Datei mit allen Servern und zeigt sie im Verbindungsmenü.
Vorlage: `Web/serverliste/servers.json`

## Adresse der Liste
Standard ist `https://serverliste.uiengine.eu/servers.json`. Ändern:

| Wo | Wie |
|---|---|
| für alle Spieler, vor dem Bauen | `Config/DefaultGame.ini`, Abschnitt `[/Script/OWGClientUI.OWGClientConfig]`, `ServerListUrl=` |
| für einen einzelnen Start | Startparameter `-OWGServerListUrl=https://…` |

Ist die Liste nicht erreichbar, kann man eine Adresse weiterhin von Hand eingeben.

## Felder je Server
| Feld | Pflicht | Bedeutung |
|---|---|---|
| `name` | ja | Anzeigename |
| `address` | ja | IPv4-Adresse oder Rechnername, ohne `http://` und ohne Port |
| `port` | ja | UDP-Port des Spielservers, meist 7777 |
| `description` | nein | kurzer Text |
| `mode` | nein | `Always` gesetzlos, `War` Kriegserklärung, `Off` friedlich |
| `warDelayMinutes` | nein | Vorlaufzeit bei `War` |
| `epochs` | nein | `Mixed` oder eine Epoche: `Roman`, `Medieval`, `Norse` |
| `maxPlayers`, `resourceMultiplier`, `region` | nein | nur Anzeige |

Die Angaben sind nur Beschreibung. Es gilt immer, was am Server selbst eingestellt ist.
Unbekannte Felder ignoriert der Client, neue lassen sich also jederzeit ergänzen.

## Veröffentlichen
1. Prüfen: `python3 Scripts/validate-serverlist.py Web/serverliste/servers.json`
2. Die Datei als `servers.json` ins Hauptverzeichnis der Webseite legen. Es genügt ein einfacher Webspace mit HTTPS.
3. Online prüfen: `python3 Scripts/validate-serverlist.py https://serverliste.uiengine.eu/servers.json`

Die Liste ist öffentlich lesbar. Keine Passwörter oder Schlüssel hineinschreiben.

## Noch offen
Spielerzahl und Online-Status sind nicht enthalten, weil die Datei von Hand gepflegt wird. Dafür müssten sich die Server
später selbst bei einem kleinen Dienst melden, der diese Datei erzeugt. Am Client ändert sich dann nichts.
