#pragma once

#include "CoreMinimal.h"

enum class EOWGBiomeLayout : uint8;

/**
 * Zufallszahlen nur aus ganzen Zahlen. Derselbe Text ergibt auf jedem Rechner dieselbe Folge,
 * was bei Kommazahlen zwischen Windows und Linux nicht sicher waere.
 */
struct OWGWORLD_API FOWGWorldRandom
{
	explicit FOWGWorldRandom(const FString& Text);
	/** 0 bis Limit - 1 */
	int32 Next(int32 Limit);

private:
	uint64 State;
};

/** Ein Biom, wie es der Generator braucht */
struct FOWGBiomeSpec
{
	FName Name;
	float Temperature = 0.f;
	EOWGBiomeLayout Layout;
};

namespace OWGWorldGenerator
{
	/** Neuer zufaelliger Weltcode, z. B. K7QM-4XWT */
	OWGWORLD_API FString MakeCode();
	/** Grossbuchstaben, ohne Leerzeichen am Rand */
	OWGWORLD_API FString NormalizeCode(const FString& Code);
	/** 3 bis 32 Zeichen aus A-Z, 0-9 und Bindestrich, also auch eigene Woerter wie MIDGARD */
	OWGWORLD_API bool IsValidCode(const FString& Code);

	/**
	 * Verteilt die Biome auf Width x Height Kacheln, zeilenweise von Nord nach Sued. Kalt an beiden Polen, heiss in der Mitte.
	 * Derselbe Code und dieselben Biome ergeben immer dieselbe Karte. Jedes Biom kommt mindestens einmal vor.
	 */
	OWGWORLD_API TArray<FName> GenerateTiles(const FString& Code, const TArray<FOWGBiomeSpec>& Biomes, int32 Width, int32 Height);
}
