#include "OWGBiomeMap.h"

#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGLand.h"
#include "OWGWeather.h"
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
	TArray<OWGLand::FShape> Shapes;
	for (const FName Tile : GTiles)
	{
		const FOWGBiomeRow* Row = FindBiome(Tile);
		OWGLand::FShape& Shape = Shapes.AddDefaulted_GetRef();
		Shape.Base = Row->Height;
		Shape.Relief = Row->Relief;
	}
	OWGLand::Generate(OWGWeather::MakeSeed(WorldCode), Shapes, TilesX, TilesY, TileSize);
	++GRevision;
}

FVector OWGBiomeMap::Wrap(const FVector& Location)
{
	auto Into = [](double Value, double Half) { return Value - FMath::FloorToDouble((Value + Half) / (Half * 2.0)) * Half * 2.0; };
	return FVector(Into(Location.X, HalfWidth), Into(Location.Y, HalfHeight), Location.Z);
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
	// Leicht verbogen, sonst waeren alle Grenzen schnurgerade
	const FVector Bent = OWGLand::Bend(Location);
	const double GridX = Bent.X / TileSize + TilesX * 0.5;
	const double GridY = Bent.Y / TileSize + TilesY * 0.5;
	auto GetTile = [](int32 X, int32 Y) { return X >= 0 && X < TilesX && Y >= 0 && Y < TilesY ? GetBiomeOfTile(Y * TilesX + X) : FName(OutsideBiome); };
	const FName Biome = GetTile(FMath::FloorToInt32(GridX), FMath::FloorToInt32(GridY));

	// An der Kueste reicht das Land bis in die Wasserkachel hinein. Dort gilt das Biom des Landes nebenan.
	constexpr double DryHeight = 50.0;
	const FOWGBiomeRow* Row = FindBiome(Biome);
	if (!Row || !Row->bOpenWater || OWGLand::GetHeight(Location.X, Location.Y) < DryHeight)
	{
		return Biome;
	}
	FName Nearest = Biome;
	double NearestDistance = TNumericLimits<double>::Max();
	for (int32 Index = 0; Index < 9; ++Index)
	{
		const int32 X = FMath::FloorToInt32(GridX) + Index % 3 - 1;
		const int32 Y = FMath::FloorToInt32(GridY) + Index / 3 - 1;
		const double Distance = FVector(X + 0.5 - GridX, Y + 0.5 - GridY, 0.0).Size();
		const FName Other = GetTile(X, Y);
		const FOWGBiomeRow* OtherRow = FindBiome(Other);
		if (Distance < NearestDistance && OtherRow && !OtherRow->bOpenWater)
		{
			Nearest = Other;
			NearestDistance = Distance;
		}
	}
	return Nearest;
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
