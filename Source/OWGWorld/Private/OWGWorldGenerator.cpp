#include "OWGWorldGenerator.h"

#include "Misc/Guid.h"
#include "OWGDataRows.h"

FOWGWorldRandom::FOWGWorldRandom(const FString& Text)
{
	// FNV-1a
	State = 14695981039346656037ull;
	for (const TCHAR Char : Text)
	{
		State = (State ^ uint64(uint32(Char))) * 1099511628211ull;
	}
}

int32 FOWGWorldRandom::Next(int32 Limit)
{
	// SplitMix64
	State += 0x9E3779B97F4A7C15ull;
	uint64 Value = State;
	Value = (Value ^ (Value >> 30)) * 0xBF58476D1CE4E5B9ull;
	Value = (Value ^ (Value >> 27)) * 0x94D049BB133111EBull;
	Value ^= Value >> 31;
	return int32((Value >> 33) % uint64(Limit));
}

FString OWGWorldGenerator::MakeCode()
{
	// Ohne 0/O und 1/I, damit man den Code gut vorlesen kann
	const TCHAR Alphabet[] = TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");
	FOWGWorldRandom Random(FGuid::NewGuid().ToString());
	FString Code;
	for (int32 Index = 0; Index < 8; ++Index)
	{
		if (Index == 4)
		{
			Code.AppendChar(TEXT('-'));
		}
		Code.AppendChar(Alphabet[Random.Next(32)]);
	}
	return Code;
}

FString OWGWorldGenerator::NormalizeCode(const FString& Code)
{
	return Code.TrimStartAndEnd().ToUpper();
}

bool OWGWorldGenerator::IsValidCode(const FString& Code)
{
	if (Code.Len() < 3 || Code.Len() > 32)
	{
		return false;
	}
	for (const TCHAR Char : Code)
	{
		if (!((Char >= TEXT('A') && Char <= TEXT('Z')) || (Char >= TEXT('0') && Char <= TEXT('9')) || Char == TEXT('-')))
		{
			return false;
		}
	}
	return true;
}

