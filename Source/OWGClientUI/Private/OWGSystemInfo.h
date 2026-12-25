#pragma once

#include "CoreMinimal.h"

/** Angaben zum Rechner des Spielers. Sie bleiben im Client und werden nie verschickt. */
namespace OWGSystemInfo
{
	/** Grafikkarte, unter Linux mit Treiberversion */
	FString GetGraphicsCard();
	/** Hinweis zu einem alten Treiber, sonst leer */
	FString GetDriverHint();
}
