#include "OWGPlacement.h"

#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "OWGBiomeMap.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGTestArena.h"

FOWGPlacement FOWGPlacement::Compute(const AOWGCharacter& Character, const FOWGBuildableRow& Row, uint8 Rotation)
{
	constexpr double Grid = 50.0;

	// Vor die Figur, eingerastet auf Raster und 90 Grad, damit Teile buendig aneinander passen
	const FVector Forward = Character.GetActorForwardVector();
	const FVector Wanted = Character.GetActorLocation() + Forward * (150.0 + FMath::Max(Row.SizeX, Row.SizeY) * 50.0);
	const double X = FMath::GridSnap(Wanted.X, Grid);
	const double Y = FMath::GridSnap(Wanted.Y, Grid);

	FOWGPlacement Result;
	Result.Yaw = float(FMath::GridSnap(Forward.Rotation().Yaw + 90.0 * (1 + Rotation % 4), 90.0));
	Result.Location = FVector(X, Y, Character.GetActorLocation().Z);

	const UWorld* World = Character.GetWorld();
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(&Character);
	FHitResult Ground;
	if (!World->LineTraceSingleByObjectType(Ground, Result.Location + FVector(0.0, 0.0, 500.0), FVector(X, Y, -200.0),
		FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		Result.Problem = TEXT("Hier ist kein Boden.");
		return Result;
	}
	Result.Location.Z = Ground.ImpactPoint.Z;

	const bool bOnTerrain = Cast<AOWGTestArena>(Ground.GetActor()) != nullptr;
	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Result.Location));
	if (Row.Function == EOWGBuildFunction::Boat && (!bOnTerrain || Biome->WaterType == EOWGWaterType::None))
	{
		Result.Problem = TEXT("Boote baust du am Fjord, am Meer, am Fluss oder am See.");
		return Result;
	}
	if (Row.Function == EOWGBuildFunction::Field && (!bOnTerrain || Biome->bOpenWater))
	{
		Result.Problem = TEXT("Hier lässt sich kein Acker anlegen.");
		return Result;
	}
	if (Biome->bOpenWater && Row.Function != EOWGBuildFunction::Boat && Row.Function != EOWGBuildFunction::Structure)
	{
		Result.Problem = TEXT("Das geht nicht im offenen Wasser.");
		return Result;
	}

	// Etwas kleiner pruefen, damit Teile einander beruehren duerfen
	const FVector HalfSize = FVector(Row.SizeX, Row.SizeY, Row.SizeZ) * 50.0;
	FCollisionObjectQueryParams Obstacles(ECC_WorldStatic);
	Obstacles.AddObjectTypesToQuery(ECC_Pawn);
	if (World->OverlapAnyTestByObjectType(Result.Location + FVector(0.0, 0.0, HalfSize.Z + 3.0),
		FRotator(0.0, Result.Yaw, 0.0).Quaternion(), Obstacles,
		FCollisionShape::MakeBox(FVector(HalfSize.X * 0.88, HalfSize.Y * 0.88, FMath::Max(HalfSize.Z - 2.0, 1.0))), Params))
	{
		Result.Problem = TEXT("Hier steht etwas im Weg. Rode erst Bäume und Felsen.");
	}
	return Result;
}
