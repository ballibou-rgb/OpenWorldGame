#include "OWGTerrain.h"

#include "OWGLand.h"

FVector OWGTerrain::GetOrigin(const FIntVector& Chunk)
{
	return FVector(Chunk.X * ChunkSize, Chunk.Y * ChunkSize, BottomOfChunkZero + Chunk.Z * ChunkSize);
}

FIntVector OWGTerrain::GetChunkAt(const FVector& Location)
{
	return FIntVector(FMath::FloorToInt32(Location.X / ChunkSize), FMath::FloorToInt32(Location.Y / ChunkSize),
		FMath::FloorToInt32((Location.Z - BottomOfChunkZero) / ChunkSize));
}

int32 OWGTerrain::GetId(const FIntVector& Chunk)
{
	return ((Chunk.Z + 64) * 1024 + Chunk.Y + 512) * 1024 + Chunk.X + 512;
}

FIntPoint OWGTerrain::GetSurfaceRange(int32 ChunkX, int32 ChunkY)
{
	constexpr double Margin = 60.0;
	double Min = TNumericLimits<double>::Max();
	double Max = -TNumericLimits<double>::Max();
	const int32 Steps = FMath::RoundToInt32(ChunkSize / OWGLand::Spacing);
	for (int32 Y = 0; Y <= Steps; ++Y)
	{
		for (int32 X = 0; X <= Steps; ++X)
		{
			const double Height = OWGLand::GetHeight(ChunkX * ChunkSize + X * OWGLand::Spacing, ChunkY * ChunkSize + Y * OWGLand::Spacing);
			Min = FMath::Min(Min, Height);
			Max = FMath::Max(Max, Height);
		}
	}
	return FIntPoint(FMath::FloorToInt32((Min - Margin - BottomOfChunkZero) / ChunkSize), FMath::FloorToInt32((Max + Margin - BottomOfChunkZero) / ChunkSize));
}

bool OWGTerrain::HasSurface(const FIntVector& Chunk)
{
	const FIntPoint Range = GetSurfaceRange(Chunk.X, Chunk.Y);
	return Chunk.Z >= Range.X && Chunk.Z <= Range.Y;
}

TArray<FIntVector> OWGTerrain::GetTouched(const FOWGDig& Dig)
{
	// Einschliesslich des Rands, den jeder Wuerfel von seinen Nachbarn kennt
	const double Reach = Dig.GetRadius() + Voxel * 2.0;
	const FVector Extent(Reach, Reach, Reach);
	const FIntVector Min = GetChunkAt(Dig.GetCenter() - Extent);
	const FIntVector Max = GetChunkAt(Dig.GetCenter() + Extent);
	TArray<FIntVector> Touched;
	for (int32 Z = Min.Z; Z <= Max.Z; ++Z)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			for (int32 X = Min.X; X <= Max.X; ++X)
			{
				Touched.Add(FIntVector(X, Y, Z));
			}
		}
	}
	return Touched;
}

