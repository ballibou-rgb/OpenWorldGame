#pragma once

#include "CoreMinimal.h"

/** Ein Eintrag der Serverliste. Address und Port sind geprueft, alles andere ist nur Anzeigetext. */
struct FOWGServerInfo
{
	FString Name;
	FString Description;
	FString Address;
	int32 Port = 0;
	/** Fertig formatiert: Modus, Epochen, Spielerzahl, Region */
	FString Details;
};

namespace OWGServerList
{
	/** Die Liste kommt aus dem Netz: Ungueltige Eintraege werden uebersprungen. false, wenn es gar keine Serverliste ist. */
	bool Parse(const FString& Json, TArray<FOWGServerInfo>& Out);
	/** Nur Rechnername oder IPv4, damit niemand ueber die Liste andere Verbindungsoptionen einschleusen kann */
	bool IsValidAddress(const FString& Address);
}
