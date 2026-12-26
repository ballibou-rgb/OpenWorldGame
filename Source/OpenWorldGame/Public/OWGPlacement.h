#pragma once

#include "CoreMinimal.h"

class AOWGCharacter;
class AOWGShip;
struct FOWGBuildableRow;

/**
 * Platzieren von Bauteilen. Der Client zielt und rastet ein (Aim) und schickt nur das Ergebnis.
 * Der Server vertraut dem nicht, sondern prueft mit denselben Regeln noch einmal (Check).
 */
struct OPENWORLDGAME_API FOWGPlacement
{
	/** Drehschritte einer vollen Umdrehung, also 22,5 Grad je Schritt */
	static constexpr int32 RotationSteps = 16;

	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	bool bSnapped = false;
	/** Schiff, auf dem gebaut wird, sonst nullptr. Location und Yaw gelten trotzdem fuer die Welt. */
	const AOWGShip* Ship = nullptr;
	/** Leer = hier darf gebaut werden */
	FString Problem;

	/** Nur Client: Platz in Blickrichtung. Mit bSnap rastet das Teil an Kanten und Ecken benachbarter Teile ein. */
	static FOWGPlacement Aim(const AOWGCharacter& Character, const FOWGBuildableRow& Row, uint8 Rotation, bool bSnap);

	/** Was gegen diesen Platz spricht, leer = nichts */
	static FString Check(const AOWGCharacter& Character, const FOWGBuildableRow& Row, const FVector& Location, float Yaw,
		const AOWGShip* Ship = nullptr);

	/** Einrastpunkte eines Teils im eigenen Koordinatensystem: Ecken unten und oben, bei duennen Teilen deren Mittellinie */
	static TArray<FVector> GetSnapPoints(const FOWGBuildableRow& Row);
	/** Hoehe, in der ein Boot an dieser Stelle liegt */
	static double GetFloatHeight(const FOWGBuildableRow& Row, const FVector& Location);
	/** Beruehrt ein Teil an diesem Platz den Boden? */
	static bool IsOnTerrain(const UWorld* World, const FOWGBuildableRow& Row, const FVector& Location, float Yaw);
};