bool OWGTerrain::IsRoofSafe(const FVector& Start, double MaxDistance, const TArray<FVector>& Supports, TFunctionRef<bool(const FVector&)> IsSolid)
{
	constexpr double SupportReach = 100.0;
	const int32 Range = FMath::FloorToInt32(MaxDistance / Voxel);
	const int32 Side = Range * 2 + 1;
	auto ToLocation = [&](int32 X, int32 Y, int32 Z) { return Start + FVector((X - Range) * Voxel, (Y - Range) * Voxel, (Z - Range) * Voxel); };
	auto IsOpen = [&](const FVector& Location)
	{
		const double Surface = OWGLand::GetHeight(Location.X, Location.Y);
		for (double Z = Location.Z + Voxel; Z < Surface + Voxel; Z += Voxel)
		{
			if (IsSolid(FVector(Location.X, Location.Y, Z)))
			{
				return false;
			}
		}
		return true;
	};

	// Von Start aus durch die Luft ausbreiten, naechste Felder zuerst
	TArray<uint8> Seen;
	Seen.SetNumZeroed(Side * Side * Side);
	TArray<FIntVector> Queue;
	Queue.Add(FIntVector(Range, Range, Range));
	Seen[(Range * Side + Range) * Side + Range] = 1;
	for (int32 Next = 0; Next < Queue.Num(); ++Next)
	{
		const FIntVector Cell = Queue[Next];
		const FVector Location = ToLocation(Cell.X, Cell.Y, Cell.Z);
		if (IsOpen(Location))
		{
			return true;
		}
		for (const FVector& Support : Supports)
		{
			if (FVector::Dist(Support, Location) < SupportReach)
			{
				return true;
			}
		}
		for (int32 Direction = 0; Direction < 6; ++Direction)
		{
			const int32 Sign = Direction & 1 ? 1 : -1;
			const FIntVector Near(Cell.X + (Direction / 2 == 0 ? Sign : 0), Cell.Y + (Direction / 2 == 1 ? Sign : 0), Cell.Z + (Direction / 2 == 2 ? Sign : 0));
			if (Near.X < 0 || Near.Y < 0 || Near.Z < 0 || Near.X >= Side || Near.Y >= Side || Near.Z >= Side)
			{
				continue;
			}
			uint8& Mark = Seen[(Near.Z * Side + Near.Y) * Side + Near.X];
			const FVector There = ToLocation(Near.X, Near.Y, Near.Z);
			if (!Mark && FVector::Dist(There, Start) <= MaxDistance && !IsSolid(There))
			{
				Mark = 1;
				Queue.Add(Near);
			}
		}
	}
	return false;
}

OWGTerrain::FField::FField(const FIntVector& Chunk)
	: Origin(GetOrigin(Chunk))
{
	Density.SetNumZeroed(Points * Points * Points);
	// Ueber mehrere Schritte linear, damit auch an steilen Haengen genau die Oberflaeche des unberuehrten Bodens entsteht
	constexpr double Limit = 4.0;
	for (int32 Y = 0; Y < Points; ++Y)
	{
		for (int32 X = 0; X < Points; ++X)
		{
			const FVector Bottom = GetPoint(X, Y, 0);
			const double Height = OWGLand::GetHeight(Bottom.X, Bottom.Y);
			for (int32 Z = 0; Z < Points; ++Z)
			{
				Density[GetIndex(X, Y, Z)] = float(FMath::Clamp((Height - (Bottom.Z + Z * Voxel)) / Voxel, -Limit, Limit));
			}
		}
	}
}

FVector OWGTerrain::FField::GetPoint(int32 X, int32 Y, int32 Z) const
{
	return Origin + FVector((X - 1) * Voxel, (Y - 1) * Voxel, (Z - 1) * Voxel);
}

double OWGTerrain::FField::GetNew(const FOWGDig& Dig, int32 X, int32 Y, int32 Z) const
{
	// Weiter als einen Schritt von der Kugel weg aendert sich nichts. Deshalb passen Nachbarwuerfel immer zusammen.
	const double Old = Density[GetIndex(X, Y, Z)];
	const double Outside = FMath::Max((FVector::Dist(GetPoint(X, Y, Z), Dig.GetCenter()) - Dig.GetRadius()) / Voxel, -1.0);
	if (Outside >= 1.0)
	{
		return Old;
	}
	return Dig.bFill ? FMath::Max(Old, -Outside) : FMath::Min(Old, Outside);
}

