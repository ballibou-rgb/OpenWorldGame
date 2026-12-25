#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGTestArena.generated.h"

class UDirectionalLightComponent;
class UStaticMeshComponent;

/** Vorlaeufige Welt: ein flacher Boden mit einer Farbe je Biom, dazu Sonne und Himmel. Wird vom Server erzeugt. */
UCLASS()
class OPENWORLDGAME_API AOWGTestArena : public AActor
{
	GENERATED_BODY()

public:
	AOWGTestArena();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Tiles;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;
};
