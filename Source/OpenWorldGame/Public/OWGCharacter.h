#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OWGCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
class UOWGInventoryComponent;
class UOWGVitalsComponent;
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
	UOWGVitalsComponent* GetVitals() const { return Vitals; }

	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Nur Server: begrenzt, wie schnell ein Spieler zuschlagen kann */
	double LastInteractTime = -1.0;

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void CreateInput();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
	void RequestInteract();
	void SelectNextItem();
	void SelectPreviousItem();
	void UseSelectedItem();
	void Demolish();
	void ToggleMenu();
	FName GetSelectedItem() const;
	void ChangeSelection(int32 Step);

	/** Ohne Ziel: Was getroffen wird, bestimmt allein der Server. */
	UFUNCTION(Server, Reliable)
	void ServerInteract(FName SelectedItem);

	UFUNCTION()
	void OnRep_Appearance();

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	FName Epoch;

	UPROPERTY(ReplicatedUsing = OnRep_Appearance)
	bool bFemale = false;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UOWGInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UOWGVitalsComponent> Vitals;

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

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> NextItemAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PreviousItemAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> UseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> DemolishAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MenuAction;
};
