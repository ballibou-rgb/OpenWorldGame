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
	int32 GSideTiles = OWGBiomeMap::MinSide;
	const TCHAR* const OutsideBiome = TEXT("Ocean");
}

int32 OWGBiomeMap::ComputeSide(int32 Players)
{
	// Jeder Spieler bekommt gleich viel Land, dazu ringsum eine Kachel Meer.
	const double Land = FMath::Max(1, Players) * double(OWGSettings::Get(TEXT("WorldTilesPerPlayer")));
	const int32 Side = FMath::CeilToInt32(FMath::Sqrt(Land)) + 2;
	return FMath::Clamp(Side + Side % 2, MinSide, MaxSide);
}

int32 OWGBiomeMap::GetSide()
{
	return GSideTiles;
}

int32 OWGBiomeMap::GetTileCount()
{
	return GSideTiles * GSideTiles;
}

double OWGBiomeMap::GetHalfSize()
{
	return GSideTiles * TileSize * 0.5;
}

double OWGBiomeMap::GetMapCellSize()
{
	return GSideTiles * TileSize / MapSide;
}

void OWGBiomeMap::Generate(const FString& WorldCode, int32 Side)
{
	GSideTiles = FMath::Clamp(Side + Side % 2, MinSide, MaxSide);
	TArray<FOWGBiomeSpec> Biomes;
	UOWGDataSubsystem::Get().Biomes->ForeachRow<FOWGBiomeRow>(TEXT("Generate"), [&](const FName& Name, const FOWGBiomeRow& Row)
	{
		FOWGBiomeSpec& Spec = Biomes.AddDefaulted_GetRef();
		Spec.Name = Name;
		Spec.Temperature = Row.Temperature;
		Spec.Layout = Row.Layout;
	});
	GTiles = OWGWorldGenerator::GenerateTiles(WorldCode, Biomes, GSideTiles, GSideTiles);
	TArray<OWGLand::FShape> Shapes;
	for (const FName Tile : GTiles)
	{
		const FOWGBiomeRow* Row = FindBiome(Tile);
		OWGLand::FShape& Shape = Shapes.AddDefaulted_GetRef();
		Shape.Base = Row->Height;
		Shape.Relief = Row->Relief;
	}
	OWGLand::Generate(OWGWeather::MakeSeed(WorldCode), Shapes, GSideTiles, GSideTiles, TileSize);
	++GRevision;
}

FVector OWGBiomeMap::Wrap(const FVector& Location, bool* bOutTurned)
{
	const double Half = GetHalfSize();
	FVector Result = Location;
	const bool bTurned = FMath::Abs(Result.Y) > Half;
	if (bTurned)
	{
		Result.Y = (Result.Y > 0.0 ? Half : -Half) * 2.0 - Result.Y;
		Result.X += Half;
	}
	Result.X -= FMath::FloorToDouble((Result.X + Half) / (Half * 2.0)) * Half * 2.0;
	if (bOutTurned)
	{
		*bOutTurned = bTurned;
	}
	return Result;
}

int32 OWGBiomeMap::GetRevision()
{
	return GRevision;
}

FVector OWGBiomeMap::GetTileCenter(int32 Tile)
{
	return FVector((Tile % GSideTiles - (GSideTiles - 1) * 0.5) * TileSize, (Tile / GSideTiles - (GSideTiles - 1) * 0.5) * TileSize, 0.0);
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
	const double GridX = Bent.X / TileSize + GSideTiles * 0.5;
	const double GridY = Bent.Y / TileSize + GSideTiles * 0.5;
	auto GetTile = [](int32 X, int32 Y) { return X >= 0 && X < GSideTiles && Y >= 0 && Y < GSideTiles ? GetBiomeOfTile(Y * GSideTiles + X) : FName(OutsideBiome); };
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
	return FVector((Cell % MapSide - Middle) * GetMapCellSize(), (Cell / MapSide - Middle) * GetMapCellSize(), 0.0);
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
	// In grossen Welten sind die Felder groesser. Das eigene soll trotzdem immer aufgehen.
	const double Reach = FMath::Max(Radius, GetMapCellSize() * 0.75);
	for (int32 Cell = 0; Cell < MapSide * MapSide; ++Cell)
	{
		if (!IsExplored(Explored, Cell) && FVector::Dist2D(GetMapCellCenter(Cell), Location) < Reach)
		{
			Explored[Cell / 8] |= uint8(1 << (Cell % 8));
			bNew = true;
		}
	}
	return bNew;
}
