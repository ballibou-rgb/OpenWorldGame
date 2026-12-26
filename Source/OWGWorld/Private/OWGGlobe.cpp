#include "OWGGlobe.h"

#include "Async/ParallelFor.h"

namespace
{
	constexpr double Pi = 3.14159265358979;
	/** So viel vom Bild fuellt die Kugel ohne Zoom, der Rest ist fuer den Schein der Lufthuelle. */
	constexpr double GlobeShare = 0.46;
	constexpr double MaxZoom = 10.0;
	constexpr double MaxLatitude = 1.5;

	/** Achsen des Bildes: Osten nach rechts, Norden nach oben, Mitte zum Betrachter */
	struct FAxes
	{
		FVector East;
		FVector North;
		FVector Front;

		explicit FAxes(const OWGGlobe::FView& View)
		{
			const double SinLon = FMath::Sin(View.Longitude);
			const double CosLon = FMath::Cos(View.Longitude);
			const double SinLat = FMath::Sin(View.Latitude);
			const double CosLat = FMath::Cos(View.Latitude);
			East = FVector(-SinLon, CosLon, 0.0);
			North = FVector(-SinLat * CosLon, -SinLat * SinLon, CosLat);
			Front = FVector(CosLat * CosLon, CosLat * SinLon, SinLat);
		}
	};

	double GetLongitude(const FVector& Location, double HalfSize)
	{
		return Location.X / HalfSize * Pi;
	}

	double GetLatitude(const FVector& Location, double HalfSize)
	{
		return FMath::Clamp(-Location.Y / HalfSize, -1.0, 1.0) * Pi * 0.5;
	}

	uint8 ToByte(double Value)
	{
		return uint8(FMath::Clamp(Value, 0.0, 255.0));
	}
}

void OWGGlobe::FView::LookAt(const FVector& Location, double HalfSize)
{
	Longitude = GetLongitude(Location, HalfSize);
	Latitude = FMath::Clamp(GetLatitude(Location, HalfSize), -MaxLatitude, MaxLatitude);
}

double OWGGlobe::FView::GetRadius() const
{
	return GlobeShare * Zoom;
}

void OWGGlobe::FView::Drag(double X, double Y)
{
	// Die Stelle unter der Maus soll ungefaehr unter der Maus bleiben, auch nahe am Pol.
	Longitude -= X / GetRadius() / FMath::Max(0.25, FMath::Cos(Latitude));
	Latitude = FMath::Clamp(Latitude + Y / GetRadius(), -MaxLatitude, MaxLatitude);
}

void OWGGlobe::FView::ZoomBy(double Factor)
{
	Zoom = FMath::Clamp(Zoom * Factor, 1.0, MaxZoom);
}

bool OWGGlobe::FView::Project(const FVector& Location, double HalfSize, FVector2D& Out) const
{
	const double Lon = GetLongitude(Location, HalfSize);
	const double Lat = GetLatitude(Location, HalfSize);
	const FVector Point(FMath::Cos(Lat) * FMath::Cos(Lon), FMath::Cos(Lat) * FMath::Sin(Lon), FMath::Sin(Lat));
	const FAxes Axes(*this);
	Out = FVector2D(0.5 + FVector::DotProduct(Point, Axes.East) * GetRadius(), 0.5 - FVector::DotProduct(Point, Axes.North) * GetRadius());
	return FVector::DotProduct(Point, Axes.Front) > 0.0;
}

FColor OWGGlobe::GetMapColor(const FColor& Biome, double Height, double HeightNorthWest)
{
	constexpr double BeachHeight = 120.0;
	if (Height < 0.0)
	{
		const double Light = 1.0 - 0.6 * FMath::Min(1.0, -Height / 1500.0);
		return FColor(ToByte(52.0 * Light), ToByte(116.0 * Light), ToByte(150.0 * Light));
	}
	const double Light = FMath::Clamp(0.9 + (Height - HeightNorthWest) / 350.0, 0.45, 1.5);
	const FColor Base = Height > BeachHeight ? Biome : FColor(206, 190, 146);
	return FColor(ToByte(Base.R * Light), ToByte(Base.G * Light), ToByte(Base.B * Light));
}

