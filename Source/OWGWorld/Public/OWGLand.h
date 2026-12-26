#pragma once

#include "CoreMinimal.h"

/**
 * Berge, Taeler und Wasser. Die Hoehe folgt allein aus Weltcode und Biomkarte, Server und Client rechnen sie getrennt aus.
 * Das Meer liegt auf Z = 0. Was tiefer liegt und mit offenem Wasser verbunden ist, steht unter Wasser, auch gegrabene Kanaele.
 * Rechnet nur mit Zahlen, ohne Welt und Physik. Geprueft mit Tools/landtest.
 */
namespace OWGLand
{
	/** Abstand der Hoehenpunkte. Dazwischen liegen ebene Dreiecke, genau wie im sichtbaren Boden. */
	constexpr double Spacing = 400.0;
	/** Wasser wird in Feldern von der Groesse eines Grabwuerfels verwaltet. */
	constexpr double FieldSize = 800.0;
	/** So tief stehen Schwimmende mit den Fuessen unter der Wasseroberflaeche. */
	constexpr double SwimDepth = 125.0;

	/** Was ein Biom zur Landschaft beitraegt, in Metern */
	struct FShape
	{
		float Base = 0.f;
		float Relief = 0.f;
	};

	/** Shapes: je Kachel eine, zeilenweise */
	OWGWORLD_API void Generate(uint32 Seed, const TArray<FShape>& Shapes, int32 TilesX, int32 TilesY, double TileSize);

	/** Unberuehrter Boden, ohne Grabungen */
	OWGWORLD_API double GetHeight(double X, double Y);
	OWGWORLD_API FVector GetNormal(double X, double Y);
	/** Wie tief liegt der Ort unter dem unberuehrten Boden? Negativ = darueber */
	OWGWORLD_API double GetDepth(const FVector& Location);
	/** Verschiebt einen Ort leicht, damit Biomgrenzen nicht schnurgerade verlaufen */
	OWGWORLD_API FVector Bend(const FVector& Location);

	/** Meldet, ob ein umgegrabenes Feld bis unter die Wasseroberflaeche offen ist. */
	OWGWORLD_API void SetDug(int32 FieldX, int32 FieldY, bool bOpen);
	/** Steigt, wenn sich ueberflutete Felder aendern */
	OWGWORLD_API int32 GetWaterRevision();
	/** Feld mit Wasser oder Grundwasser. Feld 0 beginnt in der Mitte der Welt. */
	OWGWORLD_API bool IsWetField(int32 FieldX, int32 FieldY);
	/** Steht an dieser Stelle natuerliches Wasser, und wie tief? 0 = trocken */
	OWGWORLD_API double GetWaterDepth(double X, double Y);
	/** Schwimmt, wer hier mit den Fuessen ist? */
	OWGWORLD_API bool IsSwimming(const FVector& Feet);
	/** Worauf Figuren und Tiere stehen: Boden oder, im Tiefen, die Schwimmhoehe */
	OWGWORLD_API double GetStandHeight(double X, double Y);

	/** Halbe Breite der Welt in Feldern */
	OWGWORLD_API int32 GetHalfFields();
}
