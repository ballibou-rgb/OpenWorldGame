#include "OWGAnimal.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/DateTime.h"
#include "Net/UnrealNetwork.h"
#include "OWGDataRows.h"
#include "OWGDataSubsystem.h"
#include "OWGLand.h"
#include "OWGSurface.h"
#include "UObject/ConstructorHelpers.h"

TFunction<void(AOWGAnimal&, AActor&)> AOWGAnimal::OnStrike;
TFunction<void(AOWGAnimal&, AActor&)> AOWGAnimal::OnAlert;
TFunction<AActor*(AOWGAnimal&)> AOWGAnimal::FindPrey;
TFunction<float(const APawn&)> AOWGAnimal::GetScent;
float AOWGAnimal::HuntFactor = 1.f;
bool AOWGAnimal::bRuttingSeason = false;
TFunction<bool(const FOWGAnimalRow&)> AOWGAnimal::IsAbroad;
TFunction<APawn*(const FGuid&)> AOWGAnimal::FindOwnerPawn;
TFunction<float(const APawn&)> AOWGAnimal::GetSneakFactor;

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

	Look = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Look"));
	Look->SetupAttachment(RootComponent);
	Look->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Look->SetVisibility(false);
}

void AOWGAnimal::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AOWGAnimal, Type);
	DOREPLIFETIME(AOWGAnimal, Growth);
}

const FOWGAnimalRow* AOWGAnimal::GetRow() const
{
	const UOWGDataSubsystem& Data = UOWGDataSubsystem::Get();
	return Data.Find<FOWGAnimalRow>(Data.Animals, Type);
}

void AOWGAnimal::InitAnimal(FName InType, int64 InBornAt)
{
	Type = InType;
	BornAt = InBornAt;
	Growth = 0.f;
	UpdateGrowth();
	Health = GetMaxHealth();
	OnRep_Type();
}

void AOWGAnimal::UpdateGrowth()
{
	const float GrowSeconds = GetRow()->GrowUpMinutes * 60.f * OWGSettings::Get(TEXT("AnimalGrowFactor"));
	const float Age = float(FDateTime::UtcNow().ToUnixTimestamp() - BornAt);
	const float NewGrowth = GrowSeconds > 0.f ? FMath::Clamp(Age / GrowSeconds, 0.f, 1.f) : 1.f;
	if (NewGrowth == Growth)
	{
		return;
	}
	const float OldSize = GetCurrentSize();
	const int32 OldMaxHealth = GetMaxHealth();
	Growth = NewGrowth;
	Health += GetMaxHealth() - OldMaxHealth;
	if (HasActorBegunPlay())
	{
		// Anheben, bevor der Koerper waechst, sonst steckt er im Boden.
		AddActorWorldOffset(FVector(0.0, 0.0, (GetCurrentSize() - OldSize) * 50.0));
		OnRep_Type();
	}
}

float AOWGAnimal::GetCurrentSize() const
{
	const float BirthSize = OWGSettings::Get(TEXT("AnimalBirthSize"));
	return GetRow()->Size * (BirthSize + (1.f - BirthSize) * Growth);
}

int32 AOWGAnimal::GetMaxHealth() const
{
	const FOWGAnimalRow* Row = GetRow();
	return FMath::Max(1, FMath::RoundToInt32(Row->Health * GetCurrentSize() / Row->Size));
}

bool AOWGAnimal::IsYoung() const
{
	return Growth < OWGSettings::Get(TEXT("AnimalYoungBelow"));
}

FString AOWGAnimal::GetDisplayName() const
{
	return IsYoung() ? GetRow()->DisplayName + TEXT(" (Jungtier)") : GetRow()->DisplayName;
}

void AOWGAnimal::OnRep_Type()
{
	const FOWGAnimalRow* Row = GetRow();
	if (!Row)
	{
		return;
	}

	const float Size = GetCurrentSize();
	const float HalfHeight = Size * 50.f;
	GetCapsuleComponent()->SetCapsuleSize(HalfHeight * 0.8f, HalfHeight);
	Body->SetRelativeScale3D(FVector(Size * 1.4f, Size * 0.7f, Size));
	GetCharacterMovement()->MaxWalkSpeed = Row->Speed;
	if (Row->FlyHeight > 0.f)
	{
		GetCharacterMovement()->DefaultLandMovementMode = MOVE_Flying;
		GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		GetCharacterMovement()->MaxFlySpeed = Row->Speed;
	}
	// Wassertiere stehen auf der Schwimmhoehe, zu sehen ist nur der Ruecken.
	const double Sunk = Row->Category == EOWGAnimalCategory::Aquatic ? FMath::Max(0.0, Size * 70.0 - OWGLand::SwimDepth) : 0.0;
	Body->SetRelativeLocation(FVector(0.0, 0.0, -Sunk));

	if (GetNetMode() != NM_DedicatedServer)
	{
		OWGSurface::SetColor(*Body, Row->Color);
		// Das Modell ist so gross wie ein ausgewachsenes Tier und steht auf seinem Nullpunkt.
		if (UStaticMesh* Model = OWGSurface::FindProp(FName(*(TEXT("Animal_") + Type.ToString())), FName()))
		{
			const double Share = Size / FMath::Max(0.01f, Row->Size);
			Look->SetStaticMesh(Model);
			Look->SetRelativeScale3D(FVector(Share, Share, Share));
			Look->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight - Sunk));
			Look->SetVisibility(true);
			Body->SetVisibility(false);
		}
	}
}

