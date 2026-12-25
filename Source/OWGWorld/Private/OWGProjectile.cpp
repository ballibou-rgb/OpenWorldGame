#include "OWGProjectile.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "OWGDataRows.h"
#include "UObject/ConstructorHelpers.h"

TFunction<void(AOWGProjectile&, const FHitResult&)> AOWGProjectile::OnImpact;

AOWGProjectile::AOWGProjectile()
{
	bReplicates = true;
	SetReplicateMovement(true);
	InitialLifeSpan = 8.f;
	DamageType = EOWGDamageType::Pierce;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(6.f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	RootComponent = Collision;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(RootComponent);
	Mesh->SetStaticMesh(Cylinder.Object);
	Mesh->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
	Mesh->SetRelativeScale3D(FVector(0.04f, 0.04f, 0.8f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->bRotationFollowsVelocity = true;
	Movement->ProjectileGravityScale = 0.6f;
}

void AOWGProjectile::InitProjectile(APawn* InShooter, const FVector& Velocity)
{
	Shooter = InShooter;
	Movement->Velocity = Velocity;
	Collision->IgnoreActorWhenMoving(InShooter, true);
	Collision->OnComponentHit.AddDynamic(this, &AOWGProjectile::HandleHit);
}

void AOWGProjectile::HandleHit(UPrimitiveComponent*, AActor*, UPrimitiveComponent*, FVector, const FHitResult& Hit)
{
	if (bLanded || !HasAuthority())
	{
		return;
	}
	bLanded = true;
	if (OnImpact)
	{
		OnImpact(*this, Hit);
	}
	Destroy();
}
