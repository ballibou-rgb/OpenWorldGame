#pragma once

#include "CoreMinimal.h"
#include "OWGBuilding.h"
#include "OWGShip.generated.h"

/** Lage und Fahrt eines Schiffs. Der Client rechnet damit weiter, bis die naechste Nachricht kommt. */
USTRUCT()
struct FOWGCourse
{
	GENERATED_BODY()

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	float Yaw = 0.f;

	/** cm je Sekunde nach vorn */
	UPROPERTY()
	float Speed = 0.f;

	/** Grad je Sekunde */
	UPROPERTY()
	float TurnRate = 0.f;
};

/**
 * Der Kiel eines selbst gebauten Schiffs. Alles, was darauf gebaut wird, haengt an ihm und faehrt mit, Personen stehen einfach darauf.
 * Der Bug zeigt nach +X. Nur der Server steuert.
 */
UCLASS()
class OWGWORLD_API AOWGShip : public AOWGBuilding
{
	GENERATED_BODY()

public:
	AOWGShip();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Nur Server. Beides von -1 bis 1. Verschwindet der Steuermann, treibt das Schiff aus. */
	void Steer(AActor* NewHelmsman, float NewThrottle, float NewTurn);
	bool IsMoving() const;
	/** Alles, was auf diesem Kiel gebaut ist, ohne ihn selbst */
	TArray<AOWGBuilding*> GetParts() const;
	/** Seichteste Stelle unter einem Rumpf an diesem Ort, in cm */
	static double GetLeastDepth(const FOWGBuildableRow& Row, const FVector& Location, float Yaw);

	/** Nur Server: gefahren, aber noch nicht gespeichert */
	bool bUnsaved = false;

private:
	void Sail(float DeltaSeconds);
	void Follow(float DeltaSeconds);
	/** Land, Weltrand oder ein fremdes Bauwerk. Wer schon festsitzt, darf sich befreien. */
	bool IsBlocked(const FVector& Location, float Yaw) const;
	bool HitsBuilding(const FVector& Location, float Yaw) const;

	UFUNCTION()
	void OnRep_Course();

	UPROPERTY(ReplicatedUsing = OnRep_Course)
	FOWGCourse Course;

	TWeakObjectPtr<AActor> Helmsman;
	float Throttle = 0.f;
	float Turn = 0.f;
};
