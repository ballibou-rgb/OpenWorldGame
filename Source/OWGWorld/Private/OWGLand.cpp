#include "OWGLand.h"

#include "OWGWeather.h"

namespace
{
	constexpr double OutsideHeight = -1500.0;
	/** So viele Felder rund um offenes Wasser steht auch das Grundwasser auf dieser Hoehe */
	constexpr int32 GroundwaterFields = 2;

	uint32 GSeed = 0;
	/** Hoehenpunkte je Seite */
	int32 GSide = 0;
	int32 GHalfFields = 0;
	TArray<float> GHeights;
	TArray<uint8> GNaturalWater;
	TArray<uint8> GWet;
	TSet<int32> GDug;
	int32 GWaterRevision = 0;

	double Ease(double Value)
	{
		return Value * Value * (3.0 - 2.0 * Value);
	}

	float GetPoint(int32 X, int32 Y)
	{
		return X >= 0 && Y >= 0 && X < GSide && Y < GSide ? GHeights[Y * GSide + X] : float(OutsideHeight);
	}

	int32 GetFieldIndex(int32 FieldX, int32 FieldY)
	{
		const int32 Fields = GHalfFields * 2;
		const int32 X = FieldX + GHalfFields;
		const int32 Y = FieldY + GHalfFields;
		return X >= 0 && Y >= 0 && X < Fields && Y < Fields ? Y * Fields + X : INDEX_NONE;
	}

	/** Grundwasser um offenes Wasser, dazu alles, was von dort aus aufgegraben wurde */
	void UpdateWet()
	{
		TArray<uint8> Wet = GNaturalWater;
		auto IsReached = [&](int32 Index)
		{
			const int32 Fields = GHalfFields * 2;
			const int32 X = Index % Fields - GHalfFields;
			const int32 Y = Index / Fields - GHalfFields;
			for (int32 Direction = 0; Direction < 4; ++Direction)
			{
				const int32 Step = Direction & 1 ? 1 : -1;
				const int32 Near = GetFieldIndex(X + (Direction < 2 ? Step : 0), Y + (Direction < 2 ? 0 : Step));
				if (Near != INDEX_NONE && Wet[Near])
				{
					return true;
				}
			}
			return false;
		};
		// Es sind immer nur wenige umgegrabene Felder, deshalb genuegt wiederholtes Durchgehen.
		bool bChanged = true;
		while (bChanged)
		{
			bChanged = false;
			for (const int32 Index : GDug)
			{
				if (!Wet[Index] && IsReached(Index))
				{
					Wet[Index] = 1;
					bChanged = true;
				}
			}
		}
		if (Wet != GWet)
		{
			GWet = MoveTemp(Wet);
			++GWaterRevision;
		}
	}
}

void OWGLand::Generate(uint32 Seed, const TArray<FShape>& Shapes, int32 TilesX, int32 TilesY, double TileSize)
{
	check(TilesX == TilesY && Shapes.Num() == TilesX * TilesY);
	GSeed = Seed;
	const double HalfWorld = TilesX * TileSize * 0.5;
	GSide = FMath::RoundToInt32(HalfWorld * 2.0 / Spacing) + 1;
	GHalfFields = FMath::RoundToInt32(HalfWorld / FieldSize);
	GHeights.SetNumUninitialized(GSide * GSide);

	const double Lengths[] = { 16000.0, 7000.0, 3000.0, 1200.0 };
	const double Shares[] = { 0.56, 0.27, 0.13, 0.04 };
	for (int32 Y = 0; Y < GSide; ++Y)
	{
		for (int32 X = 0; X < GSide; ++X)
		{
			const FVector Location(X * Spacing - HalfWorld, Y * Spacing - HalfWorld, 0.0);
			// Zwischen den Mitten der vier naechsten Kacheln weich ueberblenden
			const FVector Bent = Bend(Location);
			const double TileX = FMath::Clamp((Bent.X + HalfWorld) / TileSize - 0.5, 0.0, TilesX - 1.0);
			const double TileY = FMath::Clamp((Bent.Y + HalfWorld) / TileSize - 0.5, 0.0, TilesY - 1.0);
			const int32 X0 = FMath::Min(FMath::FloorToInt32(TileX), TilesX - 2);
			const int32 Y0 = FMath::Min(FMath::FloorToInt32(TileY), TilesY - 2);
			const double AlphaX = Ease(TileX - X0);
			const double AlphaY = Ease(TileY - Y0);
			auto Blend = [&](float FShape::* Value)
			{
				const double North = FMath::Lerp(double(Shapes[Y0 * TilesX + X0].*Value), double(Shapes[Y0 * TilesX + X0 + 1].*Value), AlphaX);
				const double South = FMath::Lerp(double(Shapes[(Y0 + 1) * TilesX + X0].*Value), double(Shapes[(Y0 + 1) * TilesX + X0 + 1].*Value), AlphaX);
				return FMath::Lerp(North, South, AlphaY);
			};
			double Hills = 0.0;
			for (int32 Octave = 0; Octave < 4; ++Octave)
			{
				Hills += Shares[Octave] * (OWGWeather::Noise(Seed + 40 + Octave, Location.X / Lengths[Octave], Location.Y / Lengths[Octave], 0.0) * 2.0 - 1.0);
			}
			GHeights[Y * GSide + X] = float((Blend(&FShape::Base) + Blend(&FShape::Relief) * Hills) * 100.0);
		}
	}

	// Offenes Wasser: Felder, in denen der Boden unter Null liegt, samt Grundwasser ringsum
	const int32 Fields = GHalfFields * 2;
	const int32 PointsPerField = FMath::RoundToInt32(FieldSize / Spacing);
	TArray<uint8> Open;
	Open.SetNumZeroed(Fields * Fields);
	for (int32 Y = 0; Y < Fields; ++Y)
	{
		for (int32 X = 0; X < Fields; ++X)
		{
			for (int32 Point = 0; Point < (PointsPerField + 1) * (PointsPerField + 1); ++Point)
			{
				if (GetPoint(X * PointsPerField + Point % (PointsPerField + 1), Y * PointsPerField + Point / (PointsPerField + 1)) < 0.f)
				{
					Open[Y * Fields + X] = 1;
				}
			}
		}
	}
	GNaturalWater.SetNumZeroed(0);
	GNaturalWater.SetNumZeroed(Fields * Fields);
	for (int32 Y = 0; Y < Fields; ++Y)
	{
		for (int32 X = 0; X < Fields; ++X)
		{
			if (!Open[Y * Fields + X])
			{
				continue;
			}
			for (int32 NearY = FMath::Max(0, Y - GroundwaterFields); NearY <= FMath::Min(Fields - 1, Y + GroundwaterFields); ++NearY)
			{
				for (int32 NearX = FMath::Max(0, X - GroundwaterFields); NearX <= FMath::Min(Fields - 1, X + GroundwaterFields); ++NearX)
				{
					GNaturalWater[NearY * Fields + NearX] = 1;
				}
			}
		}
	}
	GDug.Reset();
	GWet.Reset();
	UpdateWet();
}

