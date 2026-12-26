#pragma once

#include "CoreMinimal.h"

/**
 * ==========================================================================
 *  HIER ANPASSEN - VOR DEM BAUEN
 *
 *  Diese Werte werden fest in Client und Server eingebaut. Spieler koennen
 *  sie nicht aendern. Nach einer Aenderung beide neu bauen.
 *
 *  Texte stehen immer in TEXT("..."), Zahlen ohne Anfuehrungszeichen.
 *  Zahlen zum Spiel (Hunger, Wachstum, Tiere ...) stehen in Content/OWG/Data,
 *  Uebersicht: Docs/EINSTELLUNGEN.md
 *  Regeln einzelner Server (PvP, Spielerzahl, Epochen ...) gehoeren nicht
 *  hierher, die stellt man beim Start ein: Deploy/example.env
 * ==========================================================================
 */
namespace OWGBuildSettings
{
	// ---------------------------------------------------------------- Client

	/** Steht gross ueber den Startmenues. */
	inline constexpr const TCHAR* GameTitle = TEXT("OpenWorldGame");

	/** Adresse der Serverliste, siehe Docs/SERVERLISTE.md. Leer = keine Liste. */
	inline constexpr const TCHAR* ServerListUrl = TEXT("https://serverliste.uiengine.eu/servers.json");

	/**
	 * Adresse der Zentrale, z. B. TEXT("https://konto.example.com"), siehe Docs/ZENTRALE.md. Ohne Schraegstrich am Ende.
	 * Leer = Entwicklermodus: Das Spiel fragt nach keinem Key und kommt nur auf Server, die selbst im Entwicklermodus laufen.
	 * Mit eingebauter Adresse geht dasselbe weiterhin mit dem Startparameter -OWGDev.
	 */
	inline constexpr const TCHAR* AccountServiceUrl = TEXT("https://konto.uiengine.eu");

	/** Steht im Feld "Oder Adresse eingeben" schon drin. */
	inline constexpr const TCHAR* DefaultServerAddress = TEXT("127.0.0.1:7777");

	/** Aeltere NVIDIA-Treiber bekommen unter "Infos" einen Hinweis. 580 ist der letzte fuer Karten bis zur GTX 10xx. */
	inline constexpr int32 OldestNvidiaDriver = 580;

	// ---------------------------------------------------------------- Server

	/** So viele Charaktere darf ein Schluessel auf einem Server haben. */
	inline constexpr int32 MaxCharactersPerAccount = 8;

	/** Zusaetzliche Verbindungen, damit Betreiber, Inhaber, Admins und Mods auch auf einen vollen Server kommen. */
	inline constexpr int32 StaffSlots = 4;
}
