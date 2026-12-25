#include "OWGPlacement.h"

#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "OWGBiomeMap.h"
#include "OWGBuilding.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGTestArena.h"

namespace
{
	/** Duenn wie eine Wand: Diese Seite zaehlt beim Einrasten als Linie. */
	bool IsThin(float Size, float Other)
	{
		return Size < 1.f || Size < Other * 0.4f;
	}

	FVector GetHalfSize(const FOWGBuildableRow& Row)
	{
		return FVector(Row.SizeX, Row.SizeY, Row.SizeZ) * 50.0;
	}

	/** Alle Bauteile, deren Hindernisform die Kugel beruehrt */
	TArray<const AOWGBuilding*> FindBuildings(const UWorld* World, const FVector& Center, float Radius)
	{
		TArray<FOverlapResult> Overlaps;
		World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
			FCollisionShape::MakeSphere(Radius), FCollisionQueryParams());
		TArray<const AOWGBuilding*> Buildings;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			const AOWGBuilding* Building = Cast<AOWGBuilding>(Overlap.GetActor());
			if (Building && !Buildings.Contains(Building))
			{
				Buildings.Add(Building);
			}
		}
		return Buildings;
	}
}

bool FOWGPlacement::CanSnap(const FOWGBuildableRow& Row)
{
	return Row.Function == EOWGBuildFunction::Structure || Row.Function == EOWGBuildFunction::Door
		|| (Row.Function == EOWGBuildFunction::Trap && Row.bReusable);
}

TArray<FVector> FOWGPlacement::GetSnapPoints(const FOWGBuildableRow& Row)
{
	// Duenne Seiten zaehlen als Linie: So stehen Waende mittig auf der Bodenkante und treffen sich genau in der Ecke.
	const FVector Half = GetHalfSize(Row);
	const double X = IsThin(Row.SizeX, Row.SizeY) ? 0.0 : Half.X;
	const double Y = IsThin(Row.SizeY, Row.SizeX) ? 0.0 : Half.Y;

	TArray<FVector> Points;
	for (const double Z : { 0.0, Half.Z * 2.0 })
	{
		for (const double SignX : { -1.0, 1.0 })
		{
			for (const double SignY : { -1.0, 1.0 })
			{
				const FVector Point(X * SignX, Y * SignY, Z);
				if (!Points.Contains(Point))
				{
					Points.Add(Point);
				}
			}
		}
	}
	return Points;
}

