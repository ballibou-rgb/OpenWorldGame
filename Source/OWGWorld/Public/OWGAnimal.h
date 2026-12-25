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
	void InitAnimal(FName InType, int64 InBornAt);
	/** Nur Server. true, wenn das Tier daran stirbt. */
	bool ApplyHit(int32 Damage);

	const FOWGAnimalRow* GetRow() const;
	FName GetType() const { return Type; }
	int32 GetHealth() const { return Health; }
	int32 GetMaxHealth() const;
	int64 GetBornAt() const { return BornAt; }
	/** Groesse in Metern, waechst mit dem Alter */
	float GetCurrentSize() const;
	bool IsYoung() const;
	/** Mit Zusatz bei Jungtieren */
	FString GetDisplayName() const;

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

	/** Nur Server: rechnet das Wachstum aus dem Geburtszeitpunkt aus. */
	void UpdateGrowth();

	/** Passt Koerper und Tempo an Art und Alter an. */
	UFUNCTION()
	void OnRep_Type();

	UPROPERTY(ReplicatedUsing = OnRep_Type)
	FName Type;

	/** 0 = neugeboren, 1 = ausgewachsen */
	UPROPERTY(ReplicatedUsing = OnRep_Type)
	float Growth = 1.f;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;

	int64 BornAt = 0;
	double NextGrowthCheck = 0.0;
	int32 Health = 1;
	FVector MoveDirection = FVector::ZeroVector;
	float ThinkIn = 0.f;
	double WanderUntil = 0.0;
	double NextAttackTime = 0.0;
	/** Nach einem Treffer: Raubtiere jagen weiter, andere Tiere fliehen. */
	double AngryUntil = 0.0;
};
