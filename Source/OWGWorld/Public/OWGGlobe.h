#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

/**
 * Die Welt als Kugel fuer die Karte: Ost-West laeuft um den Aequator, der Nord- und der Suedrand sind die Pole.
 * Rechnet nur mit Zahlen und Bildpunkten. Vorschau ohne Engine: Tools/landtest/run.py --kugel
 */
namespace OWGGlobe
{
	/** Blick auf die Kugel */
	struct OWGWORLD_API FView
	{
		/** Welche Stelle liegt in der Mitte? Beides in Bogenmass */
		double Longitude = 0.0;
		double Latitude = 0.4;
		/** 1 = ganze Kugel im Bild */
		double Zoom = 1.0;

		/** Location in cm auf der flachen Karte, HalfSize = halbe Breite der Welt */
		void LookAt(const FVector& Location, double HalfSize);
		/** Bewegung der Maus, gemessen in Bildbreiten */
		void Drag(double X, double Y);
		void ZoomBy(double Factor);
		/** Bildplatz eines Orts, 0 bis 1 von links oben. false = auf der Rueckseite */
		bool Project(const FVector& Location, double HalfSize, FVector2D& Out) const;
		/** Halbmesser der Kugel in Bildbreiten */
		double GetRadius() const;
	};

	/** Farbe eines Kartenpunkts. HeightNorthWest ist der Nachbar, von dem das Licht kommt. Hoehen in cm */
	OWGWORLD_API FColor GetMapColor(const FColor& Biome, double Height, double HeightNorthWest);

	/**
	 * Zeichnet Side x Side Bildpunkte. Map: flache Karte, MapSide x MapSide, Norden oben.
	 * GetKnown(U, V): wie weit ist diese Stelle aufgedeckt? U und V von 0 bis 1 auf der flachen Karte
	 */
	OWGWORLD_API void Render(const FView& View, const TArray<FColor>& Map, int32 MapSide, TFunctionRef<float(double, double)> GetKnown, int32 Side, TArray<FColor>& Out);
}
