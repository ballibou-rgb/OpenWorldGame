#include "OWGBiomeMap.h"

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"

FVector OWGBiomeMap::GetTileCenter(int32 TileX, int32 TileY)
{
	return FVector((TileX - (TilesX - 1) * 0.5) * TileSize, (TileY - (TilesY - 1) * 0.5) * TileSize, 0.0);
}

FName OWGBiomeMap::GetBiomeAt(const FVector& Location)
{
	const int32 TileX = FMath::FloorToInt32(Location.X / TileSize + TilesX * 0.5);
	const int32 TileY = FMath::FloorToInt32(Location.Y / TileSize + TilesY * 0.5);

	FName Result = TEXT("Ocean");
	UOWGDataSubsystem::Get().Biomes->ForeachRow<FOWGBiomeRow>(TEXT("GetBiomeAt"),
		[&](const FName& Biome, const FOWGBiomeRow& Row)
	{
		if (Row.TileX == TileX && Row.TileY == TileY)
		{
			Result = Biome;
		}
	});
	return Result;
}

const FOWGBiomeRow* OWGBiomeMap::FindBiome(FName Biome)
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGBiomeRow>(Data.Biomes, Biome);
}
