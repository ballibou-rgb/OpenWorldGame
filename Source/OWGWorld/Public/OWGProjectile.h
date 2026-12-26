#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Templates/Function.h"
#include "OWGProjectile.generated.h"

class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;
enum class EOWGDamageType : uint8;

/** Pfeil, Bolzen oder geworfene Waffe. Fliegt auf dem Server, die Clients sehen die Flugbahn. */
UCLASS()
class OWGWORLD_API AOWGProjectile : public AActor
{
	GENERATED_BODY()

public:
	AOWGProjectile();

	/** Nur Server, vor FinishSpawning */
	void InitProjectile(APawn* InShooter, const FVector& Velocity);

	/** Setzt der GameMode: Was passiert beim Einschlag? */
	static TFunction<void(AOWGProjectile&, const FHitResult&)> OnImpact;

	// --- Nur Server
	TWeakObjectPtr<APawn> Shooter;
	float Damage = 0.f;
	EOWGDamageType DamageType;
	float Knockback = 0.f;
	float Venom = 0.f;
	bool bIncendiary = false;
	bool bBarbed = false;
	bool bSmoke = false;
	/** Fertigkeit, die ein Treffer uebt */
	FName Skill;
	/** Geworfene Waffe, die man wieder aufheben kann. None bei Pfeilen. */
	FName Thrown;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY()
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY()
	TObjectPtr<UProjectileMovementComponent> Movement;

	bool bLanded = false;
};
