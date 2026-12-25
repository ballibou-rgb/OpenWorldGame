#pragma once

#include "CoreMinimal.h"

struct FOWGBiomeRow;

/**
 * Welches Biom liegt wo? Vorlaeufig ein Kachelraster aus Biomes.json.
 * Die echte World-Partition-Karte ersetzt spaeter nur diese Funktionen.
 */
namespace OWGBiomeMap
{
	constexpr int32 TilesX = 5;
	constexpr int32 TilesY = 4;
	constexpr double TileSize = 40000.0; // 400 m

	OWGWORLD_API FVector GetTileCenter(int32 TileX, int32 TileY);
	/** Felder ohne eigenes Biom sind Meer. */
	OWGWORLD_API FName GetBiomeAt(const FVector& Location);
	OWGWORLD_API const FOWGBiomeRow* FindBiome(FName Biome);
}
