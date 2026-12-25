#pragma once

#include "CoreMinimal.h"

struct FOWGBiomeRow;

/**
 * Welches Biom liegt wo? Ein Kachelraster, das OWGWorldGenerator aus dem Weltcode erzeugt.
 * Server und Client rechnen es jeweils selbst aus, uebertragen wird nur der Code.
 */
namespace OWGBiomeMap
{
	constexpr int32 TilesX = 12;
	constexpr int32 TilesY = 12;
	constexpr int32 TileCount = TilesX * TilesY;
	constexpr double TileSize = 20000.0; // 200 m

	/** Vor allen anderen Funktionen aufrufen, beim Client sobald der Code vom Server da ist. */
	OWGWORLD_API void Generate(const FString& WorldCode);
	/** Steigt mit jeder neuen Karte, damit die Darstellung weiss, wann sie sich aendern muss. */
	OWGWORLD_API int32 GetRevision();

	OWGWORLD_API FVector GetTileCenter(int32 Tile);
	OWGWORLD_API FName GetBiomeOfTile(int32 Tile);
	OWGWORLD_API TArray<int32> GetTilesOf(FName Biome);
	/** Ausserhalb der Karte und vor Generate: Meer */
	OWGWORLD_API FName GetBiomeAt(const FVector& Location);
	OWGWORLD_API const FOWGBiomeRow* FindBiome(FName Biome);
}
