#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "OWGCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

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

protected:
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void CreateInput();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> InputMapping;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> JumpAction;
};
