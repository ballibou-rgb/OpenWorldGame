#include "OWGPlacement.h"

#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "OWGBiomeMap.h"
#include "OWGBuilding.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGLand.h"
#include "OWGShip.h"
#include "OWGStability.h"
#include "OWGTerrainChunk.h"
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

double FOWGPlacement::GetFloatHeight(const FOWGBuildableRow& Row, const FVector& Location)
{
	// Zwei Fuenftel des Rumpfs liegen unter Wasser, im Flachen sitzt das Boot auf.
	return FMath::Max(OWGLand::GetHeight(Location.X, Location.Y), -Row.SizeZ * 40.0);
}

bool FOWGPlacement::IsOnTerrain(const UWorld* World, const FOWGBuildableRow& Row, const FVector& Location, float Yaw)
{
	const FVector HalfSize = GetHalfSize(Row);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Location + FVector(0.0, 0.0, HalfSize.Z), FRotator(0.0, Yaw, 0.0).Quaternion(),
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeBox(HalfSize + FVector(8.0, 8.0, 8.0)), FCollisionQueryParams());
	return Overlaps.ContainsByPredicate([](const FOverlapResult& Overlap) { return AOWGTerrainChunk::IsTerrain(Overlap.GetActor()); });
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

	const AOWGBuilding* Below = AOWGBuilding::IsFloating(Row) ? nullptr : Cast<AOWGBuilding>(Hit.GetActor());
	Result.Ship = Below ? Below->GetShip() : nullptr;
	if (Result.Ship)
	{
		Result.Yaw += float(Result.Ship->GetActorRotation().Yaw); // Gedreht wird im Verhaeltnis zum Schiff.
	}

	// Boote schwimmen: Es zaehlt, wo der Blick die Wasseroberflaeche trifft, nicht der Grund darunter.
	if (AOWGBuilding::IsFloating(Row))
	{
		if (Result.Location.Z < 0.0 && ViewLocation.Z > 0.0)
		{
			Result.Location = ViewLocation + (Result.Location - ViewLocation) * (ViewLocation.Z / (ViewLocation.Z - Result.Location.Z));
		}
		Result.Location.Z = GetFloatHeight(Row, Result.Location);
	}

	// 2. Einrasten: das Punktepaar mit dem kleinsten Abstand gewinnt.
	// Eine Leiter lehnt irgendwo an der Wand, sie soll nicht in die Ecke springen.
	if (bSnap && AOWGBuilding::IsConstruction(Row) && Row.Shape != EOWGBuildShape::Ladder && !AOWGBuilding::IsFloating(Row))
	{
		const FRotator Turn(0.0, Result.Yaw, 0.0);
		const TArray<FVector> OwnPoints = GetSnapPoints(Row);
		double BestDistance = OWGSettings::Get(TEXT("SnapMeters")) * 100.0;
		FVector BestOffset = FVector::ZeroVector;
		const FVector Aimed = Result.Location;
		for (const AOWGBuilding* Building : FindBuildings(World, Aimed, float(GetHalfSize(Row).Size() * 2.0 + BestDistance)))
		{
			const FOWGBuildableRow* OtherRow = Building->GetRow();
			if (!OtherRow || !AOWGBuilding::IsConstruction(*OtherRow) || Building->GetShip() != Result.Ship)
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

	Result.Problem = Check(Character, Row, Result.Location, Result.Yaw, Result.Ship);
	return Result;
}

FString FOWGPlacement::Check(const AOWGCharacter& Character, const FOWGBuildableRow& Row, const FVector& Location, float Yaw,
	const AOWGShip* Ship)
{
	const FVector HalfSize = GetHalfSize(Row);
	const double Reach = OWGSettings::Get(TEXT("BuildReachMeters")) * 100.0 + FMath::Max(HalfSize.X, HalfSize.Y);
	if (FVector::Dist(Location, Character.GetActorLocation()) > Reach)
	{
		return TEXT("Das ist zu weit weg.");
	}

	if (FVector::Dist2D(Location, OWGBiomeMap::Wrap(Location)) > 1.0)
	{
		return TEXT("Hier läuft die Welt zusammen. Bau ein paar Schritte weiter.");
	}

	const UWorld* World = Character.GetWorld();
	const FQuat Turn = FRotator(0.0, Yaw, 0.0).Quaternion();
	const FVector Center = Location + FVector(0.0, 0.0, HalfSize.Z);

	// Worauf steht es, und reicht der Halt der Nachbarn noch?
	const bool bOnTerrain = !Ship && IsOnTerrain(World, Row, Location, Yaw);
	if (Row.Function == EOWGBuildFunction::Helm && !Ship)
	{
		return TEXT("Ein Steuerruder gehört auf ein Schiff. Leg zuerst einen Kiel ins Wasser.");
	}
	if (Ship)
	{
		if (Ship->IsMoving())
		{
			return TEXT("Halte das Schiff erst an.");
		}
		if (Ship->GetParts().Num() >= int32(OWGSettings::Get(TEXT("ShipMaxParts"))))
		{
			return TEXT("Mehr trägt dieser Kiel nicht.");
		}
		const FVector Local = Ship->GetActorTransform().InverseTransformPosition(Location);
		const FVector Turned = FRotator(0.0, Yaw - Ship->GetActorRotation().Yaw, 0.0).RotateVector(FVector(HalfSize.X, HalfSize.Y, 0.0));
		const FVector Mirrored = FRotator(0.0, Yaw - Ship->GetActorRotation().Yaw, 0.0).RotateVector(FVector(HalfSize.X, -HalfSize.Y, 0.0));
		const double Overhang = OWGSettings::Get(TEXT("ShipOverhangMeters")) * 100.0;
		const FVector Hull = GetHalfSize(*Ship->GetRow());
		if (FMath::Abs(Local.X) + FMath::Max(FMath::Abs(Turned.X), FMath::Abs(Mirrored.X)) > Hull.X + Overhang
			|| FMath::Abs(Local.Y) + FMath::Max(FMath::Abs(Turned.Y), FMath::Abs(Mirrored.Y)) > Hull.Y + Overhang)
		{
			return TEXT("Das ragt zu weit über das Schiff hinaus.");
		}
	}
	if (!bOnTerrain && AOWGBuilding::NeedsSupport(Row) && !AOWGBuilding::IsFloating(Row))
	{
		const OWGStability::FPart Part = AOWGBuilding::MakePart(Row, Location, Yaw, false);
		bool bTouches = false;
		double Support = 0.0;
		for (TActorIterator<AOWGBuilding> It(World); It; ++It)
		{
			if (!It->GetRow() || It->GetShip() != Ship || FVector::Dist(It->GetActorLocation(), Location) > 3000.0)
			{
				continue;
			}
			const OWGStability::FPart Neighbor = It->GetPart();
			if (Neighbor.bCarries && OWGStability::Touches(Neighbor.Box, Part.Box))
			{
				bTouches = true;
				Support = FMath::Max(Support, OWGStability::GetSupportFrom(Neighbor, It->GetSupport(), Part));
			}
		}
		if (!bTouches)
		{
			return TEXT("Das hängt in der Luft.");
		}
		if (Support <= 0.0)
		{
			return TEXT("Das würde einstürzen. Stütze es ab, zum Beispiel mit Pfosten.");
		}
	}

	if (Row.bGroundOnly && !bOnTerrain)
	{
		return TEXT("Das muss auf dem Erdboden stehen, kein Boden aus Bauteilen hält es.");
	}
	if (Row.bHot)
	{
		// Was heiss wird, darf nicht auf Holz stehen. Es zaehlt nur, was direkt darunter liegt.
		constexpr double Gap = 15.0;
		const OWGStability::FPart Hot = AOWGBuilding::MakePart(Row, Location, Yaw, false);
		for (TActorIterator<AOWGBuilding> It(World); It; ++It)
		{
			const FOWGBuildableRow* Floor = It->GetRow();
			if (Floor && Floor->Flammability > 0.f && FMath::Abs(It->GetActorLocation().Z + Floor->SizeZ * 100.0 - Location.Z) < Gap
				&& OWGStability::Touches(It->GetPart().Box, Hot.Box))
			{
				return FString::Printf(TEXT("%s ist aus Holz und würde Feuer fangen. Leg zuerst einen Steinboden."), *Floor->DisplayName);
			}
		}
	}

	const double WaterDepth = OWGLand::GetWaterDepth(Location.X, Location.Y);
	if (Row.Function == EOWGBuildFunction::Keel && AOWGShip::GetLeastDepth(Row, Location, Yaw) < OWGLand::SwimDepth)
	{
		return TEXT("Ein Kiel braucht überall unter sich mindestens 1,3 m Wasser.");
	}
	if (AOWGBuilding::IsFloating(Row) && (WaterDepth < OWGLand::SwimDepth || FMath::Abs(Location.Z - GetFloatHeight(Row, Location)) > 20.0))
	{
		return TEXT("Boote baust du im Wasser, das mindestens 1,3 m tief ist.");
	}
	if (Row.Function == EOWGBuildFunction::Field && (!bOnTerrain || WaterDepth > 0.0))
	{
		return TEXT("Hier lässt sich kein Acker anlegen.");
	}
	if (WaterDepth > 50.0 && Location.Z < 0.0 && !Ship && !AOWGBuilding::IsFloating(Row) && !AOWGBuilding::IsConstruction(Row))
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
	// Der Boden ist uneben. Haeuser duerfen darin stecken, sonst liesse sich am Hang nie bauen, nur ganz versenken gilt nicht.
	const double Top = Location.Z + HalfSize.Z * 2.0;
	if (bOnTerrain && Top < OWGLand::GetHeight(Location.X, Location.Y) - 20.0 && OWGLand::GetDepth(Character.GetActorLocation()) < 0.0)
	{
		return TEXT("Das steckt ganz im Boden.");
	}
	for (TActorIterator<AOWGTestArena> It(World); It; ++It)
	{
		Params.AddIgnoredActor(*It);
	}
	for (TActorIterator<AOWGTerrainChunk> It(World); It; ++It)
	{
		if (FVector::Dist(It->GetActorLocation(), Location) < 3000.0)
		{
			Params.AddIgnoredActor(*It);
		}
	}
	if (World->OverlapAnyTestByObjectType(Center + FVector(0.0, 0.0, 3.0), Turn, Obstacles,
		FCollisionShape::MakeBox(Box), Params))
	{
		return TEXT("Hier steht etwas im Weg. Rode erst Bäume und Felsen.");
	}
	return FString();
}
