#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OWGCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
class UOWGInventoryComponent;
class UStaticMeshComponent;
struct FInputActionValue;
struct FOWGCharacterSummary;

/**
 * Spielfigur in Third-Person-Sicht. Die Bewegung laeuft ueber UCharacterMovementComponent:
 * Der Client sagt sie voraus, der Server prueft und korrigiert sie.
 */
UCLASS()
class OPENWORLDGAME_API AOWGCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AOWGCharacter();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Nur Server */
	void SetIdentity(const FOWGCharacterSummary& Summary);

	UOWGInventoryComponent* GetInventory() const { return Inventory; }

	/** Nur Server: begrenzt, wie schnell ein Spieler zuschlagen kann */
	double LastInteractTime = -1.0;

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void CreateInput();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void RequestInteract();

	/** Ohne Ziel: Was getroffen wird, bestimmt allein der Server. */
	UFUNCTION(Server, Reliable)
	void ServerInteract();

	UFUNCTION()
	void OnRep_Appearance();

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FName Epoch;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	bool bFemale = false;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UOWGInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> InputMapping;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> InteractAction;
};