FOWGPlacement FOWGPlacement::Aim(const AOWGCharacter& Character, const FOWGBuildableRow& Row, uint8 Rotation, bool bSnap)
{
	FOWGPlacement Result;
	Result.Yaw = Rotation % RotationSteps * (360.f / RotationSteps);

	const UWorld* World = Character.GetWorld();
	const APlayerController* Player = Character.GetController<APlayerController>();
	if (!Player)
	{
		Result.Problem = TEXT("Keine Sicht.");
		return Result;
	}

	// 1. Wohin schaut der Spieler? Trifft der Blick nichts in Reichweite, zaehlt der Boden unter dem Zielpunkt.
	const double Reach = OWGSettings::Get(TEXT("BuildReachMeters")) * 100.0;
	FVector ViewLocation;
	FRotator ViewRotation;
	Player->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const double CameraDistance = FVector::Dist(ViewLocation, Character.GetActorLocation());
	const FVector End = ViewLocation + ViewRotation.Vector() * (CameraDistance + Reach * 0.8);
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(&Character);
	FHitResult Hit;
	if (World->LineTraceSingleByObjectType(Hit, ViewLocation, End, FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		Result.Location = Hit.ImpactPoint;
	}
	else if (World->LineTraceSingleByObjectType(Hit, End, End - FVector(0.0, 0.0, 2000.0), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		Result.Location = Hit.ImpactPoint;
	}
	else
	{
		Result.Problem = TEXT("Hier ist kein Boden.");
		return Result;
	}

	// 2. Einrasten: das Punktepaar mit dem kleinsten Abstand gewinnt.
	if (bSnap && CanSnap(Row))
	{
		const FRotator Turn(0.0, Result.Yaw, 0.0);
		const TArray<FVector> OwnPoints = GetSnapPoints(Row);
		double BestDistance = OWGSettings::Get(TEXT("SnapMeters")) * 100.0;
		FVector BestOffset = FVector::ZeroVector;
		const FVector Aimed = Result.Location;
		for (const AOWGBuilding* Building : FindBuildings(World, Aimed, float(GetHalfSize(Row).Size() * 2.0 + BestDistance)))
		{
			const FOWGBuildableRow* OtherRow = Building->GetRow();
			if (!OtherRow || !CanSnap(*OtherRow))
			{
				continue;
			}
			for (const FVector& OtherPoint : GetSnapPoints(*OtherRow))
			{
				const FVector Target = Building->GetActorTransform().TransformPosition(OtherPoint);
				for (const FVector& OwnPoint : OwnPoints)
				{
					const FVector Offset = Target - (Aimed + Turn.RotateVector(OwnPoint));
					// Genau auf einem vorhandenen Teil einzurasten waere nie erlaubt, also dort gar nicht erst anbieten.
					const bool bOnTop = FVector::Dist(Aimed + Offset, Building->GetActorLocation()) < 10.0;
					if (Offset.Size() < BestDistance && !bOnTop)
					{
						BestDistance = Offset.Size();
						BestOffset = Offset;
						Result.bSnapped = true;
					}
				}
			}
		}
		Result.Location = Aimed + BestOffset;
	}

	Result.Problem = Check(Character, Row, Result.Location, Result.Yaw);
	return Result;
}

FString FOWGPlacement::Check(const AOWGCharacter& Character, const FOWGBuildableRow& Row, const FVector& Location, float Yaw)
{
	const FVector HalfSize = GetHalfSize(Row);
	const double Reach = OWGSettings::Get(TEXT("BuildReachMeters")) * 100.0 + FMath::Max(HalfSize.X, HalfSize.Y);
	if (FVector::Dist(Location, Character.GetActorLocation()) > Reach)
	{
		return TEXT("Das ist zu weit weg.");
	}

	// Worauf steht es? Beruehren genuegt, damit auch Daecher auf Waenden und Boeden an Boeden halten.
	const UWorld* World = Character.GetWorld();
	const FQuat Turn = FRotator(0.0, Yaw, 0.0).Quaternion();
	const FVector Center = Location + FVector(0.0, 0.0, HalfSize.Z);
	TArray<FOverlapResult> Touching;
	World->OverlapMultiByObjectType(Touching, Center, Turn, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeBox(HalfSize + FVector(8.0, 8.0, 8.0)), FCollisionQueryParams());
	bool bOnTerrain = false;
	bool bOnBuilding = false;
	for (const FOverlapResult& Overlap : Touching)
	{
		bOnTerrain |= Cast<AOWGTestArena>(Overlap.GetActor()) != nullptr;
		const AOWGBuilding* Building = Cast<AOWGBuilding>(Overlap.GetActor());
		bOnBuilding |= Building && CanSnap(*Building->GetRow());
	}
	if (!bOnTerrain && !bOnBuilding)
	{
		return TEXT("Das hängt in der Luft.");
	}

	const FOWGBiomeRow* Biome = OWGBiomeMap::FindBiome(OWGBiomeMap::GetBiomeAt(Location));
	if (Row.Function == EOWGBuildFunction::Boat && (!bOnTerrain || Biome->WaterType == EOWGWaterType::None))
	{
		return TEXT("Boote baust du am Fjord, am Meer, am Fluss oder am See.");
	}
	if (Row.Function == EOWGBuildFunction::Field && (!bOnTerrain || Biome->bOpenWater))
	{
		return TEXT("Hier lässt sich kein Acker anlegen.");
	}
	if (Biome->bOpenWater && Row.Function != EOWGBuildFunction::Boat && !CanSnap(Row))
	{
		return TEXT("Das geht nicht im offenen Wasser.");
	}

	// Hindernisse: etwas kleiner pruefen, damit Teile einander beruehren und Waende sich in Ecken treffen duerfen.
	// An den Enden um die halbe Wanddicke, denn so weit ragt in der Ecke die andere Wand hinein.
	auto Shrink = [](double Half, double Other, bool bOtherThin)
	{
		return FMath::Max(Half - (bOtherThin ? FMath::Max(20.0, Other + 5.0) : 20.0), Half * 0.5);
	};
	const FVector Box(Shrink(HalfSize.X, HalfSize.Y, IsThin(Row.SizeY, Row.SizeX)), Shrink(HalfSize.Y, HalfSize.X, IsThin(Row.SizeX, Row.SizeY)),
		FMath::Max(HalfSize.Z - 5.0, 1.0));
	FCollisionObjectQueryParams Obstacles(ECC_WorldStatic);
	Obstacles.AddObjectTypesToQuery(ECC_Pawn);
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(&Character);
	if (World->OverlapAnyTestByObjectType(Center + FVector(0.0, 0.0, 3.0), Turn, Obstacles,
		FCollisionShape::MakeBox(Box), Params))
	{
		return TEXT("Hier steht etwas im Weg. Rode erst Bäume und Felsen.");
	}
	return FString();
}
