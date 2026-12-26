#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGSmokeCloud.generated.h"

class UStaticMeshComponent;

/** Rauchwand aus einer Rauchbombe. Nimmt die Sicht und verzieht sich von selbst. */
UCLASS()
class OWGWORLD_API AOWGSmokeCloud : public AActor
{
	GENERATED_BODY()

public:
	AOWGSmokeCloud();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Puffs;

	float Age = 0.f;
};
