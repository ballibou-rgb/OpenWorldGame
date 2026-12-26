#include "OWGShip.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "OWGBiomeMap.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGLand.h"

AOWGShip::AOWGShip()
{
	// Zuerst das Schiff, dann die Personen darauf. Sonst hinken sie immer ein Bild hinterher.
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bHighPriority = true;
	NetDormancy = DORM_Awake;
	SetNetUpdateFrequency(15.f);
	// Weiter sichtbar als seine Teile, damit nie ein Dach ohne Schiff auf dem Wasser steht
	constexpr float CullMeters = 400.f;
	SetNetCullDistanceSquared(FMath::Square(CullMeters * 100.f));
}

void AOWGShip::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGShip, Course);
}

TArray<AOWGBuilding*> AOWGShip::GetParts() const
{
	TArray<AActor*> Attached;
	GetAttachedActors(Attached);
	TArray<AOWGBuilding*> Parts;
	for (AActor* Actor : Attached)
	{
		if (AOWGBuilding* Part = Cast<AOWGBuilding>(Actor))
		{
			Parts.Add(Part);
		}
	}
	return Parts;
}

void AOWGShip::Steer(AActor* NewHelmsman, float NewThrottle, float NewTurn)
{
	Helmsman = NewHelmsman;
	Throttle = FMath::Clamp(NewThrottle, -1.f, 1.f);
	Turn = FMath::Clamp(NewTurn, -1.f, 1.f);
}

bool AOWGShip::IsMoving() const
{
	return FMath::Abs(Course.Speed) > 5.f || FMath::Abs(Course.TurnRate) > 0.5f;
}

void AOWGShip::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority())
	{
		Sail(DeltaSeconds);
	}
	else
	{
		Follow(DeltaSeconds);
	}
}

void AOWGShip::Sail(float DeltaSeconds)
{
	if (!Helmsman.IsValid())
	{
		Throttle = 0.f;
		Turn = 0.f;
	}
	const FOWGBuildableRow* Row = GetRow();
	if (!Row || (Throttle == 0.f && Turn == 0.f && Course.Speed == 0.f && Course.TurnRate == 0.f))
	{
		return;
	}
	const float FullSpeed = Row->Speed;
	const float Wanted = Throttle >= 0.f ? Throttle * FullSpeed : Throttle * FullSpeed * OWGSettings::Get(TEXT("ShipReverseShare"));
	Course.Speed = float(FMath::FInterpConstantTo(Course.Speed, Wanted, DeltaSeconds, OWGSettings::Get(TEXT("ShipAcceleration")) * 100.f));
	// In voller Fahrt lenkt es am besten, mit Rudern dreht es auch auf der Stelle ein wenig.
	constexpr float LeastTurn = 0.3f;
	const float Grip = FMath::Clamp<float>(FMath::Abs(Course.Speed) / FMath::Max(1.f, FullSpeed), LeastTurn, 1.f);
	Course.TurnRate = Turn * Grip * OWGSettings::Get(TEXT("ShipTurnDegrees"));

	const float Yaw = float(GetActorRotation().Yaw) + Course.TurnRate * DeltaSeconds;
	const FRotator Heading(0.0, Yaw, 0.0);
	const FVector Location = GetActorLocation() + Heading.Vector() * (Course.Speed * DeltaSeconds);
	if (IsBlocked(Location, Yaw))
	{
		Course.Speed = 0.f;
		Course.TurnRate = 0.f;
	}
	else
	{
		SetActorLocationAndRotation(Location, Heading);
	}
	Course.Location = GetActorLocation();
	Course.Yaw = float(GetActorRotation().Yaw);
	SetPlace(Course.Location, Course.Yaw);
	bUnsaved = true;
}

void AOWGShip::OnRep_Course()
{
	// Neu im Blick oder weit daneben: sofort dorthin, statt ueber das Meer zu gleiten
	constexpr double Snap = 1000.0;
	if (FVector::Dist(GetActorLocation(), Course.Location) > Snap)
	{
		SetActorLocationAndRotation(Course.Location, FRotator(0.0, Course.Yaw, 0.0));
	}
}

