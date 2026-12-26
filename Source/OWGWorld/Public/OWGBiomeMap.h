#pragma once

#include "CoreMinimal.h"

struct FOWGBiomeRow;

/**
 * Welches Biom liegt wo? Ein Kachelraster, das OWGWorldGenerator aus dem Weltcode erzeugt.
 * Server und Client rechnen es jeweils selbst aus, uebertragen wird nur der Code.
 */
namespace OWGBiomeMap
{
	/** Kleinste Welt: Sonst haetten nicht alle Biome Platz. */
	constexpr int32 MinSide = 12;
	/** Groesste Welt: Weiter reichen die gespeicherten Grabungen nicht (6,4 km). */
	constexpr int32 MaxSide = 32;
	constexpr double TileSize = 20000.0; // 200 m


	/** Kacheln je Seite fuer so viele Spieler, immer gerade. Gilt nur beim Erzeugen, danach steht die Groesse im Spielstand. */
	OWGWORLD_API int32 ComputeSide(int32 Players);
	/** Groesse der geladenen Welt */
	OWGWORLD_API int32 GetSide();
	OWGWORLD_API int32 GetTileCount();
	/** Von der Mitte bis zum Rand in cm */
	OWGWORLD_API double GetHalfSize();

	/**
	 * Die Welt ist eine Kugel. Im Osten hinaus geht es im Westen weiter. Wer ueber einen Pol geht, kommt auf der anderen Seite der Welt
	 * wieder vom selben Pol herunter und schaut dann in die Gegenrichtung (bOutTurned). Liefert denselben Ort innerhalb der Karte.
	 */
	OWGWORLD_API FVector Wrap(const FVector& Location, bool* bOutTurned = nullptr);

	/** Aufdecken der Spielerkarte: 48 x 48 Felder, egal wie gross die Welt ist */
	constexpr int32 MapSide = 48;
	OWGWORLD_API double GetMapCellSize();

	/** Mitte eines Kartenfelds */
	OWGWORLD_API FVector GetMapCellCenter(int32 Cell);
	OWGWORLD_API bool IsExplored(const TArray<uint8>& Explored, int32 Cell);
	/** Deckt alles im Umkreis auf. true, wenn etwas Neues dabei war. */
	OWGWORLD_API bool Explore(TArray<uint8>& Explored, const FVector& Location, double Radius);

	/** Vor allen anderen Funktionen aufrufen, beim Client sobald der Code vom Server da ist. */
	OWGWORLD_API void Generate(const FString& WorldCode, int32 Side);
	/** Steigt mit jeder neuen Karte, damit die Darstellung weiss, wann sie sich aendern muss. */
	OWGWORLD_API int32 GetRevision();

	OWGWORLD_API FVector GetTileCenter(int32 Tile);
	OWGWORLD_API FName GetBiomeOfTile(int32 Tile);
	OWGWORLD_API TArray<int32> GetTilesOf(FName Biome);
	/** Ausserhalb der Karte und vor Generate: Meer */
	OWGWORLD_API FName GetBiomeAt(const FVector& Location);
	OWGWORLD_API const FOWGBiomeRow* FindBiome(FName Biome);
}
