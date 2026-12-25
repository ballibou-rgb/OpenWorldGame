#include "OWGStability.h"

namespace
{
	/** Ab diesem Hoehenunterschied der Unterseiten steht ein Teil auf dem anderen statt daneben. */
	constexpr double UpwardStep = 10.0;

	/** Halbe Ausdehnung eines gedrehten Quaders entlang einer Richtung */
	double GetExtentAlong(const OWGStability::FBox& Box, double DirectionX, double DirectionY)
	{
		const double Radians = FMath::DegreesToRadians(Box.Yaw);
		const double Cos = FMath::Cos(Radians);
		const double Sin = FMath::Sin(Radians);
		return FMath::Abs(DirectionX * Cos + DirectionY * Sin) * Box.Half.X + FMath::Abs(DirectionY * Cos - DirectionX * Sin) * Box.Half.Y;
	}
}

bool OWGStability::Touches(const FBox& First, const FBox& Second, double Margin)
{
	if (First.Location.Z > Second.Location.Z + Second.Half.Z * 2.0 + Margin || Second.Location.Z > First.Location.Z + First.Half.Z * 2.0 + Margin)
	{
		return false;
	}
	// Von oben gesehen: Gibt es eine Kantenrichtung, in der beide getrennt liegen, beruehren sie sich nicht.
	const double OffsetX = Second.Location.X - First.Location.X;
	const double OffsetY = Second.Location.Y - First.Location.Y;
	// Schnell verwerfen, was schon als Umkreis zu weit weg ist. Das trifft auf fast alle Paare zu.
	const double Reach = First.Half.X + First.Half.Y + Second.Half.X + Second.Half.Y + Margin * 2.0;
	if (OffsetX * OffsetX + OffsetY * OffsetY > Reach * Reach)
	{
		return false;
	}
	for (const double Yaw : { First.Yaw, First.Yaw + 90.0, Second.Yaw, Second.Yaw + 90.0 })
	{
		const double DirectionX = FMath::Cos(FMath::DegreesToRadians(Yaw));
		const double DirectionY = FMath::Sin(FMath::DegreesToRadians(Yaw));
		if (FMath::Abs(OffsetX * DirectionX + OffsetY * DirectionY)
			> GetExtentAlong(First, DirectionX, DirectionY) + GetExtentAlong(Second, DirectionX, DirectionY) + Margin)
		{
			return false;
		}
	}
	return true;
}

double OWGStability::GetSupportFrom(const FPart& Supporter, double SupporterValue, const FPart& Part)
{
	if (!Supporter.bCarries)
	{
		return 0.0;
	}
	const bool bStandsOnIt = Part.Box.Location.Z > Supporter.Box.Location.Z + UpwardStep;
	return FMath::Max(0.0, SupporterValue - (bStandsOnIt ? Part.LossUp : Part.LossSide));
}

TArray<double> OWGStability::Solve(const TArray<FPart>& Parts)
{
	TArray<double> Support;
	TArray<bool> Done;
	for (const FPart& Part : Parts)
	{
		Support.Add(Part.bGrounded ? FullSupport : 0.0);
		Done.Add(false);
	}

	// Immer vom Teil mit dem meisten Halt aus weiterrechnen. Weil unterwegs nur etwas verloren geht, ist jedes damit endgueltig.
	while (true)
	{
		int32 Current = INDEX_NONE;
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			if (!Done[Index] && Support[Index] > 0.0 && (Current == INDEX_NONE || Support[Index] > Support[Current]))
			{
				Current = Index;
			}
		}
		if (Current == INDEX_NONE)
		{
			return Support;
		}
		Done[Current] = true;
		for (int32 Index = 0; Index < Parts.Num(); ++Index)
		{
			if (!Done[Index])
			{
				const double Offered = GetSupportFrom(Parts[Current], Support[Current], Parts[Index]);
				if (Offered > Support[Index] && Touches(Parts[Current].Box, Parts[Index].Box))
				{
					Support[Index] = Offered;
				}
			}
		}
	}
}