double AOWGAnimal::GetTimeNow() const
{
	return GetWorld()->GetTimeSeconds();
}

bool AOWGAnimal::ApplyHit(int32 Damage, AActor* Attacker)
{
	Health -= Damage;
	AngryUntil = GetTimeNow() + 20.0;
	Trust = 0.f;
	if (Attacker)
	{
		Enemy = Attacker;
	}
	return Health <= 0;
}

void AOWGAnimal::GainTrust(float Amount)
{
	Trust += Amount;
	Enemy = nullptr;
	AngryUntil = 0.0;
}

void AOWGAnimal::Assist(AActor* Target)
{
	if (IsTamed() && bFollowing && !IsYoung() && Target != this)
	{
		Enemy = Target;
	}
}

int32 AOWGAnimal::GetStrikeDamage() const
{
	const int32 Own = GetRow()->Damage;
	return IsTamed() ? FMath::Max(Own, FMath::RoundToInt32(GetCurrentSize() * OWGSettings::Get(TEXT("PetDamagePerMeter")))) : Own;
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
			const ACharacter* Character = Cast<ACharacter>(Pawn);
			const bool bSneaking = Character && Character->GetCharacterMovement()->IsCrouching();
			const double Distance = FVector::Dist(Pawn->GetActorLocation(), GetActorLocation()) / (bSneaking ? FMath::Max(0.05f, OWGSettings::Get(TEXT("SneakSight")) * (GetSneakFactor ? GetSneakFactor(*Pawn) : 1.f)) : 1.f) / (GetScent ? FMath::Max(0.1f, GetScent(*Pawn)) : 1.f);
			if (Distance < OutDistance)
			{
				Nearest = Pawn;
				OutDistance = Distance;
			}
		}
	}
	return Nearest;
}

