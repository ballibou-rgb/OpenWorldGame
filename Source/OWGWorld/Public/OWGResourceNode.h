#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGResourceNode.generated.h"

class UStaticMeshComponent;
struct FOWGResourceNodeRow;

/** Abbaubarer Rohstoff (Baum, Fels, Kiesel). Der Server zaehlt die Treffer, Clients zeigen das Ergebnis. */
UCLASS()
class OWGWORLD_API AOWGResourceNode : public AActor
{
	GENERATED_BODY()

public:
	AOWGResourceNode();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Nur Server, vor FinishSpawning. InNodeId bleibt ueber Neustarts gleich. */
	void InitNode(const FString& InNodeId, FName InNodeType, bool bInDepleted);

	/** Nur Server */
	void ApplyDamage(int32 Damage);
	/** Nur Server */
	void SetDepleted(bool bNewDepleted);

	const FString& GetNodeId() const { return NodeId; }
	const FOWGResourceNodeRow* GetRow() const;
	int32 GetHealth() const { return Health; }
	bool IsDepleted() const { return bDepleted; }

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnRep_NodeType();
	UFUNCTION()
	void OnRep_Depleted();
	UFUNCTION()
	void OnRep_Hits();

	void ShowDepleted(bool bAnimate);
	/** Zeigt das fotografierte Modell statt der Grundformen, sofern es importiert ist */
	void UpdateLook();
	/** Setzt ein Modell mit dieser Hoehe in Metern auf den Boden. false = nicht importiert */
	bool SetLook(FName Model, float Height);
	/** Blendet Grundformen oder Modell ein, je nachdem, was es gibt */
	void ShowShape(bool bTrunk, bool bCrown, bool bStump);
	/** Setzt den Stamm auf den Boden. Height in Metern, kleiner als normal = Stumpf */
	void SetTrunkHeight(float Height);
	/** Stelle am Baum in Metern ueber dem Boden, auch waehrend er kippt */
	FVector GetPointOnTree(float Height) const;
	void BurstLeaves(float Height, int32 Count) const;

	UPROPERTY(ReplicatedUsing = OnRep_NodeType)
	FName NodeType;

	UPROPERTY(ReplicatedUsing = OnRep_Depleted)
	bool bDepleted = false;

	/** Zaehlt jeden Schlag, damit alle in der Naehe Splitter sehen. Laeuft ueber und beginnt von vorn. */
	UPROPERTY(ReplicatedUsing = OnRep_Hits)
	uint8 Hits = 0;

	/** Drehpunkt am Boden, um den ein Baum kippt */
	UPROPERTY()
	TObjectPtr<USceneComponent> Pivot;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Trunk;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Crown;

	/** Nur Aussehen. Zusammenstoesse regelt immer der unsichtbare Stamm, auf Server und Client gleich. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Look;
	bool bHasLook = false;

	FString NodeId;
	int32 Health = 0;
	float FallAngle = 0.f;
	/** Himmelsrichtung, in die dieser Baum faellt. Auf allen Clients gleich. */
	float FallYaw = 0.f;
	/** Restliche Zeit, in der der Rohstoff nach einem Schlag wackelt */
	float ShakeTime = 0.f;
	float NextLeaves = 0.f;
};