double OWGTerrain::FField::Measure(const FOWGDig& Dig) const
{
	// Anteil fest an einem Punkt. Graben und Fuellen rechnen damit gleich, niemand kann also Erde vermehren.
	auto GetFill = [](double Value) { return FMath::Clamp(Value + 0.5, 0.0, 1.0); };
	// Nur die eigenen Punkte, sonst zaehlten Randpunkte in zwei Wuerfeln.
	double Sum = 0.0;
	for (int32 Z = 1; Z <= Cells; ++Z)
	{
		for (int32 Y = 1; Y <= Cells; ++Y)
		{
			for (int32 X = 1; X <= Cells; ++X)
			{
				Sum += GetFill(GetNew(Dig, X, Y, Z)) - GetFill(Density[GetIndex(X, Y, Z)]);
			}
		}
	}
	constexpr double CubicMetersPerPoint = (Voxel / 100.0) * (Voxel / 100.0) * (Voxel / 100.0);
	return Sum * CubicMetersPerPoint;
}

void OWGTerrain::FField::Apply(const FOWGDig& Dig)
{
	for (int32 Z = 0; Z < Points; ++Z)
	{
		for (int32 Y = 0; Y < Points; ++Y)
		{
			for (int32 X = 0; X < Points; ++X)
			{
				Density[GetIndex(X, Y, Z)] = float(GetNew(Dig, X, Y, Z));
			}
		}
	}
}

bool OWGTerrain::FField::IsSolid(const FVector& Location) const
{
	auto ToPoint = [](double Offset) { return FMath::Clamp(FMath::RoundToInt32(Offset / Voxel) + 1, 0, Points - 1); };
	return Density[GetIndex(ToPoint(Location.X - Origin.X), ToPoint(Location.Y - Origin.Y), ToPoint(Location.Z - Origin.Z))] > 0.f;
}

bool OWGTerrain::FField::IsOpenBelowWater() const
{
	constexpr double Below = -75.0;
	const int32 Z = FMath::RoundToInt32((Below - Origin.Z) / Voxel) + 1;
	for (int32 Y = 1; Y <= Cells; ++Y)
	{
		for (int32 X = 1; X <= Cells; ++X)
		{
			if (Density[GetIndex(X, Y, Z)] <= 0.f)
			{
				return true;
			}
		}
	}
	return false;
}

