#include "OWGBiomeMap.h"

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGWorldGenerator.h"

namespace
{
	TArray<FName> GTiles;
	int32 GRevision = 0;
	const TCHAR* const OutsideBiome = TEXT("Ocean");
}

void OWGBiomeMap::Generate(const FString& WorldCode)
{
	TArray<FOWGBiomeSpec> Biomes;
	UOWGDataSubsystem::Get().Biomes->ForeachRow<FOWGBiomeRow>(TEXT("Generate"), [&](const FName& Name, const FOWGBiomeRow& Row)
	{
		FOWGBiomeSpec& Spec = Biomes.AddDefaulted_GetRef();
		Spec.Name = Name;
		Spec.Temperature = Row.Temperature;
		Spec.Layout = Row.Layout;
	});
	GTiles = OWGWorldGenerator::GenerateTiles(WorldCode, Biomes, TilesX, TilesY);
	++GRevision;
}

int32 OWGBiomeMap::GetRevision()
{
	return GRevision;
}

FVector OWGBiomeMap::GetTileCenter(int32 Tile)
{
	return FVector((Tile % TilesX - (TilesX - 1) * 0.5) * TileSize, (Tile / TilesX - (TilesY - 1) * 0.5) * TileSize, 0.0);
}

FName OWGBiomeMap::GetBiomeOfTile(int32 Tile)
{
	return GTiles.IsValidIndex(Tile) ? GTiles[Tile] : FName(OutsideBiome);
}

TArray<int32> OWGBiomeMap::GetTilesOf(FName Biome)
{
	TArray<int32> Result;
	for (int32 Tile = 0; Tile < GTiles.Num(); ++Tile)
	{
		if (GTiles[Tile] == Biome)
		{
			Result.Add(Tile);
		}
	}
	return Result;
}

FName OWGBiomeMap::GetBiomeAt(const FVector& Location)
{
	const int32 TileX = FMath::FloorToInt32(Location.X / TileSize + TilesX * 0.5);
	const int32 TileY = FMath::FloorToInt32(Location.Y / TileSize + TilesY * 0.5);
	const bool bInside = TileX >= 0 && TileX < TilesX && TileY >= 0 && TileY < TilesY;
	return bInside ? GetBiomeOfTile(TileY * TilesX + TileX) : FName(OutsideBiome);
}

const FOWGBiomeRow* OWGBiomeMap::FindBiome(FName Biome)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGBiomeRow>(Data.Biomes, Biome);
}

FVector OWGBiomeMap::GetMapCellCenter(int32 Cell)
{
	constexpr double Middle = (MapSide - 1) * 0.5;
	return FVector((Cell % MapSide - Middle) * MapCellSize, (Cell / MapSide - Middle) * MapCellSize, 0.0);
}

bool OWGBiomeMap::IsExplored(const TArray<uint8>& Explored, int32 Cell)
{
	return Explored.IsValidIndex(Cell / 8) && (Explored[Cell / 8] & (1 << (Cell % 8))) != 0;
}

bool OWGBiomeMap::Explore(TArray<uint8>& Explored, const FVector& Location, double Radius)
{
	if (Explored.Num() != MapSide * MapSide / 8)
	{
		Explored.SetNumZeroed(MapSide * MapSide / 8);
	}
	bool bNew = false;
	for (int32 Cell = 0; Cell < MapSide * MapSide; ++Cell)
	{
		if (!IsExplored(Explored, Cell) && FVector::Dist2D(GetMapCellCenter(Cell), Location) < Radius)
		{
			Explored[Cell / 8] |= uint8(1 << (Cell % 8));
			bNew = true;
		}
	}
	return bNew;
}