TArray<FName> OWGWorldGenerator::GenerateTiles(const FString& Code, const TArray<FOWGBiomeSpec>& Biomes, int32 Width, int32 Height)
{
	struct FCenter
	{
		FName Biome;
		int32 X = 0;
		int32 Y = 0;
	};

	FOWGWorldRandom Random(Code);
	FName Border;
	FName River;
	FName RiverSource;
	TArray<FOWGBiomeSpec> Regions;
	for (const FOWGBiomeSpec& Biome : Biomes)
	{
		switch (Biome.Layout)
		{
		case EOWGBiomeLayout::Border: Border = Biome.Name; break;
		case EOWGBiomeLayout::River: River = Biome.Name; break;
		default:
			// Kaeltestes zuerst, bei Gleichstand in der Reihenfolge der Tabelle
			int32 Place = 0;
			while (Place < Regions.Num() && Regions[Place].Temperature <= Biome.Temperature)
			{
				++Place;
			}
			Regions.Insert(Biome, Place);
			if (Biome.Layout == EOWGBiomeLayout::RiverSource)
			{
				RiverSource = Biome.Name;
			}
		}
	}

	TArray<FName> Tiles;
	Tiles.Init(Border, Width * Height);
	auto TileAt = [Width](int32 X, int32 Y) { return Y * Width + X; };
	auto IsLand = [&](int32 X, int32 Y) { return X >= 1 && X <= Width - 2 && Y >= 1 && Y <= Height - 2; };
	auto IsShore = [&](int32 X, int32 Y) { return X == 1 || X == Width - 2 || Y == 1 || Y == Height - 2; };

	// 1. Jedes Biom bekommt einen Mittelpunkt: in der Hoehe nach Temperatur, seitlich zufaellig, mit Abstand zu den anderen.
	//    In grossen Welten kommt jedes Biom mehrmals vor, die Gebiete bleiben aehnlich gross.
	constexpr int32 LandPerRound = 160;
	const int32 Rounds = FMath::Max(1, (Width - 2) * (Height - 2) / LandPerRound);
	TArray<FCenter> Centers;
	for (int32 Step = 0; Step < Regions.Num() * Rounds; ++Step)
	{
		const int32 Rank = Step % Regions.Num();
		const bool bCoast = Regions[Rank].Layout == EOWGBiomeLayout::Coast;
		// Die Welt ist rund: Pole im Norden und Sueden, in der Mitte der Aequator. Abwechselnd auf beide Haelften verteilt.
		const int32 FromPole = (Rank * ((Height - 3) / 2) + Regions.Num() / 2) / FMath::Max(1, Regions.Num() - 1);
		const int32 ClimateY = (Rank + Step / Regions.Num()) % 2 == 0 ? 1 + FromPole : Height - 2 - FromPole;
		FCenter Best;
		int32 BestScore = -1;
		auto Consider = [&](int32 X, int32 Y)
		{
			if (!IsLand(X, Y) || (bCoast && !IsShore(X, Y)))
			{
				return;
			}
			int32 Nearest = Width * Width + Height * Height;
			for (const FCenter& Other : Centers)
			{
				Nearest = FMath::Min(Nearest, (Other.X - X) * (Other.X - X) + (Other.Y - Y) * (Other.Y - Y));
			}
			if (Nearest > BestScore)
			{
				BestScore = Nearest;
				Best.X = X;
				Best.Y = Y;
			}
		};
		for (int32 Attempt = 0; Attempt < 10; ++Attempt)
		{
			const int32 X = bCoast ? (Random.Next(2) == 0 ? 1 : Width - 2) : 1 + Random.Next(Width - 2);
			Consider(X, ClimateY + Random.Next(Height / 4) - Height / 8);
		}
		if (BestScore <= 0)
		{
			// Alle Versuche lagen auf besetzten Feldern: den besten freien Platz ueberhaupt nehmen.
			for (int32 Tile = 0; Tile < Tiles.Num(); ++Tile)
			{
				Consider(Tile % Width, Tile / Width);
			}
		}
		Best.Biome = Regions[Rank].Name;
		Centers.Add(Best);
	}

	// 2. Jede Landkachel gehoert zum naechsten Mittelpunkt. Der Zufall franst die Grenzen aus,
	//    die doppelte Hoehe zieht die Biome wie Klimazonen in die Breite.
	for (int32 Y = 1; Y <= Height - 2; ++Y)
	{
		for (int32 X = 1; X <= Width - 2; ++X)
		{
			int32 BestDistance = MAX_int32;
			for (const FCenter& Center : Centers)
			{
				const bool bIsCenter = Center.X == X && Center.Y == Y;
				const int32 Distance = bIsCenter ? -1
					: (Center.X - X) * (Center.X - X) + 2 * (Center.Y - Y) * (Center.Y - Y) + Random.Next(3);
				if (Distance < BestDistance)
				{
					BestDistance = Distance;
					Tiles[TileAt(X, Y)] = Center.Biome;
				}
			}
		}
	}

	// 3. Der Fluss: guenstigster Weg von der Quelle zum weiter entfernten Ufer. Zufaellige Kosten lassen ihn schlaengeln.
	for (const FCenter& Source : Centers)
	{
		if (Source.Biome != RiverSource || River.IsNone())
		{
			continue;
		}
		const int32 MouthX = Source.X * 2 < Width ? Width - 1 : 0;
		const int32 Unreached = MAX_int32;
		TArray<int32> Cost;
		TArray<int32> Reached;
		TArray<int32> Previous;
		TArray<bool> Done;
		for (int32 Tile = 0; Tile < Tiles.Num(); ++Tile)
		{
			Cost.Add(1 + Random.Next(6));
			Reached.Add(Unreached);
			Previous.Add(INDEX_NONE);
			Done.Add(false);
		}
		Reached[TileAt(Source.X, Source.Y)] = 0;
		int32 Mouth = INDEX_NONE;
		while (Mouth == INDEX_NONE)
		{
			int32 Current = INDEX_NONE;
			for (int32 Tile = 0; Tile < Tiles.Num(); ++Tile)
			{
				if (!Done[Tile] && Reached[Tile] != Unreached && (Current == INDEX_NONE || Reached[Tile] < Reached[Current]))
				{
					Current = Tile;
				}
			}
			if (Current == INDEX_NONE)
			{
				break;
			}
			Done[Current] = true;
			const int32 X = Current % Width;
			const int32 Y = Current / Width;
			if (X == MouthX)
			{
				Mouth = Current;
				break;
			}

			const int32 StepX[] = { 1, -1, 0, 0 };
			const int32 StepY[] = { 0, 0, 1, -1 };
			for (int32 Step = 0; Step < 4; ++Step)
			{
				const int32 NextX = X + StepX[Step];
				const int32 NextY = Y + StepY[Step];
				// Mittelpunkte bleiben frei, damit kein Biom im Fluss verschwindet.
				const bool bBlocked = Centers.ContainsByPredicate(
					[&](const FCenter& Center) { return Center.X == NextX && Center.Y == NextY; });
				if ((!IsLand(NextX, NextY) && !(NextX == MouthX && NextY >= 1 && NextY <= Height - 2)) || bBlocked)
				{
					continue;
				}
				const int32 Next = TileAt(NextX, NextY);
				if (Reached[Current] + Cost[Next] < Reached[Next])
				{
					Reached[Next] = Reached[Current] + Cost[Next];
					Previous[Next] = Current;
				}
			}
		}
		for (int32 Tile = Mouth; Tile != INDEX_NONE; Tile = Previous[Tile])
		{
			if (Previous[Tile] != INDEX_NONE && Tile != Mouth)
			{
				Tiles[Tile] = River;
			}
		}
	}

	// 4. Zu kleine Biome wachsen auf Kosten grosser Nachbarn, damit ueberall Platz zum Siedeln ist.
	constexpr int32 MinTiles = 3;
	auto CountTiles = [&](FName Biome)
	{
		int32 Count = 0;
		for (const FName Tile : Tiles)
		{
			Count += Tile == Biome ? 1 : 0;
		}
		return Count;
	};
	for (const FCenter& Center : Centers)
	{
		while (CountTiles(Center.Biome) < MinTiles)
		{
			int32 BestTile = INDEX_NONE;
			int32 BestCount = MinTiles;
			// Ist das Biom ganz eingeschlossen, bekommt es das naechste freie Stueck in der Umgebung.
			int32 NearestTile = INDEX_NONE;
			int32 NearestDistance = MAX_int32;
			for (int32 Tile = 0; Tile < Tiles.Num(); ++Tile)
			{
				const int32 X = Tile % Width;
				const int32 Y = Tile / Width;
				const bool bTaken = !IsLand(X, Y) || Tiles[Tile] == River || Tiles[Tile] == Center.Biome
					|| Centers.ContainsByPredicate([&](const FCenter& Other) { return Other.X == X && Other.Y == Y; });
				if (bTaken)
				{
					continue;
				}
				const bool bTouches = Tiles[Tile - 1] == Center.Biome || Tiles[Tile + 1] == Center.Biome
					|| Tiles[Tile - Width] == Center.Biome || Tiles[Tile + Width] == Center.Biome;
				const int32 OwnerCount = CountTiles(Tiles[Tile]);
				if (bTouches && OwnerCount > BestCount)
				{
					BestCount = OwnerCount;
					BestTile = Tile;
				}
				const int32 Distance = (Center.X - X) * (Center.X - X) + (Center.Y - Y) * (Center.Y - Y);
				if (OwnerCount > MinTiles && Distance < NearestDistance)
				{
					NearestDistance = Distance;
					NearestTile = Tile;
				}
			}
			BestTile = BestTile == INDEX_NONE ? NearestTile : BestTile;
			if (BestTile == INDEX_NONE)
			{
				break;
			}
			Tiles[BestTile] = Center.Biome;
		}
	}
	return Tiles;
}
