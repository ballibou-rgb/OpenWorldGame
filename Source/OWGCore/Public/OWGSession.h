#pragma once

#include "CoreMinimal.h"

/** Nur Client: Eintrittskarte fuer den Server, zu dem gerade verbunden wird. Steht hier, weil sie den Kartenwechsel ueberleben muss. */
namespace OWGSession
{
	OWGCORE_API FString& Ticket();
}
