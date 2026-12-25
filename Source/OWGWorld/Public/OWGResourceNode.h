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

	void ShowDepleted(bool bAnimate);

	UPROPERTY(ReplicatedUsing = OnRep_NodeType)
	FName NodeType;

	UPROPERTY(ReplicatedUsing = OnRep_Depleted)
	bool bDepleted = false;

	/** Drehpunkt am Boden, um den ein Baum kippt */
	UPROPERTY()
	TObjectPtr<USceneComponent> Pivot;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Trunk;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Crown;

	FString NodeId;
	int32 Health = 0;
	float FallAngle = 0.f;
};
