#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGTerrain.h"
#include "OWGTypes.h"
#include "OWGTerrainChunk.generated.h"

class UProceduralMeshComponent;

/**
 * Ein umgegrabener Wuerfel Gelaende. Uebertragen werden nur die Grabungen,
 * das Netz baut jeder Rechner selbst. Der flache Boden bekommt an dieser Stelle eine Luecke.
 */
UCLASS()
class OPENWORLDGAME_API AOWGTerrainChunk : public AActor
{
	GENERATED_BODY()

public:
	/** Mehr Eintraege uebertraegt Unreal in einer Liste nicht (net.MaxRepArraySize = 2048). */
	static constexpr int32 MaxDigs = 2000;

	AOWGTerrainChunk();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Boden oder umgegrabenes Gelaende */
	static bool IsTerrain(const AActor* Actor);

	/** Nur Server. Danach Rebuild aufrufen. */
	void AddDig(const FOWGDig& Dig);
	void Rebuild();
	/** Nur Client: noch einmal von vorn, wenn der Weltcode erst nach diesem Wuerfel ankam */
	void Refresh();

	const OWGTerrain::FField& GetField() const { return Field; }
	FIntVector GetChunk() const;
	bool IsFull() const { return Digs.Num() >= MaxDigs; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UFUNCTION()
	void OnRep_Digs();
	void SetHoleInGround(bool bHole);

	UPROPERTY(ReplicatedUsing = OnRep_Digs)
	TArray<FOWGDig> Digs;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Mesh;

	OWGTerrain::FField Field;
	/** So viele Grabungen stecken schon in Field */
	int32 Applied = 0;
	bool bFieldReady = false;
};
