#pragma once

#include "CoreMinimal.h"

class AOWGCharacter;
struct FOWGBuildableRow;

/** Wohin ein Bauteil kaeme und was dagegen spricht. Client (Vorschau) und Server (Entscheidung) rechnen gleich. */
struct OPENWORLDGAME_API FOWGPlacement
{
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	/** Leer = hier darf gebaut werden */
	FString Problem;

	/** Rotation zaehlt Vierteldrehungen. */
	static FOWGPlacement Compute(const AOWGCharacter& Character, const FOWGBuildableRow& Row, uint8 Rotation);
};
