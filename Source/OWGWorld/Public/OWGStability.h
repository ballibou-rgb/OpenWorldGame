#pragma once

#include "CoreMinimal.h"

/**
 * Statik wie in Valheim. Was auf dem Boden steht, hat vollen Halt (100). Von Teil zu Teil geht etwas verloren:
 * nach oben wenig, zur Seite viel. Wer bei 0 ankommt, stuerzt ein.
 * Rechnet nur mit Zahlen, ohne Welt und Physik, und ist deshalb unabhaengig vom Rest testbar.
 */
namespace OWGStability
{
	constexpr double FullSupport = 100.0;

	/** Quader auf seiner Grundflaeche, Location ist die Mitte der Unterseite */
	struct FBox
	{
		FVector Location = FVector::ZeroVector;
		double Yaw = 0.0;
		FVector Half = FVector::ZeroVector;
	};

	struct FPart
	{
		FBox Box;
		bool bGrounded = false;
		/** Truhen und Betten brauchen Halt, geben aber keinen weiter. */
		bool bCarries = true;
		double LossUp = 0.0;
		double LossSide = 0.0;
	};

	/** Beruehren sich zwei Quader, wenn man kleine Luecken bis Margin zulaesst? */
	OWGWORLD_API bool Touches(const FBox& First, const FBox& Second, double Margin = 8.0);
	/** Halt, den Part von einem tragenden Nachbarn mit SupporterValue bekommt */
	OWGWORLD_API double GetSupportFrom(const FPart& Supporter, double SupporterValue, const FPart& Part);
	/** Halt jedes Teils, 0 = haelt nicht */
	OWGWORLD_API TArray<double> Solve(const TArray<FPart>& Parts);
}