void OWGGlobe::Render(const FView& View, const TArray<FColor>& Map, int32 MapSide, TFunctionRef<float(double, double)> GetKnown, int32 Side, TArray<FColor>& Out)
{
	const FAxes Axes(View);
	const double Radius = View.GetRadius();
	const double AirWidth = 0.035;
	const FVector Sun = FVector(-0.45, 0.45, 0.77).GetSafeNormal(); // links oben, vor der Kugel
	Out.SetNumUninitialized(Side * Side);
	ParallelFor(Side, [&](int32 PixelY)
	{
		for (int32 PixelX = 0; PixelX < Side; ++PixelX)
		{
			FColor& Pixel = Out[PixelY * Side + PixelX];
			const double X = ((PixelX + 0.5) / Side - 0.5) / Radius;
			const double Y = (0.5 - (PixelY + 0.5) / Side) / Radius;
			const double Distance = X * X + Y * Y;
			if (Distance >= 1.0)
			{
				// Lufthuelle: ein blauer Schein, der nach aussen verschwindet
				const double Glow = FMath::Max(0.0, 1.0 - (FMath::Sqrt(Distance) - 1.0) * Radius / AirWidth);
				Pixel = FColor(110, 170, 230, ToByte(Glow * Glow * 170.0));
				continue;
			}
			const double Z = FMath::Sqrt(1.0 - Distance);
			const FVector Point = Axes.East * X + Axes.North * Y + Axes.Front * Z;
			const double Lat = FMath::Asin(FMath::Clamp(Point.Z, -1.0, 1.0));
			const double Lon = FMath::Atan2(Point.Y, Point.X);
			const double U = Lon / (Pi * 2.0) + 0.5;
			const double V = 0.5 - Lat / Pi;

			// Zwischen vier Kartenpunkten mitteln, sonst sieht man beim Heranzoomen Kloetze. Nach Osten geht es rundherum.
			const double MapX = U * MapSide - 0.5;
			const double MapY = V * MapSide - 0.5;
			const int32 X0 = FMath::FloorToInt32(MapX);
			const int32 Y0 = FMath::FloorToInt32(MapY);
			double Red = 0.0;
			double Green = 0.0;
			double Blue = 0.0;
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				const int32 StepX = Corner & 1;
				const int32 StepY = Corner >> 1;
				const FColor& Near = Map[FMath::Clamp(Y0 + StepY, 0, MapSide - 1) * MapSide + (X0 + StepX + MapSide) % MapSide];
				const double Weight = (StepX ? MapX - X0 : 1.0 - (MapX - X0)) * (StepY ? MapY - Y0 : 1.0 - (MapY - Y0));
				Red += Near.R * Weight;
				Green += Near.G * Weight;
				Blue += Near.B * Weight;
			}
			const double Known = GetKnown(U, V);

			// Gradnetz alle 30 Grad, auf Unentdecktem deutlicher
			auto GetLine = [&](double Angle, double Stretch)
			{
				const double Steps = Angle / (Pi / 6.0);
				const double Off = FMath::Abs(Steps - FMath::FloorToDouble(Steps + 0.5)) * (Pi / 6.0) * Stretch * Radius * Side;
				return FMath::Max(0.0, 1.0 - Off / 1.2);
			};
			const double Grid = FMath::Max(GetLine(Lat, 1.0), GetLine(Lon, FMath::Cos(Lat))) * (0.35 - 0.23 * Known);
			const double Light = FMath::Max(0.22, X * Sun.X + Y * Sun.Y + Z * Sun.Z) * 1.1 + 0.08;
			const double Air = (1.0 - Z) * (1.0 - Z) * 0.55;
			auto Mix = [&](double Discovered, double Unknown, double AirColor)
			{
				double Value = Unknown + (Discovered - Unknown) * Known;
				Value += (210.0 - Value) * Grid;
				Value *= Light;
				return ToByte(Value + (AirColor - Value) * Air);
			};
			Pixel = FColor(Mix(Red, 58.0, 110.0), Mix(Green, 50.0, 170.0), Mix(Blue, 42.0, 230.0));
		}
	});
}
