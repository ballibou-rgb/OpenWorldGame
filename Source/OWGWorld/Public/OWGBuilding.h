#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGTypes.h"
#include "OWGBuilding.generated.h"

class UPointLightComponent;
class UStaticMeshComponent;
struct FOWGBuildableRow;

/** Ein gebautes Teil: Wand, Feuer, Werkstatt oder Acker. Was es kann, steht in Buildables.json. */
UCLASS()
class OWGWORLD_API AOWGBuilding : public AActor
{
	GENERATED_BODY()

public:
	AOWGBuilding();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Nur Server, vor FinishSpawning */
	void InitBuilding(const FOWGBuildingRecord& InRecord);
	/** Nur Server */
	void SetRecord(const FOWGBuildingRecord& NewRecord);
	/** Nur Server, regelmaessig: Feuer erlischt, Pflanzen werden reif. */
	void UpdateTimedState();

	const FOWGBuildingRecord& GetRecord() const { return Record; }
	const FOWGBuildableRow* GetRow() const;
	bool IsLit() const { return bLit; }
	bool IsRipe() const { return bRipe; }

private:
	UFUNCTION()
	void OnRep_Type();
	UFUNCTION()
	void OnRep_State();

	UPROPERTY(ReplicatedUsing = OnRep_Type)
	FName Type;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	FName Crop;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bLit = false;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bRipe = false;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CropMesh;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;

	FOWGBuildingRecord Record;
};