void OWGTerrain::FField::BuildMesh(double RockDepth, FMesh (&Out)[int32(ELayer::Count)]) const
{
	auto GetGradient = [this](int32 Index)
	{
		return FVector(Density[Index + 1] - Density[Index - 1], Density[Index + Points] - Density[Index - Points],
			Density[Index + Points * Points] - Density[Index - Points * Points]);
	};
	TMap<int64, int32> Known[int32(ELayer::Count)];

	struct FCorner
	{
		int32 Index = 0;
		FVector Position;
	};
	struct FCut
	{
		int64 Key = 0;
		FVector Position;
		FVector Normal;
	};
	auto Cut = [&](const FCorner& Solid, const FCorner& Air)
	{
		const double Inside = Density[Solid.Index];
		const double Alpha = Inside / (Inside - Density[Air.Index]);
		FCut Result;
		Result.Key = int64(Solid.Index) * Points * Points * Points + Air.Index;
		Result.Position = Solid.Position + (Air.Position - Solid.Position) * Alpha;
		Result.Normal = (GetGradient(Solid.Index) * (1.0 - Alpha) + GetGradient(Air.Index) * Alpha).GetSafeNormal() * -1.0;
		return Result;
	};
	auto AddTriangle = [&](const FCut& A, FCut B, FCut C, const FVector& Outward)
	{
		FVector Face = FVector::CrossProduct(B.Position - A.Position, C.Position - A.Position);
		if (Face.Size() <= 0.0)
		{
			return;
		}
		// Unreal zeigt die Seite, von der aus die Ecken im Uhrzeigersinn liegen.
		if (FVector::DotProduct(Face, Outward) > 0.0)
		{
			const FCut Swap = B;
			B = C;
			C = Swap;
		}
		else
		{
			Face = Face * -1.0;
		}
		const double Depth = OWGLand::GetDepth(Origin + (A.Position + B.Position + C.Position) / 3.0);
		const bool bFlat = Face.Z > Face.Size() * 0.7;
		// Unberuehrtes bleibt Gras, auch am Hang
		const bool bNatural = FMath::Abs(Depth) < 1.0;
		const int32 Layer = int32(Depth > RockDepth ? ELayer::Rock : bNatural || (bFlat && Depth < 30.0) ? ELayer::Grass : ELayer::Earth);
		FMesh& Mesh = Out[Layer];
		for (const FCut* Corner : { &A, static_cast<const FCut*>(&B), static_cast<const FCut*>(&C) })
		{
			const int32* Existing = Known[Layer].Find(Corner->Key);
			int32 Vertex = Existing ? *Existing : INDEX_NONE;
			if (!Existing)
			{
				Vertex = Mesh.Vertices.Add(Corner->Position);
				// An der Naht zum unberuehrten Boden dieselbe Beleuchtung wie dort
				const FVector There = Origin + Corner->Position;
				Mesh.Normals.Add(FMath::Abs(OWGLand::GetDepth(There)) < 1.0 ? OWGLand::GetNormal(There.X, There.Y) : Corner->Normal);
				Known[Layer].Add(Corner->Key, Vertex);
			}
			Mesh.Triangles.Add(Vertex);
		}
	};

	// Jede Zelle zerfaellt in sechs Tetraeder um dieselbe Diagonale. Das ergibt ohne Tabellen eine dichte Oberflaeche.
	constexpr int32 Tetrahedra[6][4] = { {0, 1, 3, 7}, {0, 3, 2, 7}, {0, 2, 6, 7}, {0, 6, 4, 7}, {0, 4, 5, 7}, {0, 5, 1, 7} };
	for (int32 Z = 1; Z <= Cells; ++Z)
	{
		for (int32 Y = 1; Y <= Cells; ++Y)
		{
			for (int32 X = 1; X <= Cells; ++X)
			{
				FCorner Corners[8];
				int32 SolidCorners = 0;
				for (int32 Corner = 0; Corner < 8; ++Corner)
				{
					const int32 CornerX = X + (Corner & 1);
					const int32 CornerY = Y + ((Corner >> 1) & 1);
					const int32 CornerZ = Z + (Corner >> 2);
					Corners[Corner].Index = GetIndex(CornerX, CornerY, CornerZ);
					Corners[Corner].Position = GetPoint(CornerX, CornerY, CornerZ) - Origin;
					SolidCorners += Density[Corners[Corner].Index] > 0.f ? 1 : 0;
				}
				if (SolidCorners == 0 || SolidCorners == 8)
				{
					continue;
				}
				for (const int32 (&Tetrahedron)[4] : Tetrahedra)
				{
					FCorner Solid[4];
					FCorner Air[4];
					int32 SolidCount = 0;
					int32 AirCount = 0;
					for (const int32 Corner : Tetrahedron)
					{
						if (Density[Corners[Corner].Index] > 0.f)
						{
							Solid[SolidCount++] = Corners[Corner];
						}
						else
						{
							Air[AirCount++] = Corners[Corner];
						}
					}
					if (SolidCount == 0 || AirCount == 0)
					{
						continue;
					}
					const FVector Outward = Air[0].Position - Solid[0].Position;
					if (SolidCount == 1)
					{
						AddTriangle(Cut(Solid[0], Air[0]), Cut(Solid[0], Air[1]), Cut(Solid[0], Air[2]), Outward);
					}
					else if (AirCount == 1)
					{
						AddTriangle(Cut(Solid[0], Air[0]), Cut(Solid[1], Air[0]), Cut(Solid[2], Air[0]), Outward);
					}
					else
					{
						const FCut First = Cut(Solid[0], Air[0]);
						const FCut Opposite = Cut(Solid[1], Air[1]);
						AddTriangle(First, Cut(Solid[0], Air[1]), Opposite, Outward);
						AddTriangle(First, Opposite, Cut(Solid[1], Air[0]), Outward);
					}
				}
			}
		}
	}
}
