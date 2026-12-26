#pragma once

#include "CoreMinimal.h"
#include "OWGTypes.h"
#include "Templates/Function.h"

/**
 * Grabbares Gelaende. Die Welt besteht aus Wuerfeln zu 8 m. Einen Wuerfel gibt es erst, wenn dort jemand graebt,
 * davor zeigt der Boden die Hoehen aus OWGLand. Der Zustand folgt allein aus den Grabungen in ihrer Reihenfolge.
 * Rechnet nur mit Zahlen, ohne Welt und Physik, und ist deshalb unabhaengig vom Rest testbar.
 */
namespace OWGTerrain
{
	constexpr double Voxel = 50.0;
	constexpr int32 Cells = 16;
	constexpr double ChunkSize = Voxel * Cells;
	/** Ein Rand aus Nachbarpunkten, damit die Beleuchtung an den Nahtstellen stimmt */
	constexpr int32 Points = Cells + 3;
	/** Die Wasseroberflaeche Z = 0 liegt in der Hoehe des Wuerfels 0 und mitten zwischen zwei Gitterpunkten. */
	constexpr double BottomOfChunkZero = -575.0;

	OWGWORLD_API FVector GetOrigin(const FIntVector& Chunk);
	OWGWORLD_API FIntVector GetChunkAt(const FVector& Location);
	OWGWORLD_API int32 GetId(const FIntVector& Chunk);
	/** Unterster und oberster Wuerfel, durch die in dieser Spalte die unberuehrte Oberflaeche laeuft */
	OWGWORLD_API FIntPoint GetSurfaceRange(int32 ChunkX, int32 ChunkY);
	OWGWORLD_API bool HasSurface(const FIntVector& Chunk);
	/** Alle Wuerfel, die eine Grabung veraendert */
	OWGWORLD_API TArray<FIntVector> GetTouched(const FOWGDig& Dig);

	/**
	 * Haelt die Decke ueber Start? Ja unter freiem Himmel und wenn durch die Luft im Tunnel hoechstens MaxDistance
	 * bis zum Freien oder bis zu einer Stuetze liegen. IsSolid muss auch ausserhalb umgegrabener Wuerfel antworten.
	 */
	OWGWORLD_API bool IsRoofSafe(const FVector& Start, double MaxDistance, const TArray<FVector>& Supports, TFunctionRef<bool(const FVector&)> IsSolid);

	enum class ELayer : uint8
	{
		Grass,
		Earth,
		Rock,
		Count
	};

	struct FMesh
	{
		TArray<FVector> Vertices; // relativ zum Ursprung des Wuerfels
		TArray<FVector> Normals;
		TArray<int32> Triangles;
	};

	/** Dichte an jedem Gitterpunkt: ueber 0 = fest, darunter Luft, bei 0 verlaeuft die Oberflaeche */
	struct OWGWORLD_API FField
	{
		explicit FField(const FIntVector& Chunk = FIntVector(0, 0, 0));

		/** Kubikmeter Material, die dazukaemen (Fuellen) oder wegfielen (Graben, negativ) */
		double Measure(const FOWGDig& Dig) const;
		void Apply(const FOWGDig& Dig);
		bool IsSolid(const FVector& Location) const;
		/** Liegt irgendwo in diesem Wuerfel Luft knapp unter der Wasseroberflaeche? Nur sinnvoll fuer Wuerfel in Hoehe 0 */
		bool IsOpenBelowWater() const;
		/** RockDepth: ab dieser Tiefe in cm wird aus Erde Gestein */
		void BuildMesh(double RockDepth, FMesh (&Out)[int32(ELayer::Count)]) const;

	private:
		double GetNew(const FOWGDig& Dig, int32 X, int32 Y, int32 Z) const;
		FVector GetPoint(int32 X, int32 Y, int32 Z) const;
		static int32 GetIndex(int32 X, int32 Y, int32 Z) { return (Z * Points + Y) * Points + X; }

		FVector Origin;
		TArray<float> Density;
	};
}
