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

	constexpr double HalfWidth = TilesX * TileSize * 0.5;
	constexpr double HalfHeight = TilesY * TileSize * 0.5;

	/** Die Welt ist rund: Wer ueber den Rand geht, kommt gegenueber wieder herein. Liefert denselben Ort innerhalb der Karte. */
	OWGWORLD_API FVector Wrap(const FVector& Location);

	/** Aufdecken der Spielerkarte: 48 x 48 Felder zu 50 m */
	constexpr int32 MapSide = 48;
	constexpr double MapCellSize = TilesX * TileSize / MapSide;

	/** Mitte eines Kartenfelds */
	OWGWORLD_API FVector GetMapCellCenter(int32 Cell);
	OWGWORLD_API bool IsExplored(const TArray<uint8>& Explored, int32 Cell);
	/** Deckt alles im Umkreis auf. true, wenn etwas Neues dabei war. */
	OWGWORLD_API bool Explore(TArray<uint8>& Explored, const FVector& Location, double Radius);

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
