#include "OWGAnimal.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "UObject/ConstructorHelpers.h"

AOWGAnimal::AOWGAnimal()
{
	PrimaryActorTick.bCanEverTick = true;
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AutoPossessAI = EAutoPossessAI::Disabled;

	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bRunPhysicsWithNoController = true;
	Movement->bOrientRotationToMovement = true;
	Movement->RotationRate = FRotator(0.f, 360.f, 0.f);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(RootComponent);
	Body->SetStaticMesh(Sphere.Object);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AOWGAnimal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGAnimal, Type);
}

const FOWGAnimalRow* AOWGAnimal::GetRow() const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGAnimalRow>(Data.Animals, Type);
}

void AOWGAnimal::InitAnimal(FName InType)
{
	Type = InType;
	Health = GetRow()->Health;
	OnRep_Type();
}

void AOWGAnimal::OnRep_Type()
{
	const FOWGAnimalRow* Row = GetRow();
	if (!Row)
	{
		return;
	}

	const float HalfHeight = Row->Size * 50.f;
	GetCapsuleComponent()->SetCapsuleSize(HalfHeight * 0.8f, HalfHeight);
	Body->SetRelativeScale3D(FVector(Row->Size * 1.4f, Row->Size * 0.7f, Row->Size));
	GetCharacterMovement()->MaxWalkSpeed = Row->Speed;

	if (GetNetMode() != NM_DedicatedServer)
	{
		if (UMaterialInstanceDynamic* Material = Body->CreateAndSetMaterialInstanceDynamic(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(FColor::FromHex(Row->Color)));
		}
	}
}

bool AOWGAnimal::ApplyHit(int32 Damage)
{
	Health -= Damage;
	AngryUntil = GetWorld()->GetTimeSeconds() + 20.0;
	return Health <= 0;
}

APawn* AOWGAnimal::FindNearestPlayer(double& OutDistance) const
{
	APawn* Nearest = nullptr;
	OutDistance = TNumericLimits<double>::Max();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr;
		if (Pawn)
		{
			const double Distance = FVector::Dist(Pawn->GetActorLocation(), GetActorLocation());
			if (Distance < OutDistance)
			{
				Nearest = Pawn;
				OutDistance = Distance;
			}
		}
	}
	return Nearest;
}

void AOWGAnimal::Think()
{
	constexpr double SleepDistance = 16000.0; // weiter weg sieht das Tier niemand
	constexpr double HuntDistance = 1500.0;
	constexpr double FleeDistance = 900.0;
	constexpr double RoamRadius = 2500.0;
	constexpr double TamedRadius = 500.0;

	const FOWGAnimalRow* Row = GetRow();
	const double Now = GetWorld()->GetTimeSeconds();
	double Distance = 0.0;
	APawn* Player = FindNearestPlayer(Distance);

	const bool bAwake = Player && Distance < SleepDistance;
	GetCharacterMovement()->SetComponentTickEnabled(bAwake);
	if (!bAwake)
	{
		MoveDirection = FVector::ZeroVector;
		return;
	}

	const FVector ToPlayer = (Player->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector ToHome = Home - GetActorLocation();
	const bool bDangerous = !IsTamed() && Row->Damage > 0;
	const bool bFarFromHome = ToHome.Size2D() > RoamRadius * 1.5;

	if (bDangerous && !bFarFromHome && (Distance < HuntDistance || Now < AngryUntil))
	{
		const double Reach = 130.0 + Row->Size * 70.0;
		MoveDirection = Distance > Reach * 0.7 ? ToPlayer : FVector::ZeroVector;
		if (Distance < Reach && Now >= NextAttackTime)
		{
			NextAttackTime = Now + 1.5;
			Player->TakeDamage(float(Row->Damage), FDamageEvent(), nullptr, this);
		}
		return;
	}

	const bool bShy = !IsTamed() && (Row->Category == EOWGAnimalCategory::Game || Row->Category == EOWGAnimalCategory::Aquatic);
	if (!bFarFromHome && !bDangerous && !IsTamed() && ((bShy && Distance < FleeDistance) || Now < AngryUntil))
	{
		MoveDirection = ToPlayer * -1.0;
		return;
	}

	if (ToHome.Size2D() > (IsTamed() ? TamedRadius : RoamRadius))
	{
		MoveDirection = ToHome.GetSafeNormal2D();
	}
	else if (Now >= WanderUntil)
	{
		// Abwechselnd stehen und gemaechlich umherlaufen
		WanderUntil = Now + FMath::FRandRange(3.0, 8.0);
		const FRotator Heading(0.0, FMath::FRandRange(0.0, 360.0), 0.0);
		MoveDirection = FMath::RandBool() ? FVector::ZeroVector : Heading.Vector() * 0.3;
	}
}

void AOWGAnimal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}

	ThinkIn -= DeltaSeconds;
	if (ThinkIn <= 0.f)
	{
		ThinkIn = 0.5f;
		Think();
	}
	if (!MoveDirection.IsNearlyZero())
	{
		AddMovementInput(MoveDirection);
	}
}
