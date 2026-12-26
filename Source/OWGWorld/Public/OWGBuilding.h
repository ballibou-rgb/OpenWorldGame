#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OWGStability.h"
#include "OWGTypes.h"
#include "Templates/Function.h"
#include "OWGBuilding.generated.h"

class AOWGShip;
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

	/**
	 * Fremde Fallen werden gar nicht erst an den Client geschickt, solange er sie nicht entdeckt hat.
	 * So hilft auch ein manipulierter Client nicht beim Aufspueren.
	 */
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
	/** Nur Server, setzt der GameMode: Darf dieser Zuschauer diese Falle sehen? */
	static TFunction<bool(const AOWGBuilding& Trap, const AActor* Viewer)> CanSeeTrap;

	/** Leiter, an der jemand mit den Fuessen an diesem Ort haengen kann, sonst nullptr. Auf Server und Client gleich */
	static const AOWGBuilding* FindLadder(const UWorld* World, const FVector& Feet);
	/** Einzelne Quader, aus denen eine Treppe, Schraege oder Leiter besteht, im Koordinatensystem des Teils. Skalierung in Metern */
	static TArray<FTransform> GetPieces(const FOWGBuildableRow& Row);

	/** Schwimmt frei: Boote und Kiele */
	static bool IsFloating(const FOWGBuildableRow& Row);
	/** Das selbst gebaute Schiff, zu dem dieses Teil gehoert, beim Kiel er selbst. nullptr = an Land */
	const AOWGShip* GetShip() const;
	/** Nur Server, nach dem Spawnen */
	void PutOnShip(AOWGShip& Ship);

	/** Ob diese Art Bauteil einrastet, traegt und andere an sich einrasten laesst */
	static bool IsConstruction(const FOWGBuildableRow& Row);
	/** Beute, Graeber und Boote stehen fuer sich und koennen nicht einstuerzen. */
	static bool NeedsSupport(const FOWGBuildableRow& Row);
	static OWGStability::FPart MakePart(const FOWGBuildableRow& Row, const FVector& Location, float Yaw, bool bOnGround);
	OWGStability::FPart GetPart() const;

	/** 0 bis 100. Der Client braucht den Wert fuer die Bauvorschau. */
	float GetSupport() const { return Support; }
	/** Nur Server */
	void SetSupport(float NewSupport);
	/** Nur Server: steht direkt auf dem Boden */
	bool bGrounded = false;

	/** Steht ein Punkt auf der Grundflaeche, vergroessert um Margin? */
	bool IsInFootprint(const FVector& Point, double Margin) const;

	/** Nur Server, vor FinishSpawning */
	void InitBuilding(const FOWGBuildingRecord& InRecord);
	/** Nur Server */
	void SetRecord(const FOWGBuildingRecord& NewRecord);
	const FOWGBuildingRecord& GetRecord() const { return Record; }
	/** Nur Server, regelmaessig: Feuer erlischt, Pflanzen werden reif. */
	void UpdateTimedState();

	const FOWGBuildableRow* GetRow() const;
	bool IsLit() const { return bLit; }
	bool IsRipe() const { return bRipe; }
	bool IsBurning() const { return bBurning; }

protected:
	/** Nur Server: Das Schiff merkt sich, wohin es gefahren ist. */
	void SetPlace(const FVector& Location, float Yaw);

private:
	UFUNCTION()
	void OnRep_Type();
	UFUNCTION()
	void OnRep_State();
	void MakePieces(const FOWGBuildableRow& Row);
	/** Nur Client: Ueber einem Grab kreisen nach zwei Minuten Voegel. */
	void ShowBirds();

	UPROPERTY(ReplicatedUsing = OnRep_Type)
	FName Type;

	UPROPERTY(ReplicatedUsing = OnRep_Type)
	FName Style;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	FName Crop;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bLit = false;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bRipe = false;

	UPROPERTY(Replicated)
	float Support = 100.f;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bBurning = false;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bOpen = false;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bArmed = true;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CropMesh;

	/** Nur Treppen, Schraegen und Leitern */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;

	/** Nur Aussehen, siehe OWGSurface::FindProp */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Look;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	bool bHalfGrown = false;

	/** Nur Client: eigene Modelle der Pflanze auf einem Acker */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> CropRows;

	FTimerHandle BirdTimer;
	FOWGBuildingRecord Record;
};
