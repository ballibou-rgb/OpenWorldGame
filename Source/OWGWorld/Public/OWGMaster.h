#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGMaster.generated.h"

class UCapsuleComponent;
class UPointLightComponent;
class UStaticMeshComponent;
struct FOWGMasterRow;

/**
 * Einer der zwoelf Meister, die einen Beruf lehren. Er steht fest an seinem Platz, um ihn herum seine Werkstatt.
 * Man findet ihn an der Rauchfahne und nachts am Feuerschein, eine Markierung auf der Karte gibt es nicht.
 */
UCLASS()
class OWGWORLD_API AOWGMaster : public AActor
{
	GENERATED_BODY()

public:
	AOWGMaster();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Nur Server, vor FinishSpawning */
	void InitMaster(FName InProfession);

	/** Beruf, den er lehrt, ID aus Skills und Masters */
	FName GetProfession() const { return Profession; }
	const FOWGMasterRow* GetRow() const;

private:
	UFUNCTION()
	void OnRep_Profession();
	/** Nur Client: Werkstatt und Rauch */
	void AddProp(FName Buildable, int32 Index);

	UPROPERTY(ReplicatedUsing = OnRep_Profession)
	FName Profession;

	UPROPERTY()
	TObjectPtr<UCapsuleComponent> Capsule;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Smoke;
};
