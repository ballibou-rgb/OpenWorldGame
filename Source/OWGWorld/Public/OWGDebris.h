#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGDebris.generated.h"

class UStaticMeshComponent;

/** Was bei einem Ausbruch herumfliegt */
struct FOWGBurst
{
	FLinearColor Color = FLinearColor::White;
	int32 Count = 10;
	/** Kantenlaenge eines Stuecks in cm */
	float Size = 8.f;
	/** Umkreis, in dem die Stuecke entstehen */
	float Radius = 20.f;
	float Speed = 250.f;
	/** 1 = faellt normal, kleiner = schwebt wie Laub */
	float Gravity = 1.f;
	/** Flach wie ein Blatt oder ein Holzspan statt wuerfelig */
	bool bFlat = false;
	/** Hoehe, auf der die Stuecke liegen bleiben */
	double Ground = 0.0;
};

/** Herumfliegende Splitter, Blaetter oder Steinchen. Nur Schau: entsteht auf dem Client und verschwindet von selbst. */
UCLASS()
class OWGWORLD_API AOWGDebris : public AActor
{
	GENERATED_BODY()

public:
	AOWGDebris();

	/** Macht auf dem Dedicated Server nichts. */
	static void Burst(UWorld* World, const FVector& Location, const FOWGBurst& Burst);

	virtual void Tick(float DeltaSeconds) override;

private:
	void Fill(const FOWGBurst& Burst);

	struct FPiece
	{
		FVector Velocity;
		FRotator Spin;
	};
	TArray<FPiece> Pieces;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Meshes;

	float Gravity = 1.f;
	double Ground = 0.0;
	float Age = 0.f;
};