double OWGLand::GetHeight(double X, double Y)
{
	const double HalfWorld = (GSide - 1) * Spacing * 0.5;
	const double GridX = (X + HalfWorld) / Spacing;
	const double GridY = (Y + HalfWorld) / Spacing;
	const int32 X0 = FMath::FloorToInt32(GridX);
	const int32 Y0 = FMath::FloorToInt32(GridY);
	const double AlphaX = GridX - X0;
	const double AlphaY = GridY - Y0;
	const double Near = GetPoint(X0, Y0);
	const double Far = GetPoint(X0 + 1, Y0 + 1);
	// Die Diagonale laeuft wie bei den Grabwuerfeln von (0,0) nach (1,1). Nur so passen beide Oberflaechen genau aneinander.
	if (AlphaX >= AlphaY)
	{
		const double Side = GetPoint(X0 + 1, Y0);
		return Near + (Side - Near) * AlphaX + (Far - Side) * AlphaY;
	}
	const double Side = GetPoint(X0, Y0 + 1);
	return Near + (Side - Near) * AlphaY + (Far - Side) * AlphaX;
}

FVector OWGLand::GetNormal(double X, double Y)
{
	const double SlopeX = (GetHeight(X + Spacing, Y) - GetHeight(X - Spacing, Y)) / (Spacing * 2.0);
	const double SlopeY = (GetHeight(X, Y + Spacing) - GetHeight(X, Y - Spacing)) / (Spacing * 2.0);
	return FVector(-SlopeX, -SlopeY, 1.0).GetSafeNormal();
}

double OWGLand::GetDepth(const FVector& Location)
{
	return GetHeight(Location.X, Location.Y) - Location.Z;
}

FVector OWGLand::Bend(const FVector& Location)
{
	// Grosse Schwuenge und kleine Buchten
	const double Lengths[] = { 17000.0, 5000.0 };
	const double Strengths[] = { 15000.0, 4000.0 };
	FVector Result = Location;
	for (int32 Octave = 0; Octave < 2; ++Octave)
	{
		const double X = Location.X / Lengths[Octave];
		const double Y = Location.Y / Lengths[Octave];
		Result.X += (OWGWeather::Noise(GSeed + 50 + Octave * 2, X, Y, 0.0) - 0.5) * Strengths[Octave];
		Result.Y += (OWGWeather::Noise(GSeed + 51 + Octave * 2, X, Y, 0.0) - 0.5) * Strengths[Octave];
	}
	return Result;
}

void OWGLand::SetDug(int32 FieldX, int32 FieldY, bool bOpen)
{
	const int32 Index = GetFieldIndex(FieldX, FieldY);
	if (Index == INDEX_NONE || GDug.Contains(Index) == bOpen)
	{
		return;
	}
	if (bOpen)
	{
		GDug.Add(Index);
	}
	else
	{
		GDug.Remove(Index);
	}
	UpdateWet();
}

int32 OWGLand::GetWaterRevision()
{
	return GWaterRevision;
}

int32 OWGLand::GetHalfFields()
{
	return GHalfFields;
}

bool OWGLand::IsWetField(int32 FieldX, int32 FieldY)
{
	const int32 Index = GetFieldIndex(FieldX, FieldY);
	return Index == INDEX_NONE || GWet[Index] != 0; // Ringsum liegt Meer.
}

double OWGLand::GetWaterDepth(double X, double Y)
{
	return FMath::Max(0.0, -GetHeight(X, Y));
}

bool OWGLand::IsSwimming(const FVector& Feet)
{
	return Feet.Z < -(SwimDepth - 35.0) && IsWetField(FMath::FloorToInt32(Feet.X / FieldSize), FMath::FloorToInt32(Feet.Y / FieldSize));
}

double OWGLand::GetStandHeight(double X, double Y)
{
	return FMath::Max(GetHeight(X, Y), -SwimDepth);
}
