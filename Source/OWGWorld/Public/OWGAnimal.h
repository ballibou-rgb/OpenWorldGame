#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OWGAnimal.generated.h"

class UStaticMeshComponent;
struct FOWGAnimalRow;

/** Tier oder Boss. Das Verhalten folgt aus der Kategorie in Animals.json und laeuft nur auf dem Server. */
UCLASS()
class OWGWORLD_API AOWGAnimal : public ACharacter
{
	GENERATED_BODY()

public:
	AOWGAnimal();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Nur Server, vor FinishSpawning */
	void InitAnimal(FName InType);
	/** Nur Server. true, wenn das Tier daran stirbt. */
	bool ApplyHit(int32 Damage);

	const FOWGAnimalRow* GetRow() const;
	FName GetType() const { return Type; }
	int32 GetHealth() const { return Health; }

	// --- Nur Server, gueltig bei gezaehmten Tieren
	FGuid TamedId;
	FGuid OwnerCharacter;
	int64 ProductReadyAt = 0;
	bool IsTamed() const { return TamedId.IsValid(); }

	/** Nur Server: Mitte des Reviers */
	FVector Home = FVector::ZeroVector;

private:
	/** Zweimal pro Sekunde: Ziel und Richtung waehlen */
	void Think();
	APawn* FindNearestPlayer(double& OutDistance) const;

	UFUNCTION()
	void OnRep_Type();

	UPROPERTY(ReplicatedUsing = OnRep_Type)
	FName Type;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;

	int32 Health = 1;
	FVector MoveDirection = FVector::ZeroVector;
	float ThinkIn = 0.f;
	double WanderUntil = 0.0;
	double NextAttackTime = 0.0;
	/** Nach einem Treffer: Raubtiere jagen weiter, andere Tiere fliehen. */
	double AngryUntil = 0.0;
};
