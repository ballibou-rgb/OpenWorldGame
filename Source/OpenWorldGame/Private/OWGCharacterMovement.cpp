#include "OWGCharacterMovement.h"

#include "Components/CapsuleComponent.h"
#include "OWGBuilding.h"
#include "OWGCharacter.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"

FVector UOWGCharacterMovement::GetFeet() const
{
	return UpdatedComponent->GetComponentLocation() - FVector(0.0, 0.0, CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector UOWGCharacterMovement::GetLadderDirection() const
{
	const AOWGBuilding* Ladder = UpdatedComponent && CharacterOwner ? AOWGBuilding::FindLadder(GetWorld(), GetFeet()) : nullptr;
	return Ladder ? (Ladder->GetActorLocation() - GetFeet()).GetSafeNormal2D() : FVector::ZeroVector;
}

void UOWGCharacterMovement::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	const AOWGCharacter* Climber = Cast<AOWGCharacter>(CharacterOwner);
	if (!Climber || !UpdatedComponent)
	{
		return;
	}
	const FVector Feet = GetFeet();
	const AOWGBuilding* Ladder = Climber->IsOnFoot() ? AOWGBuilding::FindLadder(GetWorld(), Feet) : nullptr;
	if (!Ladder)
	{
		if (IsClimbing())
		{
			SetMovementMode(MOVE_Falling);
		}
		return;
	}

	const double Above = Feet.Z - Ladder->GetActorLocation().Z;
	if (IsClimbing())
	{
		// Unten angekommen
		if (Above < 15.0 && Acceleration.Z < 0.0)
		{
			SetMovementMode(MOVE_Falling);
		}
		return;
	}
	const bool bTowards = FVector::DotProduct(Acceleration.GetSafeNormal2D(), (Ladder->GetActorLocation() - Feet).GetSafeNormal2D()) > 0.5;
	// Oben auf dem naechsten Stockwerk soll niemand wieder haengen bleiben, der nur an der Leiter vorbeigeht.
	const bool bBelowTop = Above < Ladder->GetRow()->SizeZ * 100.0 - 60.0;
	const bool bCatches = MovementMode == MOVE_Falling && Velocity.Z < -200.0;
	if ((bTowards && bBelowTop) || bCatches)
	{
		MaxFlySpeed = OWGSettings::Get(TEXT("ClimbMetersPerSecond")) * 100.f;
		BrakingDecelerationFlying = 2000.f;
		Velocity = FVector::ZeroVector;
		SetMovementMode(MOVE_Flying);
	}
}