void AOWGShip::Follow(float DeltaSeconds)
{
	if (Course.Location.IsZero())
	{
		return; // noch nie gefahren, seit der Server laeuft
	}
	// Das Ziel laeuft nach der letzten Nachricht weiter. Das sichtbare Schiff faehrt mit und gleicht den Rest weich aus.
	constexpr float Catch = 4.f;
	Course.Yaw += Course.TurnRate * DeltaSeconds;
	const FVector Step = FRotator(0.0, Course.Yaw, 0.0).Vector() * (Course.Speed * DeltaSeconds);
	Course.Location = Course.Location + Step;
	const FRotator Turned = GetActorRotation() + FRotator(0.0, Course.TurnRate * DeltaSeconds, 0.0);
	SetActorLocationAndRotation(FMath::VInterpTo(GetActorLocation() + Step, Course.Location, DeltaSeconds, Catch),
		FMath::RInterpTo(Turned, FRotator(0.0, Course.Yaw, 0.0), DeltaSeconds, Catch));
}

double AOWGShip::GetLeastDepth(const FOWGBuildableRow& Row, const FVector& Location, float Yaw)
{
	const FRotator Heading(0.0, Yaw, 0.0);
	double Least = TNumericLimits<double>::Max();
	for (const double Along : { -1.0, -0.5, 0.0, 0.5, 1.0 })
	{
		for (const double Side : { -1.0, 1.0 })
		{
			const FVector Point = Location + Heading.RotateVector(FVector(Along * Row.SizeX * 50.0, Side * Row.SizeY * 50.0, 0.0));
			Least = FMath::Min(Least, OWGLand::GetWaterDepth(Point.X, Point.Y));
		}
	}
	return Least;
}

bool AOWGShip::HitsBuilding(const FVector& Location, float Yaw) const
{
	constexpr double Slack = 20.0;
	const FOWGBuildableRow* Row = GetRow();
	const FVector Half(Row->SizeX * 50.0 - Slack, Row->SizeY * 50.0 - Slack, Row->SizeZ * 50.0);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Location + FVector(0.0, 0.0, Half.Z), FRotator(0.0, Yaw, 0.0).Quaternion(),
		FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeBox(Half), FCollisionQueryParams());
	return Overlaps.ContainsByPredicate([this](const FOverlapResult& Overlap)
	{
		const AOWGBuilding* Building = Cast<AOWGBuilding>(Overlap.GetActor());
		const FOWGBuildableRow* Other = Building ? Building->GetRow() : nullptr;
		// Treibende Beute schiebt man beiseite.
		return Other && Building->GetShip() != this && AOWGBuilding::NeedsSupport(*Other);
	});
}

bool AOWGShip::IsBlocked(const FVector& Location, float Yaw) const
{
	constexpr double EdgeMargin = 2500.0;
	const FVector Old = GetActorLocation();
	const float OldYaw = float(GetActorRotation().Yaw);
	// Ueber den Rand der Karte koennen nur die fertigen Boote. Ein ganzes Schiff samt Leuten umzusetzen ist noch nicht gebaut.
	const double Edge = OWGBiomeMap::GetHalfSize() - EdgeMargin;
	const double Outside = FMath::Max(FMath::Abs(Location.X), FMath::Abs(Location.Y));
	if (Outside > Edge && Outside > FMath::Max(FMath::Abs(Old.X), FMath::Abs(Old.Y)))
	{
		return true;
	}
	const double Depth = GetLeastDepth(*GetRow(), Location, Yaw);
	if (Depth < OWGSettings::Get(TEXT("ShipDraftMeters")) * 100.0 && Depth < GetLeastDepth(*GetRow(), Old, OldYaw))
	{
		return true;
	}
	return HitsBuilding(Location, Yaw) && !HitsBuilding(Old, OldYaw);
}