bool AOWGAnimal::ChaseEnemy()
{
	constexpr double GiveUpDistance = 3500.0;
	AActor* Target = Enemy.Get();
	const double Distance = IsValid(Target) ? FVector::Dist(Target->GetActorLocation(), GetActorLocation()) : GiveUpDistance;
	if (Distance >= GiveUpDistance)
	{
		Enemy = nullptr;
		return false;
	}

	const double Reach = 130.0 + GetCurrentSize() * 70.0;
	MoveDirection = Distance > Reach * 0.7 ? (Target->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (Distance < Reach && GetTimeNow() >= NextAttackTime)
	{
		NextAttackTime = GetTimeNow() + 1.5;
		if (OnStrike)
		{
			OnStrike(*this, *Target);
		}
	}
	return true;
}

void AOWGAnimal::FollowOwner(const APawn& OwnerPawn)
{
	constexpr double NearDistance = 300.0;
	constexpr double LostDistance = 4000.0;

	const FVector ToOwner = OwnerPawn.GetActorLocation() - GetActorLocation();
	Home = OwnerPawn.GetActorLocation();
	// Auch ein langsames Tier haelt mit seinem Menschen Schritt.
	GetCharacterMovement()->MaxWalkSpeed = FMath::Max(GetRow()->Speed, OWGSettings::Get(TEXT("WalkSpeed")) * 1.1f);
	if (ToOwner.Size() > LostDistance)
	{
		// Zu weit zurueckgeblieben, etwa an einem Fluss oder im Tunnel: aufschliessen.
		TeleportTo(OwnerPawn.GetActorLocation() - OwnerPawn.GetActorForwardVector() * 250.0 + FVector(0.0, 0.0, 50.0), GetActorRotation());
		return;
	}
	MoveDirection = ToOwner.Size2D() > NearDistance ? ToOwner.GetSafeNormal2D() : FVector::ZeroVector;
}

void AOWGAnimal::Think()
{
	constexpr double SleepDistance = 16000.0; // weiter weg sieht das Tier niemand
	constexpr double HuntDistance = 1500.0;
	constexpr double FleeDistance = 900.0;
	constexpr double RoamRadius = 2500.0;
	constexpr double TamedRadius = 500.0;

	const FOWGAnimalRow* Row = GetRow();
	const double Now = GetTimeNow();
	double Distance = 0.0;
	APawn* Player = FindNearestPlayer(Distance);

	// Nachttiere sind tagsueber weg, Winterschlaefer im Winter. Zahme bleiben immer da.
	const bool bAbroad = IsTamed() || !IsAbroad || IsAbroad(*Row);
	if (bAbroad == IsHidden())
	{
		SetActorHiddenInGame(!bAbroad);
		SetActorEnableCollision(bAbroad);
	}
	if (!bAbroad)
	{
		GetCharacterMovement()->SetComponentTickEnabled(false);
		MoveDirection = FVector::ZeroVector;
		Enemy = nullptr;
		return;
	}

	// Hier zaehlt die echte Entfernung, sonst erstarrten Tiere vor Schleichenden.
	const bool bAwake = Player && FVector::Dist(Player->GetActorLocation(), GetActorLocation()) < SleepDistance;
	GetCharacterMovement()->SetComponentTickEnabled(bAwake);
	if (!bAwake || Now < HeldUntil || Now < StunnedUntil)
	{
		MoveDirection = FVector::ZeroVector;
		return;
	}

	if (IsTamed())
	{
		if (ChaseEnemy())
		{
			return;
		}
		if (Health < GetMaxHealth() && Now > AngryUntil)
		{
			Regenerated += OWGSettings::Get(TEXT("PetRegen")) * 0.5f; // Think laeuft zweimal pro Sekunde
			const int32 Healed = int32(Regenerated);
			Regenerated -= Healed;
			Health = FMath::Min(Health + Healed, GetMaxHealth());
		}
		const APawn* OwnerPawn = bFollowing && FindOwnerPawn ? FindOwnerPawn(OwnerCharacter) : nullptr;
		if (OwnerPawn)
		{
			FollowOwner(*OwnerPawn);
			return;
		}
	}

	const FVector ToHome = Home - GetActorLocation();
	const bool bFarFromHome = ToHome.Size2D() > RoamRadius * 1.5;
	if (!IsTamed() && !bFarFromHome)
	{
		// Hirsche sind nur in der Brunft gefaehrlich, sonst laufen sie weg. Der Elch wehrt sich immer.
		const bool bDangerous = Row->Damage > 0 && !IsYoung() && (!Row->bRutting || bRuttingSeason || Row->bOnlyWhenAttacked);
		if (Now < ScaredUntil && Player)
		{
			MoveDirection = (GetActorLocation() - Player->GetActorLocation()).GetSafeNormal2D();
			return;
		}
		if (bDangerous)
		{
			// Wer schon einmal gefuettert hat, wird nicht mehr gejagt.
			const bool bProvoked = !Row->bOnlyWhenAttacked || (Row->bRutting && bRuttingSeason);
			if (!Enemy.IsValid() && bProvoked && Distance < HuntDistance * HuntFactor && Trust <= 0.f)
			{
				Enemy = Player;
				if (OnAlert)
				{
					OnAlert(*this, *Player);
				}
			}
			// Kein Mensch in Sicht: Hunger auf Wild
			if (!Enemy.IsValid() && Row->Category == EOWGAnimalCategory::Predator && !Row->bHuman && FindPrey && Now >= NextHuntTime)
			{
				NextHuntTime = Now + FMath::FRandRange(20.0, 50.0) / HuntFactor;
				Enemy = FindPrey(*this);
			}
			if (ChaseEnemy())
			{
				return;
			}
		}
		else if (Now > AngryUntil)
		{
			Enemy = nullptr; // Der Schreck ist vergessen.
		}
		const bool bShy = IsYoung() || Row->Category == EOWGAnimalCategory::Game || Row->Category == EOWGAnimalCategory::Aquatic;
		// Wer Vertrauen gefasst hat, laeuft nicht mehr weg.
		if (!bDangerous && ((bShy && Distance < FleeDistance && Trust <= 0.f) || Now < AngryUntil))
		{
			const AActor* Threat = Enemy.IsValid() ? Enemy.Get() : Player;
			MoveDirection = (GetActorLocation() - Threat->GetActorLocation()).GetSafeNormal2D();
			return;
		}
	}
	else if (bFarFromHome)
	{
		Enemy = nullptr;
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
		MoveDirection = FMath::RandBool() || Trust > 0.f ? FVector::ZeroVector : Heading.Vector() * 0.3;
	}
}

void AOWGAnimal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasAuthority())
	{
		return;
	}

	if (Growth < 1.f && GetWorld()->GetTimeSeconds() >= NextGrowthCheck)
	{
		NextGrowthCheck = GetWorld()->GetTimeSeconds() + 60.0;
		UpdateGrowth();
	}

	ThinkIn -= DeltaSeconds;
	if (ThinkIn <= 0.f)
	{
		ThinkIn = 0.5f;
		Think();
	}
	FVector Direction = MoveDirection;
	const float FlyHeight = GetRow()->FlyHeight;
	if (FlyHeight > 0.f && !IsHidden())
	{
		// Ueber dem Boden bleiben, auch wenn das Land steigt. Zahme kommen herunter.
		const FVector Location = GetActorLocation();
		const double Wanted = OWGLand::GetStandHeight(Location.X, Location.Y) + (IsTamed() ? 100.0 : FlyHeight * 100.0);
		Direction.Z = FMath::Clamp((Wanted - Location.Z) / 200.0, -1.0, 1.0);
	}
	if (!Direction.IsNearlyZero())
	{
		AddMovementInput(Direction);
	}
}
